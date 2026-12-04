#include "system.hpp"

#if defined(USB_OTG_FS)
#include "usb_device.hpp"
#include "gpio.hpp"

namespace {
const auto block = USB_OTG_FS;
const auto device = reinterpret_cast<USB_OTG_DeviceTypeDef*>(USB_OTG_FS_PERIPH_BASE + USB_OTG_DEVICE_BASE);
constexpr uint32_t IrqMask = USB_OTG_GINTMSK_USBRST | USB_OTG_GINTMSK_ENUMDNEM
	| USB_OTG_GINTMSK_RXFLVLM | USB_OTG_GINTMSK_IEPINT
	| USB_OTG_GINTMSK_USBSUSPM | USB_OTG_GINTMSK_WUIM;
constexpr uint32_t DmaIrqMask = DMA_SxCR_TCIE | DMA_SxCR_TEIE;
constexpr uint32_t FlushTx = USB_OTG_GRSTCTL_TXFFLSH | (0x10U << USB_OTG_GRSTCTL_TXFNUM_Pos);
constexpr uint32_t RxFifoWords = 128, TxFifoWords = 16;
constexpr uint32_t PhyClockTimeout = 20;

USB_OTG_INEndpointTypeDef& In(uint8_t ep)
{
	return *reinterpret_cast<USB_OTG_INEndpointTypeDef*>(USB_OTG_FS_PERIPH_BASE
		+ USB_OTG_IN_ENDPOINT_BASE + ep * USB_OTG_EP_REG_SIZE);
}

USB_OTG_OUTEndpointTypeDef& Out(uint8_t ep)
{
	return *reinterpret_cast<USB_OTG_OUTEndpointTypeDef*>(USB_OTG_FS_PERIPH_BASE
		+ USB_OTG_OUT_ENDPOINT_BASE + ep * USB_OTG_EP_REG_SIZE);
}

volatile uint32_t& Fifo(uint8_t ep)
{
	return *reinterpret_cast<volatile uint32_t*>(USB_OTG_FS_PERIPH_BASE
		+ USB_OTG_FIFO_BASE + ep * USB_OTG_FIFO_SIZE);
}

bool ClockReady()
{
#if defined(RCC_DCKCFGR2_CK48MSEL)
	if (RCC->DCKCFGR2 & RCC_DCKCFGR2_CK48MSEL) {
#if defined(STM32F412Cx) || defined(STM32F412Rx) || defined(STM32F412Vx) \
 || defined(STM32F412Zx) || defined(STM32F413xx) || defined(STM32F423xx)
		return RCC->CR & RCC_CR_PLLI2SRDY;
#else
		return RCC->CR & RCC_CR_PLLSAIRDY;
#endif
	}
#elif defined(RCC_DCKCFGR_CK48MSEL)
	if (RCC->DCKCFGR & RCC_DCKCFGR_CK48MSEL)
		return RCC->CR & RCC_CR_PLLSAIRDY;
#endif
	return RCC->CR & RCC_CR_PLLRDY;
}

uint32_t Turnaround(uint32_t hclk)
{
	constexpr uint32_t limits[] = {
		15000000U, 16000000U, 17200000U, 18500000U, 20000000U,
		21800000U, 24000000U, 27700000U, 32000000U
	};
	uint32_t clocks = 15;
	for (const auto limit : limits) {
		if (hclk < limit)
			break;
		--clocks;
	}
	return clocks << USB_OTG_GUSBCFG_TRDT_Pos;
}

void DisableIn(uint8_t ep)
{
	auto& in = In(ep);
	const auto ctl = in.DIEPCTL;
	if (ctl & USB_OTG_DIEPCTL_EPENA)
		in.DIEPCTL = ctl | USB_OTG_DIEPCTL_EPDIS | USB_OTG_DIEPCTL_SNAK;
}

void DisableOut(uint8_t ep)
{
	auto& out = Out(ep);
	const auto ctl = out.DOEPCTL;
	if (ctl & USB_OTG_DOEPCTL_EPENA)
		out.DOEPCTL = ctl | USB_OTG_DOEPCTL_EPDIS | USB_OTG_DOEPCTL_SNAK;
}

void ReadFifo(uint8_t* data, uint16_t size)
{
	for (uint16_t pos = 0; pos < size;) {
		uint32_t word = Fifo(0);
		if (!data) {
			pos += 4;
			continue;
		}
		for (uint8_t byte = 0; byte < 4 && pos < size; ++byte) {
			data[pos++] = static_cast<uint8_t>(word);
			word >>= 8;
		}
	}
}
}

IRQn_Type USB_Device::IrqNumber() { return OTG_FS_IRQn; }

