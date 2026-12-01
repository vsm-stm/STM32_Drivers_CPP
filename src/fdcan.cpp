#include "fdcan.hpp"

#if defined(FDCAN1_BASE) && (defined(STM32G0) || defined(STM32G4))
#include <cstring>

namespace {
uint32_t active_instances = 0;
FDCAN::Clock shared_clock{};
constexpr uint32_t InitTimeoutMs = 100;
constexpr uint32_t StandardIdMask = 0x7ff;
constexpr uint32_t ExtendedIdMask = 0x1fffffff;
constexpr uint32_t RxIrqs = uint32_t(FDCAN::IRQ::Rx0) | uint32_t(FDCAN::IRQ::Rx1);
constexpr uint32_t StatusIrqs = uint32_t(FDCAN::IRQ::Tx) | uint32_t(FDCAN::IRQ::Error);
constexpr uint32_t AllFlags = (FDCAN_IR_ARA << 1) - 1u;

// Fixed Message RAM layout on STM32G0/G4. All offsets are in 32-bit words.
constexpr uint32_t StandardFilters = 28, ExtendedFilters = 8, FifoDepth = 3;
constexpr uint32_t FrameWords = 2 + 64 / sizeof(uint32_t), EventWords = 2;
constexpr uint32_t ExtOffset = StandardFilters;
constexpr uint32_t RxOffset = ExtOffset + 2 * ExtendedFilters;
constexpr uint32_t EventOffset = RxOffset + 2 * FifoDepth * FrameWords;
constexpr uint32_t TxOffset = EventOffset + FifoDepth * EventWords;
constexpr uint32_t InstanceWords = TxOffset + FifoDepth * FrameWords;
static_assert(InstanceWords * sizeof(uint32_t) == 848);

// FDCAN Message RAM element format (both TX and RX).
constexpr uint32_t ExtId = 1u << 30, Remote = 1u << 29, StandardIdPos = 18;
constexpr uint32_t DlcPos = 16, DlcMask = 15, Brs = 1u << 20, Fdf = 1u << 21, StoreTxEvent = 1u << 23;
constexpr uint8_t PayloadLengths[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64};

volatile uint32_t* MessageRam(uint32_t index)
{
	return reinterpret_cast<volatile uint32_t*>(SRAMCAN_BASE) + index * InstanceWords;
}

uint32_t IdMask(bool extended)
{
	return extended ? ExtendedIdMask : StandardIdMask;
}

uint32_t DecodeId(uint32_t word)
{
	return (word & ExtId) ? word & ExtendedIdMask : (word >> StandardIdPos) & StandardIdMask;
}

int EncodeDlc(uint8_t length)
{
	if (length <= 8) return length;
	for (int code = 9; code <= 15; ++code)
		if (PayloadLengths[code] == length) return code;
	return -1;
}

void EnableClock(bool enable)
{
#if defined(STM32G0)
	auto& reg = RCC->APBENR1;
	constexpr uint32_t mask = RCC_APBENR1_FDCANEN;
#else
	auto& reg = RCC->APB1ENR1;
	constexpr uint32_t mask = RCC_APB1ENR1_FDCANEN;
#endif
	if (enable) {
		reg |= mask;
		(void)(reg & mask);
	} else reg &= ~mask;
}

void ResetBlock(FDCAN::ClockSource source)
{
#if defined(STM32G0)
	auto& reset = RCC->APBRSTR1;
	constexpr uint32_t reset_mask = RCC_APBRSTR1_FDCANRST;
	auto& mux = RCC->CCIPR2;
	constexpr uint32_t mux_mask = RCC_CCIPR2_FDCANSEL;
	constexpr uint32_t pclk = 0, hse = RCC_CCIPR2_FDCANSEL_1, pllq = RCC_CCIPR2_FDCANSEL_0;
#else
	auto& reset = RCC->APB1RSTR1;
	constexpr uint32_t reset_mask = RCC_APB1RSTR1_FDCANRST;
	auto& mux = RCC->CCIPR;
	constexpr uint32_t mux_mask = RCC_CCIPR_FDCANSEL;
	constexpr uint32_t pclk = RCC_CCIPR_FDCANSEL_1, hse = 0, pllq = RCC_CCIPR_FDCANSEL_0;
#endif
	reset |= reset_mask;
	reset &= ~reset_mask;
	const uint32_t select = source == FDCAN::ClockSource::PCLK1 ? pclk
		: source == FDCAN::ClockSource::HSE ? hse : pllq;
	mux = (mux & ~mux_mask) | select;
}

bool EnterInit(FDCAN_GlobalTypeDef* can)
{
	can->CCCR |= FDCAN_CCCR_INIT;
	return System::WaitBits(can->CCCR, FDCAN_CCCR_INIT, FDCAN_CCCR_INIT, InitTimeoutMs);
}

bool RegisterIRQ(IRQn_Type line, IIRQHandler& handler)
{
	const bool enabled = NVIC_GetEnableIRQ(line) != 0;
	NVIC_DisableIRQ(line);
	const bool registered = IRQ_Registry::Register(line, &handler) == SysInitStatus::InitOK;
	if (registered || enabled) NVIC_EnableIRQ(line);
	return registered;
}

void UnregisterIRQ(IRQn_Type line, IIRQHandler& handler)
{
	const bool enabled = NVIC_GetEnableIRQ(line) != 0;
	NVIC_DisableIRQ(line);
	IRQ_Registry::Unregister(line, &handler);
	if (IRQ_Registry::HasHandlers(line)) {
		if (enabled) NVIC_EnableIRQ(line);
	} else NVIC_ClearPendingIRQ(line);
}
}

