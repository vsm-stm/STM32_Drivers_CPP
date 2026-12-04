#include "system.hpp"

#if defined(USB) || defined(USB_DRD_FS)
#include "usb_device.hpp"

namespace {
#if defined(USB_DRD_FS)
const auto block = USB_DRD_FS;
using PmaWord = uint32_t;
constexpr uintptr_t PmaBase = USB_DRD_PMAADDR;
constexpr uint16_t PmaBytes = USB_DRD_PMA_SIZE;
constexpr uint32_t RxComplete = USB_EP_VTRX, TxComplete = USB_EP_VTTX;
constexpr uint32_t Setup = USB_EP_SETUP;
constexpr uint32_t PlainEndpointBits = USB_CHEP_UTYPE | USB_CHEP_ADDR | USB_CHEP_KIND;
// ES0547/ES0548/ES0549: allow 800 ns after VTRX at up to 64 MHz.
// One extra tick covers the phase of the first SysTick sample.
constexpr uint32_t PmaRxDelayTicks = (800ULL * 64000000U + 999999999U) / 1000000000U + 1U;
#else
const auto block = USB;
using PmaWord = uint16_t;
constexpr uintptr_t PmaBase = USB_PMAADDR;
constexpr uint16_t PmaBytes = 1024;
constexpr uint32_t RxComplete = USB_EP_CTR_RX, TxComplete = USB_EP_CTR_TX;
constexpr uint32_t Setup = USB_EP_SETUP;
constexpr uint32_t PlainEndpointBits = USB_EP_T_FIELD | USB_EPADDR_FIELD | USB_EP_KIND;
#endif

// The endpoint status and data toggle fields are write-one-to-toggle. The
// completion flags are write-zero-to-clear, so write ones to preserve them.
constexpr uint32_t CompletionBits = RxComplete | TxComplete;
constexpr uint32_t RxStatus = 3U << 12, TxStatus = 3U << 4;
constexpr uint32_t RxToggle = 1U << 14, TxToggle = 1U << 6;
constexpr uint32_t Disabled = 0, Stall = 1, Nak = 2, Valid = 3;
constexpr uint16_t TableBytes = 8 * 8;
constexpr uint16_t ControlSize = 64;
constexpr uint32_t UsbIrqMask = USB_CNTR_RESETM | USB_CNTR_CTRM | USB_CNTR_SUSPM | USB_CNTR_WKUPM;

volatile PmaWord& EndpointRegister(uint8_t ep)
{
#if defined(USB_DRD_FS)
	return *reinterpret_cast<volatile PmaWord*>(USB_DRD_BASE + ep * 4U);
#else
	return *reinterpret_cast<volatile PmaWord*>(USB_BASE + ep * 4U);
#endif
}

void SetStatus(uint8_t ep, bool in, uint32_t status, bool reset_toggle = false)
{
	auto& reg = EndpointRegister(ep);
	const auto current = reg;
	const uint32_t mask = in ? TxStatus : RxStatus;
	const uint32_t value = status << (in ? 4 : 12);
	const uint32_t toggle = reset_toggle ? (in ? TxToggle : RxToggle) : 0U;
	reg = (current & PlainEndpointBits) | CompletionBits
		| ((current ^ value) & mask) | (current & toggle);
}

void ClearCompletion(uint8_t ep, uint32_t flags)
{
	auto& reg = EndpointRegister(ep);
	reg = (reg & PlainEndpointBits) | (CompletionBits & ~flags);
}

void ResetEndpoint(uint8_t ep, uint32_t type)
{
	auto& reg = EndpointRegister(ep);
	reg = (reg & (RxStatus | TxStatus | RxToggle | TxToggle)) | type | ep;
}

constexpr uint16_t RoundPma(uint16_t size)
{
	return (size + sizeof(PmaWord) - 1U) & ~(sizeof(PmaWord) - 1U);
}

constexpr uint16_t RxCapacity(uint8_t size)
{
	return size > 62 ? 64 : RoundPma(size);
}

uint16_t RxCountField(uint8_t size)
{
	return size > 62 ? (1U << 15) | (1U << 10) : ((size + 1U) / 2U) << 10;
}

void SetBufferCount(uint8_t ep, bool in, uint16_t offset, uint16_t count)
{
#if defined(USB_DRD_FS)
	auto& desc = USB_DRD_PMA_BUFF[ep];
	(in ? desc.TXBD : desc.RXBD) = offset | (uint32_t{count} << 16);
#else
	auto* desc = reinterpret_cast<volatile uint16_t*>(PmaBase + ep * 8U + (in ? 0U : 4U));
	desc[0] = offset;
	desc[1] = count;
#endif
}

uint16_t ReceivedCount(uint8_t ep)
{
#if defined(USB_DRD_FS)
	return (USB_DRD_PMA_BUFF[ep].RXBD >> 16) & 0x3FFU;
#else
	return *reinterpret_cast<volatile uint16_t*>(PmaBase + ep * 8U + 6U) & 0x3FFU;
#endif
}

void CopyToPma(uint16_t offset, const uint8_t* src, uint8_t size)
{
	auto* dst = reinterpret_cast<volatile PmaWord*>(PmaBase + offset);
	for (uint8_t copied = 0; copied < size;) {
		PmaWord word = 0;
		for (uint8_t byte = 0; byte < sizeof(PmaWord) && copied < size; ++byte)
			word |= PmaWord{src[copied++]} << (8U * byte);
		*dst++ = word;
	}
}

void CopyFromPma(uint16_t offset, uint8_t* dst, uint8_t size)
{
	auto* src = reinterpret_cast<volatile PmaWord*>(PmaBase + offset);
	for (uint8_t copied = 0; copied < size;) {
		PmaWord word = *src++;
		for (uint8_t byte = 0; byte < sizeof(PmaWord) && copied < size; ++byte) {
			dst[copied++] = static_cast<uint8_t>(word);
			word >>= 8;
		}
	}
}

bool ClockReady()
{
#if defined(USB_DRD_FS)
	const auto source = RCC->CCIPR2 & RCC_CCIPR2_USBSEL;
	const auto clocks = RCC->CR;
	const bool pll = (clocks & RCC_CR_PLLRDY) && (RCC->PLLCFGR & RCC_PLLCFGR_PLLQEN);
#if defined(RCC_CR_HSI48RDY)
	switch (source) {
	case 0: return clocks & RCC_CR_HSI48RDY;
	case RCC_CCIPR2_USBSEL_0: return clocks & RCC_CR_HSERDY;
	case RCC_CCIPR2_USBSEL_1: return pll;
	default: return false;
	}
#else
	// RM0454 and ST's shared G0 HAL differ on the HSE/PLLQ encodings for G0B0.
	// The application selects the route. Reject reserved values and sources
	// when neither possible generator is ready.
	return (source == RCC_CCIPR2_USBSEL_0 || source == RCC_CCIPR2_USBSEL_1)
		&& (pll || (clocks & RCC_CR_HSERDY));
#endif
#elif defined(STM32G4)
	const auto source = RCC->CCIPR & RCC_CCIPR_CLK48SEL;
	if (!source)
		return RCC->CRRCR & RCC_CRRCR_HSI48RDY;
	return source == RCC_CCIPR_CLK48SEL_1
		&& (RCC->CR & RCC_CR_PLLRDY) && (RCC->PLLCFGR & RCC_PLLCFGR_PLLQEN);
#else
	return RCC->CCIPR & RCC_CCIPR_HSI48SEL
		? (RCC->CRRCR & RCC_CRRCR_HSI48RDY) : (RCC->CR & RCC_CR_PLLRDY);
#endif
}
}