bool USB_Device::FitsEndpoints() const
{
	// Each IN FIFO holds one full 64-byte packet. The shared RX FIFO also
	// covers the SETUP entries and two full data packets.
	static_assert(RxFifoWords + EndpointCount * TxFifoWords <= 320);
	return true;
}

bool USB_Device::SetUpDma(DMA_Sx& dma, DmaIRQ& handler, bool in)
{
	if (!dma.HasSelection())
		return true;
	DMA_Sx::StreamSettings settings{};
	settings.direction = DMA_Sx::DIR::Mem_To_Mem;
	settings.data_size = DMA_Sx::SIZE::Word;
	settings.pinc = in;
	settings.minc = !in;
	if (!in)
		settings.per_address = reinterpret_cast<uintptr_t>(&Fifo(0));
	if (dma.SetUp(settings) != SysInitStatus::InitOK)
		return false;

	const auto irq = dma.GetIRQn();
	const bool was_enabled = NVIC_GetEnableIRQ(irq);
	NVIC_DisableIRQ(irq);
	if (IRQ_Registry::Register(irq, &handler) != SysInitStatus::InitOK) {
		dma.Release();
		if (was_enabled)
			NVIC_EnableIRQ(irq);
		return false;
	}
	NVIC_SetPriority(irq, NVIC_GetPriority(IrqNumber()));
	dma.Enable_IRQ(DMA_Sx::IRQ::TC, false);
	dma.Enable_IRQ(DMA_Sx::IRQ::TE, false);
	NVIC_EnableIRQ(irq);
	return true;
}

void USB_Device::ReleaseDma(DMA_Sx& dma, DmaIRQ& handler)
{
	const auto irq = dma.GetIRQn();
	if (static_cast<int>(irq) < 0)
		return;
	const bool was_enabled = NVIC_GetEnableIRQ(irq);
	NVIC_DisableIRQ(irq);
	dma.Release();
	IRQ_Registry::Unregister(irq, &handler);
	if (was_enabled && IRQ_Registry::HasHandlers(irq))
		NVIC_EnableIRQ(irq);
}

bool USB_Device::HardwareInit()
{
	const uint32_t hclk = System::SystemCoreClock;
	if (hclk < 14200000U || !ClockReady())
		return false;

	PIN dm(GPIOA_BASE, 11, 10), dp(GPIOA_BASE, 12, 10), vbus(GPIOA_BASE, 9);
	dm.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::High);
	dp.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::High);
	vbus.SetUp(PIN::TYPE::INPUT_NO_Pull);

	SET_BIT(RCC->AHB2ENR, RCC_AHB2ENR_OTGFSEN);
	(void)RCC->AHB2ENR;
	SET_BIT(RCC->AHB2RSTR, RCC_AHB2RSTR_OTGFSRST);
	CLEAR_BIT(RCC->AHB2RSTR, RCC_AHB2RSTR_OTGFSRST);

	block->GAHBCFG = 0;
	block->GUSBCFG = USB_OTG_GUSBCFG_PHYSEL;
	auto& reset = block->GRSTCTL;
	if (!System::WaitBits(reset, USB_OTG_GRSTCTL_AHBIDL, USB_OTG_GRSTCTL_AHBIDL, PhyClockTimeout)) {
		HardwareStop();
		return false;
	}
	SET_BIT(reset, USB_OTG_GRSTCTL_CSRST);
	if (!System::WaitBits(reset, USB_OTG_GRSTCTL_CSRST, 0, PhyClockTimeout)) {
		HardwareStop();
		return false;
	}
	block->GUSBCFG = USB_OTG_GUSBCFG_PHYSEL | USB_OTG_GUSBCFG_FDMOD | Turnaround(hclk);
	// Switching the core role can pass through its internal ID debounce.
	System::Delay_ms(30);
	device->DCTL = USB_OTG_DCTL_SDIS;
	block->GCCFG = USB_OTG_GCCFG_PWRDWN
#if defined(USB_OTG_GCCFG_VBDEN)
		| USB_OTG_GCCFG_VBDEN;
#else
		| USB_OTG_GCCFG_VBUSBSEN;
