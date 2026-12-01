#include "bxcan.hpp"

#if defined(CAN1_BASE) && (defined(STM32F4) || defined(STM32F7))
#include <cstring>

namespace {
uint32_t can_used = 0;
constexpr uint32_t InitTimeoutMs = 100;
constexpr uint8_t SingleBanks = 14;
constexpr uint8_t SharedBanks = 2 * SingleBanks;
constexpr uint32_t StandardIdMask = 0x7ff;
constexpr uint32_t ExtendedIdMask = 0x1fffffff;
constexpr uint8_t MailboxCount = 3;
constexpr uint32_t TxDone = CAN_TSR_RQCP0 | CAN_TSR_RQCP1 | CAN_TSR_RQCP2;
constexpr uint32_t TxAbort = CAN_TSR_ABRQ0 | CAN_TSR_ABRQ1 | CAN_TSR_ABRQ2;
#if defined(CAN2_BASE)
uint8_t first_can2_bank = 0xff;
constexpr uint32_t CAN1Owner = 1u;
constexpr uint32_t CAN2Owner = 2u;
#endif

uint32_t EncodeId(uint32_t id, bool extended)
{
	return extended ? (id << CAN_TI0R_EXID_Pos) | CAN_TI0R_IDE : id << CAN_TI0R_STID_Pos;
}

uint32_t IdMask(bool extended)
{
	return extended ? ExtendedIdMask : StandardIdMask;
}

CAN_TypeDef* FilterBlock(CAN_TypeDef* can)
{
#if defined(CAN2_BASE)
	if (can == CAN2) return CAN1;
#endif
	return can;
}
}

#if defined(CAN2_BASE)
SysInitStatus BXCAN::SetFilterSplit(uint8_t first_bank)
{
	if (first_can2_bank != 0xff || first_bank > SharedBanks) return SysInitStatus::InitError;
	first_can2_bank = first_bank;
	return SysInitStatus::InitOK;
}
#endif