bool FDCAN::ConfigureClock(Clock clock)
{
	if (clock.pclk_hz != System::APB1BusClock) return false;
	if (clock.hse_hz) {
		const uint32_t hse = ClockSystem::GetHSEClock();
		if (!(RCC->CR & RCC_CR_HSERDY) || (hse && hse != clock.hse_hz)) return false;
	}
	if (clock.source == ClockSource::PLLQ && (!(RCC->CR & RCC_CR_PLLRDY)
		|| (RCC->PLLCFGR & PLLQMask) != clock.pll_config)) return false;

	if (shared_clock.fdcan_hz) {
		if (!(shared_clock == clock)) return false;
		if (!active_instances) EnableClock(true);
		return true;
	}

	if (clock.source == ClockSource::PLLQ) RCC->PLLCFGR |= RCC_PLLCFGR_PLLQEN;
	EnableClock(true);
	ResetBlock(clock.source);
	if (!EnterInit(FDCAN1)) {
		EnableClock(false);
		return false;
	}
	FDCAN1->CCCR |= FDCAN_CCCR_CCE;
	FDCAN_CONFIG->CKDIV = clock.divider_code;
	shared_clock = clock;
	return true;
}

SysInitStatus FDCAN::Apply(Clock clock, uint32_t nbtp, uint32_t dbtp, bool fd, uint8_t tdco,
	std::span<const Filter> filters, Mode mode, IRQ irq)
{
	const uint32_t owner = 1u << _instance.index;
	const uint32_t irq_bits = uint32_t(irq);
	if (_can || (active_instances & owner) || (irq_bits & ~(RxIrqs | StatusIrqs)))
		return SysInitStatus::InitError;

	uint32_t standard = 0, extended = 0;
	for (const Filter& filter : filters) {
		if ((filter.id | filter.mask) & ~IdMask(filter.extended)) return SysInitStatus::InitError;
		if (filter.fifo != Fifo::FIFO0 && filter.fifo != Fifo::FIFO1) return SysInitStatus::InitError;
		if (filter.extended) ++extended;
		else ++standard;
	}
	if (standard > StandardFilters || extended > ExtendedFilters) return SysInitStatus::InitError;

	uint32_t cccr = FDCAN_CCCR_INIT | FDCAN_CCCR_CCE;
	switch (mode) {
	case Mode::Normal: break;
	case Mode::ListenOnly: cccr |= FDCAN_CCCR_MON; break;
	case Mode::Loopback: cccr |= FDCAN_CCCR_TEST; break;
	case Mode::SilentLoopback: cccr |= FDCAN_CCCR_MON | FDCAN_CCCR_TEST; break;
	default: return SysInitStatus::InitError;
	}
	if (!ConfigureClock(clock)) return SysInitStatus::InitError;
	auto* const can = reinterpret_cast<FDCAN_GlobalTypeDef*>(_instance.base);
	if (!EnterInit(can)) {
		if (!active_instances) EnableClock(false);
		return SysInitStatus::InitError;
	}
	_can = can;
	can->ILE = 0;
	can->IE = 0;
	can->CCCR |= FDCAN_CCCR_CCE;
	can->CCCR = cccr | (fd ? FDCAN_CCCR_FDOE | FDCAN_CCCR_BRSE : 0u);
	if (cccr & FDCAN_CCCR_TEST) can->TEST = FDCAN_TEST_LBCK;
	can->NBTP = nbtp;
	can->DBTP = dbtp;
	can->TDCR = uint32_t(tdco) << FDCAN_TDCR_TDCO_Pos;
	can->TXBC = 0; // FIFO order.
	can->XIDAM = ExtendedIdMask;
	WriteFilters(filters);
	can->RXGFC = (2u << FDCAN_RXGFC_ANFS_Pos) | (2u << FDCAN_RXGFC_ANFE_Pos)
		| (standard << FDCAN_RXGFC_LSS_Pos) | (extended << FDCAN_RXGFC_LSE_Pos);
	can->IR = AllFlags;
	can->ILS = FDCAN_ILS_SMSG | FDCAN_ILS_TFERR | FDCAN_ILS_MISC | FDCAN_ILS_BERR | FDCAN_ILS_PERR;

	const bool rx = (irq_bits & RxIrqs) != 0;
	const bool status = (irq_bits & StatusIrqs) != 0;
	const bool rx_registered = rx && RegisterIRQ(_instance.irq0, _rx_irq);
	const bool status_registered = (!rx || rx_registered) && status && RegisterIRQ(_instance.irq1, _status_irq);
	if ((!rx || rx_registered) && (!status || status_registered)) {
		_tx.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::High);
		_rx.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::High);
		can->CCCR &= ~FDCAN_CCCR_INIT;
		if (System::WaitBits(can->CCCR, FDCAN_CCCR_INIT, 0, InitTimeoutMs)) {
			active_instances |= owner;
			can->IE = irq_bits;
			can->ILE = (rx ? FDCAN_ILE_EINT0 : 0u) | (status ? FDCAN_ILE_EINT1 : 0u);
			return SysInitStatus::InitOK;
		}
		can->CCCR |= FDCAN_CCCR_INIT;
	}
	if (rx_registered) UnregisterIRQ(_instance.irq0, _rx_irq);
	if (status_registered) UnregisterIRQ(_instance.irq1, _status_irq);
	_can = nullptr;
	if (!active_instances) EnableClock(false);
	return SysInitStatus::InitError;
}