IRQn_Type USB_Device::IrqNumber()
{
#if defined(STM32G4)
	return USB_LP_IRQn; // Single-buffer control, bulk and interrupt use LP.
#elif defined(STM32G0B1xx) || defined(STM32G0C1xx)
	return USB_UCPD1_2_IRQn;
#else
	return USB_IRQn;
#endif
}

bool USB_Device::HardwareInit()
{
	if (!ClockReady())
		return false;
#if defined(USB_DRD_FS)
	constexpr uint32_t timer = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_CLKSOURCE_Msk;
	if ((SysTick->CTRL & timer) != timer || SysTick->LOAD < PmaRxDelayTicks)
		return false;
	_pma_rx_ep = NoPendingPmaRx;
	SET_BIT(RCC->APBENR1, RCC_APBENR1_USBEN);
	(void)RCC->APBENR1;
	SET_BIT(RCC->APBRSTR1, RCC_APBRSTR1_USBRST);
	CLEAR_BIT(RCC->APBRSTR1, RCC_APBRSTR1_USBRST);
	constexpr uint32_t reset = USB_CNTR_USBRST;
#elif defined(STM32G4)
	SET_BIT(RCC->APB1ENR1, RCC_APB1ENR1_USBEN);
	(void)RCC->APB1ENR1;
	SET_BIT(RCC->APB1RSTR1, RCC_APB1RSTR1_USBRST);
	CLEAR_BIT(RCC->APB1RSTR1, RCC_APB1RSTR1_USBRST);
	constexpr uint32_t reset = USB_CNTR_FRES;
#else
	SET_BIT(RCC->APB1ENR, RCC_APB1ENR_USBEN);
	(void)RCC->APB1ENR;
	SET_BIT(RCC->APB1RSTR, RCC_APB1RSTR_USBRST);
	CLEAR_BIT(RCC->APB1RSTR, RCC_APB1RSTR_USBRST);
	constexpr uint32_t reset = USB_CNTR_FRES;
#endif
	block->CNTR = reset;
	System::Delay_ms(2); // Let the transceiver settle after leaving power-down.
	block->CNTR = 0;
	block->ISTR = 0;
#if !defined(USB_DRD_FS)
	block->BTABLE = 0;
#endif
	return true;
}