#endif
	device->DCFG = (3U << USB_OTG_DCFG_DSPD_Pos) | USB_OTG_DCFG_NZLSOHSK;
	block->GRXFSIZ = RxFifoWords;
	block->DIEPTXF0_HNPTXFSIZ = (TxFifoWords << 16) | RxFifoWords;
	for (uint8_t ep = 1; ep < EndpointCount; ++ep)
		block->DIEPTXF[ep - 1] = (TxFifoWords << 16) | (RxFifoWords + ep * TxFifoWords);

	block->GINTMSK = 0;
	block->GINTSTS = USB_OTG_GINTSTS_USBRST | USB_OTG_GINTSTS_ENUMDNE
		| USB_OTG_GINTSTS_USBSUSP | USB_OTG_GINTSTS_WKUINT;
	_dma_tx_ep = _dma_rx_ep = 0;
	_tx_ack = _reset_pending = _fault = _status_deferred = false;
	if (!SetUpDma(_dma_tx, _tx_irq, true) || !SetUpDma(_dma_rx, _rx_irq, false)) {
		HardwareStop();
		return false;
	}
	return true;
}

void USB_Device::HardwareConnect(bool connect)
{
	if (connect) {
		block->GINTMSK = IrqMask;
		SET_BIT(block->GAHBCFG, USB_OTG_GAHBCFG_GINT);
		CLEAR_BIT(device->DCTL, USB_OTG_DCTL_SDIS);
	} else {
		SET_BIT(device->DCTL, USB_OTG_DCTL_SDIS);
	}
}

void USB_Device::HardwareStop()
{
	HardwareConnect(false);
	block->GINTMSK = 0;
	block->GAHBCFG = 0;
	ReleaseDma(_dma_tx, _tx_irq);
	ReleaseDma(_dma_rx, _rx_irq);
	CLEAR_BIT(RCC->AHB2ENR, RCC_AHB2ENR_OTGFSEN);
}

void USB_Device::ResetHardwareEndpoints()
{
	device->DAINTMSK = 0;
	device->DIEPMSK = USB_OTG_DIEPMSK_XFRCM | USB_OTG_DIEPMSK_TOM;
	device->DOEPMSK = 0;
	for (uint8_t ep = 0; ep < EndpointCount; ++ep) {
		In(ep).DIEPINT = 0xFFU;
		Out(ep).DOEPINT = 0xFFU;
		_rx_length[ep] = 0;
	}
	ConfigureHardwareEndpoints(false);
	// Issued while disconnected or handling bus reset, before the next IN token.
	block->GRSTCTL = FlushTx;
}

void USB_Device::ConfigureHardwareEndpoints(bool enabled)
{
	uint32_t in_mask = 1;
	for (uint8_t ep = 1; ep < EndpointCount; ++ep) {
		DisableIn(ep);
		DisableOut(ep);
		In(ep).DIEPINT = 0xFFU;
		Out(ep).DOEPINT = 0xFFU;
		const auto& endpoint = _endpoints[ep];
		if (enabled && endpoint.tx_size) {
			In(ep).DIEPCTL = endpoint.tx_size | (endpoint.tx_type << USB_OTG_DIEPCTL_EPTYP_Pos)
				| (ep << USB_OTG_DIEPCTL_TXFNUM_Pos) | USB_OTG_DIEPCTL_USBAEP
				| USB_OTG_DIEPCTL_SD0PID_SEVNFRM | USB_OTG_DIEPCTL_SNAK;
			in_mask |= 1U << ep;
		}
		if (enabled && endpoint.rx_size)
			Out(ep).DOEPCTL = endpoint.rx_size | (endpoint.rx_type << USB_OTG_DOEPCTL_EPTYP_Pos)
				| USB_OTG_DOEPCTL_USBAEP | USB_OTG_DOEPCTL_SD0PID_SEVNFRM | USB_OTG_DOEPCTL_SNAK;
	}
	device->DAINTMSK = in_mask;
}

void USB_Device::OpenControl()
{
	In(0).DIEPCTL = USB_OTG_DIEPCTL_USBAEP | USB_OTG_DIEPCTL_SNAK;
	Out(0).DOEPCTL = USB_OTG_DOEPCTL_USBAEP;
	ArmOut(0);
}

void USB_Device::SetAddress(uint8_t address)
{
	MODIFY_REG(device->DCFG, USB_OTG_DCFG_DAD, uint32_t{address} << USB_OTG_DCFG_DAD_Pos);
}

void USB_Device::StallControl()
{
	SET_BIT(In(0).DIEPCTL, USB_OTG_DIEPCTL_STALL);
	SET_BIT(Out(0).DOEPCTL, USB_OTG_DOEPCTL_STALL);
	ArmOut(0);
}