SysStatus FDCAN::DeInit()
{
	if (!_can) return SysStatus::NotInit;
	if (!EnterInit(_can)) return SysStatus::Error;
	const uint32_t irq_bits = _can->IE;
	_can->ILE = 0;
	_can->IE = 0;
	_can->CCCR |= FDCAN_CCCR_CCE; // Reset FIFO state and pending TX requests.
	_can->IR = AllFlags;
	if (irq_bits & RxIrqs) UnregisterIRQ(_instance.irq0, _rx_irq);
	if (irq_bits & StatusIrqs) UnregisterIRQ(_instance.irq1, _status_irq);
	_can = nullptr;
	active_instances &= ~(1u << _instance.index);
	if (!active_instances) EnableClock(false);
	return SysStatus::OK;
}

void FDCAN::WriteFilters(std::span<const Filter> filters)
{
	const auto ram = MessageRam(_instance.index);
	auto standard = ram;
	auto extended = ram + ExtOffset;
	for (const Filter& filter : filters) {
		constexpr uint32_t MaskFilter = 2u << 30;
		const uint32_t action = filter.fifo == Fifo::FIFO0 ? 1u : 2u;
		if (filter.extended) {
			*extended++ = (action << 29) | filter.id;
			*extended++ = MaskFilter | filter.mask;
		} else *standard++ = MaskFilter | (action << 27) | (filter.id << 16) | filter.mask;
	}
}

SysStatus FDCAN::Send(const Frame& frame)
{
	if (!_can) return SysStatus::NotInit;
	if (frame.id > IdMask(frame.extended)) return SysStatus::Error;
	uint32_t header = 0;
	switch (frame.format) {
	case Format::Classic:
		if (frame.length > 8) return SysStatus::Error;
		break;
	case Format::FD:
	case Format::FD_BRS:
		if (frame.remote || !(_can->CCCR & FDCAN_CCCR_FDOE)) return SysStatus::Error;
		header = Fdf | (frame.format == Format::FD_BRS ? Brs : 0u);
		break;
	default: return SysStatus::Error;
	}
	const int dlc = EncodeDlc(frame.length);
	if (dlc < 0) return SysStatus::Error;
	const uint32_t status = _can->TXFQS;
	if (status & FDCAN_TXFQS_TFQF) return SysStatus::Busy;
	const uint32_t index = (status & FDCAN_TXFQS_TFQPI) >> FDCAN_TXFQS_TFQPI_Pos;
	auto ram = MessageRam(_instance.index) + TxOffset + index * FrameWords;
	ram[0] = (frame.extended ? frame.id | ExtId : frame.id << StandardIdPos)
		| (frame.remote ? Remote : 0u);
	ram[1] = header | (uint32_t(dlc) << DlcPos) | ((_can->IE & FDCAN_IE_TEFNE) ? StoreTxEvent : 0u);
	if (!frame.remote) {
		const uint8_t* src = frame.data;
		ram += 2;
		uint32_t left = frame.length;
		for (; left >= sizeof(uint32_t); left -= sizeof(uint32_t), src += sizeof(uint32_t)) {
			uint32_t word;
			std::memcpy(&word, src, sizeof(word));
			*ram++ = word;
		}
		if (left) {
			uint32_t word = 0;
			for (uint32_t i = 0; i < left; ++i) word |= uint32_t(src[i]) << (8 * i);
			*ram = word;
		}
	}
	__DMB();
	_can->TXBAR = 1u << index;
	return SysStatus::OK;
}