void USB_Device::HardwareConnect(bool connect)
{
	if (connect) {
		block->CNTR = UsbIrqMask;
		SET_BIT(block->BCDR, USB_BCDR_DPPU);
	} else {
		CLEAR_BIT(block->BCDR, USB_BCDR_DPPU);
	}
}

void USB_Device::HardwareStop()
{
	HardwareConnect(false);
#if defined(USB_DRD_FS)
	_pma_rx_ep = NoPendingPmaRx;
	block->CNTR = USB_CNTR_USBRST | USB_CNTR_PDWN;
	CLEAR_BIT(RCC->APBENR1, RCC_APBENR1_USBEN);
#elif defined(STM32G4)
	block->CNTR = USB_CNTR_FRES | USB_CNTR_PDWN;
	CLEAR_BIT(RCC->APB1ENR1, RCC_APB1ENR1_USBEN);
#else
	block->CNTR = USB_CNTR_FRES | USB_CNTR_PDWN;
	CLEAR_BIT(RCC->APB1ENR, RCC_APB1ENR_USBEN);
#endif
}

bool USB_Device::FitsEndpoints() const
{
	uint16_t total = TableBytes + 2 * ControlSize;
	for (uint8_t ep = 1; ep < EndpointCount; ++ep) {
		const auto& endpoint = _endpoints[ep];
		if (endpoint.tx_size && endpoint.rx_size && endpoint.tx_type != endpoint.rx_type)
			return false;
		total += RoundPma(endpoint.tx_size) + RxCapacity(endpoint.rx_size);
	}
	return total <= PmaBytes;
}

void USB_Device::ResetHardwareEndpoints()
{
	ResetEndpoint(0, 0);
	ConfigureHardwareEndpoints(false);
}

void USB_Device::ConfigureHardwareEndpoints(bool enabled)
{
	uint16_t pos = TableBytes + 2 * ControlSize;
	for (uint8_t ep = 1; ep < EndpointCount; ++ep) {
		const auto& endpoint = _endpoints[ep];
		const uint8_t type = endpoint.tx_size ? endpoint.tx_type : endpoint.rx_type;
		ResetEndpoint(ep, (type == 3 ? 3U : 0U) << 9);
		if (enabled && endpoint.tx_size) {
			_tx_pma[ep] = pos;
			pos += RoundPma(endpoint.tx_size);
			SetStatus(ep, true, Nak);
		}
		if (enabled && endpoint.rx_size) {
			_rx_pma[ep] = pos;
			pos += RxCapacity(endpoint.rx_size);
			SetStatus(ep, false, Nak);
		}
	}
}

void USB_Device::OpenControl()
{
	ResetEndpoint(0, 1U << 9);
	_tx_pma[0] = TableBytes;
	_rx_pma[0] = TableBytes + ControlSize;
	SetStatus(0, true, Nak);
	ArmOut(0);
}

void USB_Device::SetAddress(uint8_t address)
{
	block->DADDR = USB_DADDR_EF | address;
}

void USB_Device::StallControl()
{
	SetStatus(0, true, Stall);
	SetStatus(0, false, Stall);
}