void USB_Device::HaltEndpoint(uint8_t ep, bool in, bool halt)
{
	if (in) {
		DisableIn(ep);
		MODIFY_REG(In(ep).DIEPCTL, USB_OTG_DIEPCTL_STALL,
			halt ? USB_OTG_DIEPCTL_STALL : USB_OTG_DIEPCTL_SD0PID_SEVNFRM);
	} else {
		DisableOut(ep);
		MODIFY_REG(Out(ep).DOEPCTL, USB_OTG_DOEPCTL_STALL,
			halt ? USB_OTG_DOEPCTL_STALL : USB_OTG_DOEPCTL_SD0PID_SEVNFRM);
	}
}

void USB_Device::ArmOut(uint8_t ep)
{
	auto& out = Out(ep);
	out.DOEPTSIZ = (1U << USB_OTG_DOEPTSIZ_PKTCNT_Pos) | (ep ? _endpoints[ep].rx_size
		: (3U << USB_OTG_DOEPTSIZ_STUPCNT_Pos) | 64U);
	SET_BIT(out.DOEPCTL, USB_OTG_DOEPCTL_EPENA | USB_OTG_DOEPCTL_CNAK);
}

bool USB_Device::StartIn(uint8_t ep, const uint8_t* data, uint8_t size)
{
	auto& in = In(ep);
	if ((in.DIEPCTL & USB_OTG_DIEPCTL_EPENA) || (block->GRSTCTL & USB_OTG_GRSTCTL_TXFFLSH))
		return false;

	const auto source = reinterpret_cast<uintptr_t>(data);
	const bool dma = ep && _dma_tx.HasSelection() && size && !((source | size) & 3U);
	if (dma && _dma_tx_ep)
		return false;
	in.DIEPINT = USB_OTG_DIEPINT_XFRC | USB_OTG_DIEPINT_TOC;
	in.DIEPTSIZ = (1U << USB_OTG_DIEPTSIZ_PKTCNT_Pos) | size;
	if (dma) {
		if (_cache == System::CachePolicy::Cacheable)
			System::CacheClean(data, size);
		_dma_tx.SetPerAddr(source);
		_dma_tx.PrepareTransfer(reinterpret_cast<uintptr_t>(&Fifo(ep)), size / 4U, DISABLE, DmaIrqMask);
		_dma_tx_ep = ep;
		_tx_ack = false;
	}
	SET_BIT(in.DIEPCTL, USB_OTG_DIEPCTL_EPENA | USB_OTG_DIEPCTL_CNAK);
	if (dma) {
		_dma_tx.Stream_EN(ENABLE);
	} else {
		for (uint8_t pos = 0; pos < size;) {
			uint32_t word = 0;
			for (uint8_t byte = 0; byte < 4 && pos < size; ++byte)
				word |= uint32_t{data[pos++]} << (8U * byte);
			Fifo(ep) = word;
		}
	}
	return true;
}

void USB_Device::ReceiveFifo()
{
	const uint32_t status = block->GRXSTSP;
	const uint8_t ep = status & USB_OTG_GRXSTSP_EPNUM;
	const uint16_t size = (status & USB_OTG_GRXSTSP_BCNT) >> USB_OTG_GRXSTSP_BCNT_Pos;
	const uint8_t event = (status & USB_OTG_GRXSTSP_PKTSTS) >> USB_OTG_GRXSTSP_PKTSTS_Pos;
	switch (event) {
	case 6: // SETUP data
		ReadFifo(size == sizeof(_setup_packet) ? _setup_packet : nullptr, size);
		break;
	case 4: // SETUP transaction complete
		if (!ep) {
			_rx_length[0] = 0;
			CLEAR_BIT(In(0).DIEPCTL, USB_OTG_DIEPCTL_STALL);
			CLEAR_BIT(Out(0).DOEPCTL, USB_OTG_DOEPCTL_STALL);
			ArmOut(0);
			SetupPacket(_setup_packet);
		}
		break;
	case 2: { // OUT data
		if (!ep) {
			ReadFifo(ControlOutBuffer(size), size);
			_rx_length[0] = size <= 64 ? size : 255;
			break;
		}
		if (ep >= EndpointCount) {
			ReadFifo(nullptr, size);
			break;
		}
		auto* data = _endpoints[ep].rx;
		if (size > _endpoints[ep].rx_size) {
			ReadFifo(nullptr, size);
			_rx_length[ep] = 0xFF;
			break;
		}
		_rx_length[ep] = size;
		const auto destination = reinterpret_cast<uintptr_t>(data);
		if (data && _control != Control::StatusIn && _dma_rx.HasSelection()
		 && size && !((destination | size) & 3U)) {
			CLEAR_BIT(block->GINTMSK, USB_OTG_GINTMSK_RXFLVLM);
			if (_cache == System::CachePolicy::Cacheable)
				System::CacheCleanInvalidate(data, size);
			_dma_rx.PrepareTransfer(destination, size / 4U, ENABLE, DmaIrqMask);
			_dma_rx_ep = ep;
			_dma_rx.Stream_EN(ENABLE);
		} else {
			ReadFifo(data, size);
		}
		break;
	}
	case 3: // OUT transaction complete
		if (ep < EndpointCount && (ep || _control == Control::StatusOut || _control == Control::DataOut)) {
			const uint8_t length = _rx_length[ep];
			if (ep && length == 0xFF && _endpoints[ep].rx)
				TransferError(ep, false);
			else
				OutComplete(ep, length);
		}
		break;
	}
}

