#ifndef MODBUS_MASTER_HPP
#define MODBUS_MASTER_HPP

#include "uart.hpp"

/**
 * @brief One outstanding Modbus RTU request. Call Process and GetResult from main.
 * IDLE delimits the reply. The application schedules the gap between requests.
 */
class ModbusRTU_Master : protected USART {
public:
	using FrameFormat = USART::FrameFormat;
	using GetMs = uint32_t (*)();

	enum class Function : uint8_t {
		None = 0, ReadHolding = 0x03, ReadInput = 0x04,
		WriteSingle = 0x06, WriteMultiple = 0x10
	};
	enum class ReadType : uint8_t { Holding = 0x03, Input = 0x04 };
	enum class Status : uint8_t {
		Idle, Busy, OK, Timeout, CRC_Error, UART_Error, InvalidResponse, Exception
	};

	struct Result {
		Status status = Status::Idle;
		Function function = Function::None;
		uint8_t slave = 0;
		uint16_t address = 0;
		uint16_t count = 0;
		uint8_t exception_code = 0;
	};

	/// @param get_ms_fn Free-running millisecond counter, callable from main and IRQ.
	/// @param pin_de_re Optional shared DE and active-low RE pin. HIGH sends, LOW receives.
	constexpr ModbusRTU_Master(const USART::Instance& instance, uint32_t baudrate,
			PIN pin_tx, PIN pin_rx, USART::DMAReq tx_req, USART::DMAReq rx_req,
			GetMs get_ms_fn, PIN pin_de_re = {}) :
		USART(instance, baudrate, pin_tx, pin_rx, tx_req, rx_req),
		get_ms(get_ms_fn), de_re(pin_de_re)
	{
		if (!get_ms) STM32_CONFIG_ERROR("Modbus master: millisecond counter is required");
#if defined(STM32G0) || defined(STM32G4)
		if (!tx_req || !rx_req)
#else
		if (!tx_req.IsValid() || !rx_req.IsValid())
#endif
			STM32_CONFIG_ERROR("Modbus master: TX and RX DMA are required");
	}

	SysInitStatus SetUp(FrameFormat format = FrameFormat::N8_1);
	void DeInit();
	/// Poll the response timeout and validate a completed reply. No application callbacks.
	void Process();
	/// A rejected start and repeated reads leave the last accepted request intact.
	Result GetResult() const { return result; }

	// OK means TX started. Unicast 1..247 only. Nonzero timeout in ms from USART TC.
	/// Read 1..125 words. Keep values writable until completion. Only OK writes to it.
	SysStatus Read(uint8_t slave, uint16_t address, uint16_t count, uint16_t* values,
			uint32_t timeout_ms, ReadType type = ReadType::Holding);
	SysStatus WriteSingleRegister(uint8_t slave, uint16_t address, uint16_t value,
			uint32_t timeout_ms);
	/// Copy 1..123 words into the outgoing frame before returning.
	SysStatus WriteMultipleRegisters(uint8_t slave, uint16_t address, uint16_t count,
			const uint16_t* values, uint32_t timeout_ms);

private:
	GetMs const get_ms;
	PIN de_re;
	Result result{};
	uint16_t* read_values = nullptr;
	uint16_t single_value = 0;
	uint32_t timeout_ms = 0;

	// IRQs publish transport events. Only main updates the result and caller's buffer.
	enum class Phase : uint8_t { Sending, Waiting, Received, Failed };
	volatile Phase phase = Phase::Sending;
	volatile uint32_t started_ms = 0;
	volatile uint32_t received_ms = 0;

	// Half-duplex. TX releases the buffer before RX starts at USART TC.
#if defined(STM32F7)
	alignas(32)
#endif
	uint8_t frame[256]{};

	SysStatus CheckRequest(uint8_t slave, uint16_t address, uint16_t count, uint32_t timeout) const;
	SysStatus Start(Function function, uint8_t slave, uint16_t address, uint16_t count,
			uint32_t timeout, uint32_t size);
	Status ParseResponse(uint32_t size);

	void OnDmaTxComplete() override;
	void OnTC() override;
	void OnIdle() override;
	void OnDmaRxComplete() override;
	void OnError(uint32_t errors) override;
};

#endif
