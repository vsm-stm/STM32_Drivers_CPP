#include "Modbus-master.hpp"
#include "crc16.h"

namespace {
// Modbus register fields use the high byte first and may start at odd offsets.
uint16_t ReadWord(const uint8_t* data)
{
	return static_cast<uint16_t>((uint16_t(data[0]) << 8) | data[1]);
}

void WriteWord(uint8_t* data, uint16_t value)
{
	data[0] = static_cast<uint8_t>(value >> 8);
	data[1] = static_cast<uint8_t>(value);
}
} // namespace

SysInitStatus ModbusRTU_Master::SetUp(FrameFormat format)
{
	const auto status = USART::SetUp(USART::FIFO::NO, USART::FIFO_TH::NO,
		USART::FIFO_TH::NO, format);
	if (status != SysInitStatus::InitOK || !de_re.IsValid()) return status;

	// PIN::SetUp preloads LOW (receive) before enabling the output.
	return de_re.SetUp(PIN::TYPE::OUTPUT_PushPull);
}

SysStatus ModbusRTU_Master::CheckRequest(uint8_t slave, uint16_t address,
		uint16_t count, uint32_t timeout) const
{
	// TX and RX share frame. Keep it intact until Process finishes the request.
	if (GetTxStatus() == SysStatus::NotInit) return SysStatus::NotInit;
	if (result.status == Status::Busy) return SysStatus::Busy;
	// Only unicast requests expect a reply. Widen the sum to catch ranges past 0xFFFF.
	if (!slave || slave > 247 || !timeout || !count || uint32_t(address) + count > 0x10000U)
		return SysStatus::Error;
	return SysStatus::OK;
}

SysStatus ModbusRTU_Master::Read(uint8_t slave, uint16_t address, uint16_t count,
		uint16_t* values, uint32_t timeout, ReadType type)
{
	if (type != ReadType::Holding && type != ReadType::Input) return SysStatus::Error;
	const auto status = CheckRequest(slave, address, count, timeout);
	if (status != SysStatus::OK) return status;
	if (!values || count > 125) return SysStatus::Error;

	// Keep the caller's buffer until Process validates the complete reply.
	read_values = values;
	WriteWord(frame + 4, count);
	return Start(static_cast<Function>(type), slave, address, count, timeout, 6);
}

SysStatus ModbusRTU_Master::WriteSingleRegister(uint8_t slave, uint16_t address,
		uint16_t value, uint32_t timeout)
{
	const auto status = CheckRequest(slave, address, 1, timeout);
	if (status != SysStatus::OK) return status;

	// Save the expected 0x06 echo before RX overwrites the request.
	single_value = value;
	WriteWord(frame + 4, value);
	return Start(Function::WriteSingle, slave, address, 1, timeout, 6);
}

SysStatus ModbusRTU_Master::WriteMultipleRegisters(uint8_t slave, uint16_t address,
		uint16_t count, const uint16_t* values, uint32_t timeout)
{
	const auto status = CheckRequest(slave, address, count, timeout);
	if (status != SysStatus::OK) return status;
	if (!values || count > 123) return SysStatus::Error;

	WriteWord(frame + 4, count);
	// 0x10 carries a register count, a byte count and the register data.
	frame[6] = static_cast<uint8_t>(count * 2);
	// Encode directly into the DMA buffer so the caller can reuse values on return.
	for (uint16_t i = 0; i < count; ++i)
		WriteWord(frame + 7 + 2 * i, values[i]);
	return Start(Function::WriteMultiple, slave, address, count, timeout, 7 + 2 * count);
}

SysStatus ModbusRTU_Master::Start(Function function, uint8_t slave, uint16_t address,
		uint16_t count, uint32_t timeout, uint32_t size)
{
	// The command has filled frame[4..size-1]. Add the common four-byte header.
	frame[0] = slave;
	frame[1] = static_cast<uint8_t>(function);
	WriteWord(frame + 2, address);

	// Register words are big-endian. Only the CRC is low byte first.
	const uint16_t crc = crc16_modbus(frame, size);
	frame[size] = static_cast<uint8_t>(crc);
	frame[size + 1] = static_cast<uint8_t>(crc >> 8);

	// Set the phase before enabling DMA because its IRQ can run before Send_DMA returns.
	phase = Phase::Sending;
	if (de_re.IsValid()) de_re = true;
	const auto status = Send_DMA(frame, size + 2);
	if (status != SysStatus::OK) {
		if (de_re.IsValid()) de_re = false;
		return status;
	}

	// Publish the new request only after DMA accepts it. A failed start preserves GetResult().
	timeout_ms = timeout;
	result = {Status::Busy, function, slave, address, count, 0};
	return SysStatus::OK;
}