void USB_Device::HaltEndpoint(uint8_t ep, bool in, bool halt)
{
	SetStatus(ep, in, halt ? Stall : Nak, !halt);
}

void USB_Device::ArmOut(uint8_t ep)
{
	SetBufferCount(ep, false, _rx_pma[ep], RxCountField(ep ? _endpoints[ep].rx_size : ControlSize));
	SetStatus(ep, false, Valid);
}

bool USB_Device::StartIn(uint8_t ep, const uint8_t* data, uint8_t size)
{
	CopyToPma(_tx_pma[ep], data, size);
	SetBufferCount(ep, true, _tx_pma[ep], size);
	SetStatus(ep, true, Valid);
	return true;
}

void USB_Device::HandleIRQ()
{
	const uint32_t status = block->ISTR;
#if defined(USB_DRD_FS)
	const uint32_t active = status & block->CNTR;
#else
	const uint32_t active = status;
#endif
	if (active & USB_ISTR_RESET) {
		block->ISTR = static_cast<PmaWord>(~USB_ISTR_RESET);
		BusReset();
		return;
	}
	const uint32_t power = active & (USB_ISTR_SUSP | USB_ISTR_WKUP);
	if (power) {
		block->ISTR = static_cast<PmaWord>(~power);
		SetSuspended(power == USB_ISTR_SUSP);
	}
	if (!(active & USB_ISTR_CTR))
		return;

	const auto ep = static_cast<uint8_t>(status & 0x0F);
	if (ep >= EndpointCount)
		return;
	const auto events = EndpointRegister(ep);
#if defined(USB_DRD_FS)
	if (events & RxComplete) {
		_pma_rx_start = SysTick->VAL;
		// Keep VTRX set so the controller retains this packet in PMA.
		// Mask the USB sources while main handles it. The shared NVIC line
		// stays available to UCPD.
		CLEAR_BIT(block->CNTR, UsbIrqMask);
		_pma_rx_ep = ep;
		return;
	}
#endif
	HandlePmaEndpoint(ep, events);
}

#if defined(USB_DRD_FS)
void USB_Device::Process()
{
	const uint8_t ep = _pma_rx_ep;
	if (ep == NoPendingPmaRx)
		return;

	const uint32_t start = _pma_rx_start;
	const uint32_t now = SysTick->VAL;
	const uint32_t elapsed = start >= now ? start - now : start + SysTick->LOAD + 1U - now;
	if (elapsed < PmaRxDelayTicks)
		return;

	_pma_rx_ep = NoPendingPmaRx;
	if (block->ISTR & USB_ISTR_RESET) {
		block->ISTR = ~static_cast<uint32_t>(USB_ISTR_RESET);
		BusReset();
	} else {
		HandlePmaEndpoint(ep, EndpointRegister(ep));
	}
	SET_BIT(block->CNTR, UsbIrqMask);
}
#endif

void USB_Device::HandlePmaEndpoint(uint8_t ep, uint32_t events)
{
	const bool setup = !ep && (events & (RxComplete | Setup)) == (RxComplete | Setup);
	const uint16_t length = events & RxComplete ? ReceivedCount(ep) : 0U;
	if (setup && length == 8) {
		uint8_t packet[8];
		CopyFromPma(_rx_pma[0], packet, sizeof(packet));
		ClearCompletion(0, CompletionBits);
		if ((events & TxComplete) && _control == Control::StatusIn)
			InComplete(0);
		SetStatus(0, true, Nak);
		ArmOut(0);
		SetupPacket(packet);
		return;
	}
	if (events & TxComplete) {
		ClearCompletion(ep, TxComplete);
		InComplete(ep);
	}
	if (!(events & RxComplete))
		return;

	if (!ep) {
		if (auto* data = ControlOutBuffer(length))
			CopyFromPma(_rx_pma[0], data, length);
		ClearCompletion(0, RxComplete);
		OutComplete(0, length < 256 ? length : 255);
	} else if (_endpoints[ep].rx) {
		if (length <= _endpoints[ep].rx_size) {
			CopyFromPma(_rx_pma[ep], _endpoints[ep].rx, length);
			ClearCompletion(ep, RxComplete);
			OutComplete(ep, length);
		} else {
			ClearCompletion(ep, RxComplete);
			TransferError(ep, false);
		}
	} else {
		ClearCompletion(ep, RxComplete);
	}
}
#endif