SysInitStatus BXCAN::Apply(uint32_t pclk, uint32_t btr, std::span<const Filter> filters, Mode mode, IRQ irq)
{
	const uint32_t owner = 1u << (_instance.number - 1u);
	const uint32_t mode_bits = static_cast<uint32_t>(mode);
	const uint32_t irq_bits = static_cast<uint32_t>(irq);
	const auto supported_irqs = IRQ::Rx0 | IRQ::Rx1 | IRQ::Tx | IRQ::Error;
	if (_can || (can_used & owner) || pclk != System::APB1BusClock
		|| (mode_bits & ~(CAN_BTR_LBKM | CAN_BTR_SILM))
		|| (irq_bits & ~static_cast<uint32_t>(supported_irqs))) return SysInitStatus::InitError;

	uint8_t first_bank = 0, bank_count = SingleBanks;
#if defined(CAN2_BASE)
	if (_instance.number <= 2) {
		if (first_can2_bank > SharedBanks) return SysInitStatus::InitError;
		if (_instance.number == 1) bank_count = first_can2_bank;
		else {
			first_bank = first_can2_bank;
			bank_count = SharedBanks - first_bank;
		}
	}
#endif
	if (filters.size() > bank_count) return SysInitStatus::InitError;
	for (const Filter& filter : filters) {
		if (((filter.id | filter.mask) & ~IdMask(filter.extended))
			|| (filter.fifo != Fifo::FIFO0 && filter.fifo != Fifo::FIFO1)) return SysInitStatus::InitError;
	}

	uint32_t clocks = _instance.clock_enable;
	uint32_t reset = _instance.reset;
#if defined(CAN2_BASE)
	if (_instance.number == 2) {
		clocks |= RCC_APB1ENR_CAN1EN;
		if (!(can_used & CAN1Owner)) reset |= RCC_APB1RSTR_CAN1RST;
	} else if (_instance.number == 1 && (can_used & CAN2Owner)) {
		reset = 0; // CAN1 also owns CAN2's filter hardware.
	}
#endif
	RCC->APB1ENR |= clocks;
	(void)RCC->APB1ENR;
	if (reset) {
		RCC->APB1RSTR |= reset;
		RCC->APB1RSTR &= ~reset;
	}

	_can = reinterpret_cast<CAN_TypeDef*>(_instance.base);
	can_used |= owner;
	_can->IER = 0;
	// Wake and enter init. F4 keeps the existing debug freeze setting.
#ifdef CAN_MCR_DBF
	_can->MCR = (_can->MCR & CAN_MCR_DBF) | CAN_MCR_INRQ;
#else
	_can->MCR = CAN_MCR_INRQ;
#endif
	if (!System::WaitBits(_can->MSR, CAN_MSR_INAK | CAN_MSR_SLAK, CAN_MSR_INAK, InitTimeoutMs)) {
		DeInit();
		return SysInitStatus::InitError;
	}
	// CAN1 may retain FIFO entries and completion flags when CAN2 owns its clock.
	for (uint32_t n = _can->RF0R & CAN_RF0R_FMP0; n; --n) _can->RF0R = CAN_RF0R_RFOM0;
	for (uint32_t n = _can->RF1R & CAN_RF1R_FMP1; n; --n) _can->RF1R = CAN_RF1R_RFOM1;
	_can->RF0R = CAN_RF0R_FOVR0 | CAN_RF0R_FULL0;
	_can->RF1R = CAN_RF1R_FOVR1 | CAN_RF1R_FULL1;
	_can->TSR = TxDone;
	_can->MSR = CAN_MSR_ERRI;
	_can->BTR = btr | mode_bits;
	WriteFilters(first_bank, filters);

	if (((irq_bits & static_cast<uint32_t>(IRQ::Rx0)) && !RegisterIRQ(_instance.rx0_irq, IRQ::Rx0, _rx0_irq))
		|| ((irq_bits & static_cast<uint32_t>(IRQ::Rx1)) && !RegisterIRQ(_instance.rx1_irq, IRQ::Rx1, _rx1_irq))
		|| ((irq_bits & static_cast<uint32_t>(IRQ::Tx)) && !RegisterIRQ(_instance.tx_irq, IRQ::Tx, _tx_irq))
		|| ((irq_bits & static_cast<uint32_t>(IRQ::Error)) && !RegisterIRQ(_instance.error_irq, IRQ::Error, _error_irq))) {
		DeInit();
		return SysInitStatus::InitError;
	}
	_tx.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::High);
	_rx.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::High);
	_can->MCR &= ~CAN_MCR_INRQ;
	if (!System::WaitBits(_can->MSR, CAN_MSR_INAK, 0, InitTimeoutMs)) {
		DeInit();
		return SysInitStatus::InitError;
	}
	_can->IER = irq_bits;
	return SysInitStatus::InitOK;
}

void BXCAN::WriteFilters(uint8_t first, std::span<const Filter> filters)
{
	CAN_TypeDef* const block = FilterBlock(_can);
	const uint32_t current = block->FMR;
	uint32_t config = current & ~CAN_FMR_FINIT;
#if defined(CAN2_BASE)
	if (block == CAN1)
		config = (config & ~CAN_FMR_CAN2SB) | (uint32_t(first_can2_bank) << CAN_FMR_CAN2SB_Pos);
#endif
	if (filters.empty() && config == current) return;
	_filter_mask = ((1u << filters.size()) - 1u) << first;
	block->FMR = config | CAN_FMR_FINIT;
	block->FA1R &= ~_filter_mask;
	block->FS1R |= _filter_mask; // 32-bit scale.
	block->FM1R &= ~_filter_mask; // Identifier and mask.
	uint32_t fifo1 = 0;
	for (const Filter& filter : filters) {
		if (filter.fifo == Fifo::FIFO1) fifo1 |= 1u << first;
		auto& bank = block->sFilterRegister[first++];
		bank.FR1 = EncodeId(filter.id, filter.extended);
		bank.FR2 = EncodeId(filter.mask, filter.extended) | CAN_TI0R_IDE;
	}
	block->FFA1R = (block->FFA1R & ~_filter_mask) | fifo1;
	block->FA1R |= _filter_mask;
	block->FMR = config;
}