void USB_Device::HandleIRQ()
{
	const uint32_t status = block->GINTSTS & block->GINTMSK;
	if (status & USB_OTG_GINTSTS_USBRST) {
		block->GINTSTS = USB_OTG_GINTSTS_USBRST;
		_reset_pending = true;
		block->GINTMSK = 0;
		if (_dma_tx_ep) _dma_tx.RequestStop();
		if (_dma_rx_ep) _dma_rx.RequestStop();
		HandleBusReset();
		return;
	}
	if (status & USB_OTG_GINTSTS_ENUMDNE) {
		block->GINTSTS = USB_OTG_GINTSTS_ENUMDNE;
		SET_BIT(device->DCTL, USB_OTG_DCTL_CGINAK);
	}
	const uint32_t power = status & (USB_OTG_GINTSTS_USBSUSP | USB_OTG_GINTSTS_WKUINT);
	if (power) {
		block->GINTSTS = power;
		SetSuspended(power == USB_OTG_GINTSTS_USBSUSP);
	}
	if (status & USB_OTG_GINTSTS_IEPINT) {
		const uint32_t active = device->DAINT & device->DAINTMSK;
		for (uint8_t ep = 0; ep < EndpointCount; ++ep) {
			if (!(active & (1U << ep)))
				continue;
			auto& in = In(ep);
			const uint32_t flags = in.DIEPINT & device->DIEPMSK;
			in.DIEPINT = flags;
			if (flags & USB_OTG_DIEPINT_XFRC) {
				if (ep && ep == _dma_tx_ep)
					_tx_ack = true;
				else
					InComplete(ep);
			} else if (flags & USB_OTG_DIEPINT_TOC) {
				if (ep) {
					FailOtgTransfer(ep, true);
					return;
				} else {
					StallControl();
				}
			}
		}
	}
	if (status & USB_OTG_GINTSTS_RXFLVL)
		ReceiveFifo();
}

void USB_Device::HandleDmaIRQ(bool in)
{
	auto& dma = in ? _dma_tx : _dma_rx;
	const uint32_t flags = dma.GetIRQFlags();
	if (!(flags & (DMA_Sx::FLAG_TC | DMA_Sx::FLAG_ERRORS)))
		return;
	dma.ClearFlags();
	auto& active = in ? _dma_tx_ep : _dma_rx_ep;
	const uint8_t ep = active;
	active = 0;
	if (!ep)
		return;
	if (_reset_pending) {
		HandleBusReset();
		return;
	}
	if ((flags & DMA_Sx::FLAG_ERRORS) || dma.GetCount()) {
		FailOtgTransfer(ep, in);
		return;
	}
	if (in) {
		if (_tx_ack) InComplete(ep);
	} else {
		if (_cache == System::CachePolicy::Cacheable && _endpoints[ep].rx)
			System::CacheInvalidate(_endpoints[ep].rx, _rx_length[ep]);
		SET_BIT(block->GINTMSK, USB_OTG_GINTMSK_RXFLVLM);
	}
	if (_status_deferred && !_dma_tx_ep && !_dma_rx_ep) {
		_status_deferred = false;
		ControlStatus(_action, _action_arg);
	}
}

void USB_Device::FailOtgTransfer(uint8_t ep, bool in)
{
	// After a partial FIFO copy the application can safely restart by
	// calling DeInit and SetUp after all in-flight DMA accesses finish.
	_fault = _reset_pending = true;
	HardwareConnect(false);
	block->GINTMSK = 0;
	if (_dma_tx_ep) _dma_tx.RequestStop();
	if (_dma_rx_ep) _dma_rx.RequestStop();
	if (ep != (in ? _dma_tx_ep : _dma_rx_ep))
		TransferError(ep, in);
	HandleBusReset();
}

void USB_Device::HandleBusReset()
{
	if (_dma_tx_ep || _dma_rx_ep)
		return;
	_reset_pending = false;
	_status_deferred = false;
	BusReset();
	if (!_fault)
		block->GINTMSK = IrqMask;
}
#endif