void FDCAN::ReadFrame(Frame& frame, uint32_t fifo, uint32_t index)
{
	auto ram = MessageRam(_instance.index) + RxOffset + (fifo * FifoDepth + index) * FrameWords;
	const uint32_t id = *ram++;
	const uint32_t flags = *ram++;
	frame.id = DecodeId(id);
	frame.extended = (id & ExtId) != 0;
	frame.remote = (id & Remote) != 0;
	frame.format = !(flags & Fdf) ? Format::Classic : (flags & Brs) ? Format::FD_BRS : Format::FD;
	const uint32_t dlc = (flags >> DlcPos) & DlcMask;
	frame.length = frame.format == Format::Classic && dlc > 8 ? 8 : PayloadLengths[dlc];
	if (!frame.remote)
		for (uint32_t i = 0; i < frame.length; i += sizeof(uint32_t)) {
			const uint32_t word = *ram++;
			std::memcpy(frame.data + i, &word, sizeof(word));
		}
	__DMB();
	if (fifo) _can->RXF1A = index;
	else _can->RXF0A = index;
}

SysStatus FDCAN::Receive(Frame& frame, Fifo fifo)
{
	if (!_can) return SysStatus::NotInit;
	if (fifo != Fifo::FIFO0 && fifo != Fifo::FIFO1) return SysStatus::Error;
	const uint32_t status = fifo == Fifo::FIFO0 ? _can->RXF0S : _can->RXF1S;
	if (!(status & FDCAN_RXF0S_F0FL)) return SysStatus::Busy;
	ReadFrame(frame, uint32_t(fifo), (status & FDCAN_RXF0S_F0GI) >> FDCAN_RXF0S_F0GI_Pos);
	return SysStatus::OK;
}

void FDCAN::HandleRx()
{
	const uint32_t flags = _can->IR & _can->IE & RxIrqs;
	if (!flags) return;
	_can->IR = flags;
	// Acknowledge the IRQ before taking the count. New arrivals can then pend another IRQ.
	for (uint32_t fifo = 0; fifo < 2; ++fifo) {
		const uint32_t mask = fifo ? FDCAN_IR_RF1N | FDCAN_IR_RF1L : FDCAN_IR_RF0N | FDCAN_IR_RF0L;
		if (!(flags & mask)) continue;
		const uint32_t status = fifo ? _can->RXF1S : _can->RXF0S;
		uint32_t index = (status & FDCAN_RXF0S_F0GI) >> FDCAN_RXF0S_F0GI_Pos;
		Frame frame;
		for (uint32_t pending = status & FDCAN_RXF0S_F0FL; pending; --pending) {
			ReadFrame(frame, fifo, index);
			OnReceive(static_cast<Fifo>(fifo), frame);
			if (++index == FifoDepth) index = 0;
		}
		if (flags & (fifo ? FDCAN_IR_RF1L : FDCAN_IR_RF0L)) OnReceiveOverflow(static_cast<Fifo>(fifo));
	}
}

void FDCAN::HandleStatus()
{
	const uint32_t flags = _can->IR & _can->IE & StatusIrqs;
	if (!flags) return;
	_can->IR = flags;
	if (flags & (FDCAN_IR_TEFN | FDCAN_IR_TEFL)) {
		const uint32_t status = _can->TXEFS;
		uint32_t index = (status & FDCAN_TXEFS_EFGI) >> FDCAN_TXEFS_EFGI_Pos;
		const auto ram = MessageRam(_instance.index) + EventOffset;
		for (uint32_t pending = status & FDCAN_TXEFS_EFFL; pending; --pending) {
			const uint32_t id = ram[index * EventWords];
			_can->TXEFA = index;
			OnTransmit(DecodeId(id), (id & ExtId) != 0);
			if (++index == FifoDepth) index = 0;
		}
	}
	if (const uint32_t errors = flags & ~FDCAN_IR_TEFN) OnError(errors);
}
#endif