bool BXCAN::RegisterIRQ(IRQn_Type line, IRQ source, IIRQHandler& handler)
{
	const bool enabled = NVIC_GetEnableIRQ(line) != 0;
	NVIC_DisableIRQ(line);
	const bool registered = IRQ_Registry::Register(line, &handler) == SysInitStatus::InitOK;
	if (registered) _irq_mask |= static_cast<uint32_t>(source);
	if (registered || enabled) NVIC_EnableIRQ(line);
	return registered;
}

void BXCAN::UnregisterIRQ(IRQn_Type line, IRQ source, IIRQHandler& handler)
{
	if (!(_irq_mask & static_cast<uint32_t>(source))) return;
	const bool enabled = NVIC_GetEnableIRQ(line) != 0;
	NVIC_DisableIRQ(line);
	IRQ_Registry::Unregister(line, &handler);
	if (IRQ_Registry::HasHandlers(line)) {
		if (enabled) NVIC_EnableIRQ(line);
	} else NVIC_ClearPendingIRQ(line);
}

void BXCAN::DeInit()
{
	if (!_can) return;
	_can->IER = 0;
	_can->TSR = TxAbort;
	_can->MCR |= CAN_MCR_INRQ;
	UnregisterIRQ(_instance.rx0_irq, IRQ::Rx0, _rx0_irq);
	UnregisterIRQ(_instance.rx1_irq, IRQ::Rx1, _rx1_irq);
	UnregisterIRQ(_instance.tx_irq, IRQ::Tx, _tx_irq);
	UnregisterIRQ(_instance.error_irq, IRQ::Error, _error_irq);
	if (_filter_mask) {
		auto* const block = FilterBlock(_can);
		const uint32_t config = block->FMR;
		block->FMR = config | CAN_FMR_FINIT;
		block->FA1R &= ~_filter_mask;
		block->FMR = config;
	}

	can_used &= ~(1u << (_instance.number - 1u));
	uint32_t clocks = _instance.clock_enable;
	uint32_t reset = _instance.reset;
#if defined(CAN2_BASE)
	if (_instance.number == 1 && (can_used & CAN2Owner)) clocks = 0;
	if (_instance.number == 2 && !(can_used & CAN1Owner)) {
		clocks |= RCC_APB1ENR_CAN1EN;
		reset |= RCC_APB1RSTR_CAN1RST;
	}
#endif
	if (clocks) {
		RCC->APB1RSTR |= reset;
		RCC->APB1RSTR &= ~reset;
		RCC->APB1ENR &= ~clocks;
	}
	_irq_mask = _filter_mask = 0;
	_can = nullptr;
}

SysStatus BXCAN::Send(const Frame& frame)
{
	if (!_can) return SysStatus::NotInit;
	if (frame.length > sizeof(frame.data) || frame.id > IdMask(frame.extended)) return SysStatus::Error;
	const uint32_t tsr = _can->TSR;
	// A new TXRQ clears RQCP and the result bits. Let the TX IRQ collect them first.
	const uint32_t pending = (_irq_mask & CAN_IER_TMEIE) ? tsr : 0;
	uint32_t index;
	if ((tsr & CAN_TSR_TME0) && !(pending & CAN_TSR_RQCP0)) index = 0;
	else if ((tsr & CAN_TSR_TME1) && !(pending & CAN_TSR_RQCP1)) index = 1;
	else if ((tsr & CAN_TSR_TME2) && !(pending & CAN_TSR_RQCP2)) index = 2;
	else return SysStatus::Busy;
	auto& mailbox = _can->sTxMailBox[index];
	uint32_t lo, hi;
	std::memcpy(&lo, frame.data, sizeof(lo));
	std::memcpy(&hi, frame.data + sizeof(lo), sizeof(hi));
	mailbox.TDTR = frame.length;
	mailbox.TDLR = lo;
	mailbox.TDHR = hi;
	mailbox.TIR = EncodeId(frame.id, frame.extended) | (frame.remote ? CAN_TI0R_RTR : 0u) | CAN_TI0R_TXRQ;
	return SysStatus::OK;
}