void ModbusRTU_Master::OnDmaTxComplete()
{
	// DMA has supplied the final byte. Wait for the last stop bit on the wire.
	USART::IRQ_en(USART::IRQ::TC, ENABLE);
}

void ModbusRTU_Master::OnTC()
{
	USART::IRQ_en(USART::IRQ::TC, DISABLE);
	if (de_re.IsValid()) de_re = false;
	// TC marks the end of transmission. Start the response timer and reuse frame for RX.
	started_ms = get_ms();
	phase = Phase::Waiting;
	if (Receive_DMA(frame, sizeof(frame)) != SysStatus::OK)
		phase = Phase::Failed;
}

void ModbusRTU_Master::OnIdle()
{
	// Timestamp the end of RX here so main-loop latency does not affect the timeout.
	received_ms = get_ms();
	phase = Phase::Received;
}

void ModbusRTU_Master::OnDmaRxComplete()
{
	// A full DMA buffer also ends RX. Process will reject it as oversized.
	OnIdle();
}

void ModbusRTU_Master::OnError(uint32_t errors)
{
	// A TX DMA error can prevent TC, so release the RS-485 bus here.
	if ((errors & static_cast<uint32_t>(USART::Error::DmaTx)) && de_re.IsValid())
		de_re = false;
	phase = Phase::Failed;
}

void ModbusRTU_Master::Process()
{
	while (result.status == Status::Busy) {
		switch (phase) {
		case Phase::Sending:
			return;

		case Phase::Waiting:
			// Unsigned subtraction handles a wrap of the millisecond counter.
			if (get_ms() - started_ms < timeout_ms) return;
			AbortRx();
			// If an IRQ changed the phase during AbortRx, handle it in this call.
			if (phase == Phase::Waiting) result.status = Status::Timeout;
			break;

		case Phase::Received:
			// Use the IRQ timestamp even if main serviced this frame much later.
			result.status = received_ms - started_ms >= timeout_ms
				? Status::Timeout : ParseResponse(GetDataReceivedCount());
			ClearDataReceivedFlag();
			break;

		case Phase::Failed:
			result.status = Status::UART_Error;
			break;
		}
	}
}

ModbusRTU_Master::Status ModbusRTU_Master::ParseResponse(uint32_t size)
{
	// Exception replies take five bytes. The largest supported read reply takes 255.
	if (size < 5 || size >= sizeof(frame) || GetOverflow()) return Status::InvalidResponse;
	const uint16_t crc = frame[size - 2] | (uint16_t(frame[size - 1]) << 8);
	if (crc != crc16_modbus(frame, size - 2)) return Status::CRC_Error;
	if (frame[0] != result.slave) return Status::InvalidResponse;

	const uint8_t function = static_cast<uint8_t>(result.function);
	// An exception sets bit 7 of the requested function and carries a one-byte code.
	if (frame[1] == (function | 0x80U)) {
		if (size != 5 || !frame[2]) return Status::InvalidResponse;
		result.exception_code = frame[2];
		return Status::Exception;
	}
	if (frame[1] != function) return Status::InvalidResponse;

	if (result.function == Function::ReadHolding || result.function == Function::ReadInput) {
		// Check both the byte count and the frame length before writing to the caller's buffer.
		if (frame[2] != 2 * result.count || size != 5U + frame[2])
			return Status::InvalidResponse;
		for (uint16_t i = 0; i < result.count; ++i)
			read_values[i] = ReadWord(frame + 3 + 2 * i);
	} else {
		// Both writes echo the address. The next word is the value for 0x06 or the count for 0x10.
		const uint16_t echo = result.function == Function::WriteSingle ? single_value : result.count;
		if (size != 8 || ReadWord(frame + 2) != result.address || ReadWord(frame + 4) != echo)
			return Status::InvalidResponse;
	}
	return Status::OK;
}