SysStatus BXCAN::Receive(Frame& frame, Fifo fifo)
{
	if (!_can) return SysStatus::NotInit;
	const uint32_t index = static_cast<uint32_t>(fifo);
	if (index > 1) return SysStatus::Error;
	volatile uint32_t& status = index ? _can->RF1R : _can->RF0R;
	if (!(status & CAN_RF0R_FMP0)) return SysStatus::Busy;
	ReadFrame(frame, index, status);
	return SysStatus::OK;
}

void BXCAN::ReadFrame(Frame& frame, uint32_t index, volatile uint32_t& status)
{
	const auto& mailbox = _can->sFIFOMailBox[index];
	const uint32_t id = mailbox.RIR;
	const uint32_t length = mailbox.RDTR & CAN_RDT0R_DLC;
	const uint32_t lo = mailbox.RDLR, hi = mailbox.RDHR;
	status = CAN_RF0R_RFOM0; // FIFO0 and FIFO1 use the same field layout.
	frame.extended = (id & CAN_RI0R_IDE) != 0;
	frame.remote = (id & CAN_RI0R_RTR) != 0;
	frame.id = frame.extended ? id >> CAN_RI0R_EXID_Pos : id >> CAN_RI0R_STID_Pos;
	frame.length = static_cast<uint8_t>(length <= sizeof(frame.data) ? length : sizeof(frame.data));
	std::memcpy(frame.data, &lo, sizeof(lo));
	std::memcpy(frame.data + sizeof(lo), &hi, sizeof(hi));
}

void BXCAN::HandleRx(Fifo fifo)
{
	const uint32_t index = static_cast<uint32_t>(fifo);
	const auto source = index ? IRQ::Rx1 : IRQ::Rx0;
	if (!(_can->IER & static_cast<uint32_t>(source))) return;
	volatile uint32_t& status = index ? _can->RF1R : _can->RF0R;
	const uint32_t flags = status;
	const bool overrun = (flags & CAN_RF0R_FOVR0) != 0;
	if (overrun) status = CAN_RF0R_FOVR0;
	if (flags & CAN_RF0R_FMP0) {
		Frame frame;
		ReadFrame(frame, index, status);
		OnReceive(fifo, frame);
	}
	if (overrun) OnReceiveOverflow(fifo);
}

void BXCAN::HandleTx()
{
	if (!(_can->IER & CAN_IER_TMEIE)) return;
	uint32_t status = _can->TSR;
	const uint32_t completed = status & TxDone;
	if (!completed) return;
	_can->TSR = completed;
	for (uint8_t index = 0; index < MailboxCount; ++index, status >>= 8) {
		if (!(status & CAN_TSR_RQCP0)) continue;
		TxResult result = TxResult::Aborted;
		if (status & CAN_TSR_TXOK0) result = TxResult::Sent;
		else if (status & CAN_TSR_ALST0) result = TxResult::ArbitrationLost;
		else if (status & CAN_TSR_TERR0) result = TxResult::Error;
		OnTransmit(index, result);
	}
}

void BXCAN::HandleError()
{
	if (!(_can->IER & CAN_IER_ERRIE) || !(_can->MSR & CAN_MSR_ERRI)) return;
	const uint32_t error = _can->ESR;
	_can->ESR = 0; // Only LEC is writable.
	_can->MSR = CAN_MSR_ERRI;
	OnError(error);
}
#endif
