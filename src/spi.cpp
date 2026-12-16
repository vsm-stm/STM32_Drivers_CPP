/**
 * @file spi.cpp
 * @brief Shared 8/16-bit SPI transfer engine and main-loop physical completion.
 *
 * SPI/DMA IRQ and the user's NSS EXTI must not preempt one another for one object.
 * No locks are introduced. DMA TC ends buffer feeding, never the wire transaction.
 * Process() owns final status/cache/CS handover. Slave packet boundaries come only
 * from the application's NssReleased() notification, not from BSY or DMA TC.
 */
#include "spi.hpp"

// Sink for the unused receive direction of a full-duplex DMA send.
static uint16_t spi_discard_word;

// DR requires halfword accesses for 16-bit frames. CMSIS declares DR as uint32_t;
// may_alias permits the required narrower MMIO access under GCC strict aliasing.
using SpiHalfwordRegister = uint16_t __attribute__((__may_alias__));

static bool WireIdle(uint32_t sr)
{
#if defined(SPI_CR1_DFF)
	return (sr & (SPI_SR_TXE | SPI_SR_BSY)) == SPI_SR_TXE;
#else
	return !(sr & (SPI_SR_FTLVL | SPI_SR_BSY));
#endif
}

uint16_t SPI::ReadFrame() const
{
	if (!_half_word) return *reinterpret_cast<volatile uint8_t*>(&SPIx->DR);
	return *reinterpret_cast<volatile SpiHalfwordRegister*>(&SPIx->DR);
}

SysInitStatus SPI::ApplySettings(uint32_t cr1, uint32_t cr2, bool half_word)
{
	const bool software_nss = (cr1 & SPI_CR1_SSM) != 0;
	const bool has_ss = _ss.IsValid();
	if (SPIx || (!software_nss && !has_ss))
		return SysInitStatus::InitError;
	SPIx = reinterpret_cast<SPI_TypeDef*>(_instance.periph);

	SPI_SET_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.clk_reg), _instance.clk_bit);
	(void)*reinterpret_cast<volatile uint32_t*>(_instance.clk_reg);
	SPI_SET_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.rst_reg), _instance.rst_bit);
	SPI_CLEAR_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.rst_reg), _instance.rst_bit);

	// AF selects the peripheral's input/output direction. Open-drain is not a
	// bus-conflict protection mechanism for an SPI input; use push-pull AF.
	_clk.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::High);
	if (_mosi.IsValid()) _mosi.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::High);
	if (_miso.IsValid()) _miso.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::High);
	if (has_ss) {
		if (software_nss) _ss.SetUp(PIN::TYPE::OUTPUT_PushPull, PIN::OUTPUT_SPEED::Low, PIN::LVL::HIGH);
		else _ss.SetUp(PIN::TYPE::AF_PushPull);
	}

	SPIx->CR2 = cr2;
	SPIx->CR1 = cr1;

	const bool enabled = NVIC_GetEnableIRQ(_instance.irq) != 0;
	NVIC_DisableIRQ(_instance.irq);
	if (IRQ_Registry::Register(_instance.irq, this) != SysInitStatus::InitOK) {
		SPIx = nullptr;
		if (enabled) NVIC_EnableIRQ(_instance.irq);
		return SysInitStatus::InitError;
	}
	Master_slave = static_cast<Master_sel>(cr1 & SPI_CR1_MSTR);
	nss_ctrl = software_nss ? NSS_ctrl::Software : NSS_ctrl::Hard;
	_half_word = half_word;
	if (SetUpDMA() != SysInitStatus::InitOK) {
		IRQ_Registry::Unregister(_instance.irq, this);
		SPIx = nullptr;
		if (enabled) NVIC_EnableIRQ(_instance.irq);
		return SysInitStatus::InitError;
	}
	_active_ss = software_nss && has_ss ? &_ss : nullptr;
	_status = SysStatus::OK;
	NVIC_EnableIRQ(_instance.irq);
	return SysInitStatus::InitOK;
}

// Each public transfer family has its own start path. Buffer presence is checked
// by the public wrappers; fixed configuration and buffer layout are caller contracts.
SysStatus SPI::StartIRQ(const void* tx, void* rx, uint32_t len, PIN* ss)
{
	const SysStatus status = _status;
	if (status != SysStatus::OK) return status;
	PrepareTransfer(tx, rx, len, Mode::Irq, ss);
	// IRQ receive clocks in data by writing zero frames.
	uint32_t sources = SPI_CR2_ERRIE | SPI_CR2_TXEIE;
	if (_direction != Direction::TX) sources |= SPI_CR2_RXNEIE;
	SPI_SET_BIT(SPIx->CR2, sources);
	if (_active_ss) _active_ss->SetLevel(false);
	SPI_SET_BIT(SPIx->CR1, SPI_CR1_SPE);
	return SysStatus::OK;
}

SysStatus SPI::StartDMA(const void* tx, void* rx, uint32_t len, FunctionalState minc, PIN* ss)
{
	const SysStatus status = _status;
	if (status != SysStatus::OK) return status;
	const bool rx_dma = _dma_rx.HasSelection();
	if ((tx && !_dma_tx.HasSelection()) || (rx && !rx_dma)) return SysStatus::Error;

	PrepareTransfer(tx, rx, len, Mode::Dma, ss);
	if (!tx) SPI_SET_BIT(SPIx->CR1, SPI_CR1_RXONLY);

#if defined(STM32F7)
	if (_cache_policy == System::CachePolicy::Cacheable) {
		const uint32_t frame_bytes = _half_word ? 2U : 1U;
		if (tx) System::CacheClean(tx, minc == ENABLE ? len * frame_bytes : frame_bytes);
		if (rx) System::CacheCleanInvalidate(rx, len * frame_bytes);
	}
	// CPU-unread discard storage needs no cache handover.
#endif
	// Publish both directions before arming RX, then TX.
	uint32_t sources = (rx_dma ? SPI_CR2_RXDMAEN : 0U) | (tx ? SPI_CR2_TXDMAEN : 0U);
	_dma_pending = static_cast<uint8_t>(sources);
	if (rx_dma) {
		_dma_rx.PrepareTransfer(reinterpret_cast<uint32_t>(rx ? rx : &spi_discard_word),
			len, rx ? ENABLE : DISABLE, DMA_TRANSFER_IRQ_MASK);
		_dma_rx.Stream_EN(ENABLE);
	} else if (_direction == Direction::TXRX) {
		sources |= SPI_CR2_RXNEIE; // Send_DMA without RX DMA still drains DR.
	}
	if (tx) {
		_dma_tx.PrepareTransfer(reinterpret_cast<uint32_t>(tx), len, minc, DMA_TRANSFER_IRQ_MASK);
		_dma_tx.Stream_EN(ENABLE);
	}
	SPI_SET_BIT(SPIx->CR2, sources | SPI_CR2_ERRIE);
	if (_active_ss) _active_ss->SetLevel(false);
	SPI_SET_BIT(SPIx->CR1, SPI_CR1_SPE);
	return SysStatus::OK;
}

SysStatus SPI::StartPolling(const void* out, void* in, uint32_t len, uint32_t timeout, PIN* ss)
{
	SysStatus result = _status;
	if (result != SysStatus::OK) return result;
	if (!ss) ss = &_ss;
	if (nss_ctrl != NSS_ctrl::Software || !ss->IsValid()) ss = nullptr;

	// A missing buffer stays on its single local frame.
	const uint16_t zero = 0;
	uint16_t discard;
	const unsigned tx_step = out != nullptr;
	const unsigned rx_step = in != nullptr;
	if (!out) out = &zero;
	if (!in) in = &discard;

	_mode = Mode::Polling;
	_nss_ended = false;
	_truncated = false;
	_status = SysStatus::Busy;
	const uint32_t start = System::GetTick();
	if (ss) ss->SetLevel(false);
	SPI_SET_BIT(SPIx->CR1, SPI_CR1_SPE);

	const bool master = Master_slave == Master_sel::Master;
	uint32_t sr = 0;
	const auto transfer = [&]<typename T>(volatile T* dr) -> SysStatus {
		auto* tx = static_cast<const T*>(out);
		auto* rx = static_cast<T*>(in);

		if (master) {
			uint32_t left = len;
			if (_direction == Direction::TX) {
				// BIDIMODE has no receiver.
				while (left) {
					sr = SPIx->SR;
					if (System::GetTick() - start >= timeout) return SysStatus::Timeout;
					if (!(sr & SPI_SR_TXE)) continue;
					*dr = *tx++;
					--left;
				}
				return SysStatus::OK;
			}

			while (left) {
				sr = SPIx->SR;
				if (System::GetTick() - start >= timeout) return SysStatus::Timeout;
				if (!(sr & SPI_SR_TXE)) continue;
				*dr = *tx;
				tx += tx_step;

				while (!((sr = SPIx->SR) & SPI_SR_RXNE))
					if (System::GetTick() - start >= timeout) return SysStatus::Timeout;
				*rx = *dr;
				rx += rx_step;
				--left;
			}
			return SysStatus::OK;
		}

		// Slave packets end on NSS. Keep the first len frames and drain the rest.
		uint32_t sent = 0, received = 0;
		for (;;) {
			const bool ended = _nss_ended;
			sr = SPIx->SR;
			if ((sr & SPI_SR_MODF) || ((sr & SPI_SR_OVR) && received < len)) {
				_errors = sr & SPI_ERRORS;
				return SysStatus::Error;
			}
			if (sr & (SPI_SR_RXNE | SPI_SR_OVR)) {
				const T data = *dr;
				if (received < len) {
					*rx = data;
					rx += rx_step;
					++received;
				} else _truncated = true;
			} else if (ended) break;
			if (ended) continue;
			if (sr & SPI_SR_TXE) {
				if (sent < len) {
					*dr = *tx;
					tx += tx_step;
					++sent;
				} else *dr = tx_step ? static_cast<T>(0xFFFFU) : 0;
			}
			if (System::GetTick() - start >= timeout && !_nss_ended) return SysStatus::Timeout;
		}
		len = received;
		return SysStatus::OK;
	};

	result = _half_word
		? transfer(reinterpret_cast<volatile SpiHalfwordRegister*>(&SPIx->DR))
		: transfer(reinterpret_cast<volatile uint8_t*>(&SPIx->DR));

	if (master) {
		if (result == SysStatus::OK) {
			while (!WireIdle(sr = SPIx->SR)) {
				if (System::GetTick() - start >= timeout) {
					result = SysStatus::Timeout;
					break;
				}
			}
		}
		if (sr & SPI_ERRORS) {
			_errors = sr & SPI_ERRORS;
			result = SysStatus::Error;
		}
	}

	SPI_CLEAR_BIT(SPIx->CR1, SPI_CR1_SPE);
	if (result != SysStatus::OK || !master) ResetPeripheral();
	if (ss) ss->SetLevel(true);
	_capacity = static_cast<uint16_t>(len);
	_rx_remaining = 0;
	_status = result;
	if (result == SysStatus::Error) OnError(_errors);
	return result;
}

template<typename Frame>
void SPI::StoreFrame(Frame frame)
{
	uint16_t remaining = _rx_remaining;
	if (remaining) {
		if (_rx_data) {
			*reinterpret_cast<Frame*>(_rx_data) = frame;
			_rx_data += sizeof(Frame);
		}
		_rx_remaining = --remaining;
		if (!remaining && Master_slave == Master_sel::Master)
			IRQ_en(IRQ::RXNE, DISABLE);
	} else if (Master_slave == Master_sel::Slave) {
		_truncated = true;
	}
}

void SPI::OnRxByte(uint8_t frame) { StoreFrame(frame); }
void SPI::OnRxWord(uint16_t frame) { StoreFrame(frame); }

void SPI::DrainRx(uint32_t& sr, uint32_t& remaining)
{
	const bool half_word = _half_word;
	for (; remaining && (sr & SPI_SR_RXNE);) {
		--remaining;
		if (half_word) OnRxWord(*reinterpret_cast<volatile SpiHalfwordRegister*>(&SPIx->DR));
		else OnRxByte(*reinterpret_cast<volatile uint8_t*>(&SPIx->DR));
#if defined(SPI_SR_FTLVL)
		if (remaining) sr = SPIx->SR; // Check the next FIFO frame, not the first again.
#endif
	}
}

void SPI::OnTxEmpty()
{
	uint16_t remaining = _tx_remaining;
	if (remaining || Master_slave == Master_sel::Slave) {
		const uint8_t* data = remaining ? _tx_data : nullptr;
		const uint16_t dummy = _tx_data ? 0xFFFFU : 0U;
		if (!_half_word) {
			*reinterpret_cast<volatile uint8_t*>(&SPIx->DR) = data ? *data : static_cast<uint8_t>(dummy);
			if (data) _tx_data = data + 1;
		} else {
			*reinterpret_cast<volatile SpiHalfwordRegister*>(&SPIx->DR) =
				data ? *reinterpret_cast<const uint16_t*>(data) : dummy;
			if (data) _tx_data = data + 2;
		}
		if (remaining) _tx_remaining = --remaining;
	}
	if (!remaining && Master_slave == Master_sel::Master)
		IRQ_en(IRQ::TXE, DISABLE);
}

uint32_t SPI::ReadErrors(uint32_t& sr, uint32_t& remaining)
{
	uint32_t errors = sr & SPI_ERRORS;
	if ((errors & SPI_SR_OVR)
		&& (!_rx_remaining || ((_dma_pending & SPI_CR2_RXDMAEN) && !_dma_rx.GetCount()))
		&& (Master_slave == Master_sel::Slave || (SPIx->CR1 & SPI_CR1_RXONLY))) {
		// Excess frames can arrive before NSS rises or before the RX DMA IRQ stops SCK.
		if (Master_slave == Master_sel::Slave) _truncated = true;
		else IRQ_en(IRQ::ERR, DISABLE);
		while (remaining) {
			--remaining;
			(void)ReadFrame();
			sr = SPIx->SR;
			if (!(sr & SPI_SR_RXNE)) break;
		}
		errors &= ~SPI_SR_OVR;
	}
	return errors;
}

// No waits: F4/F7 stop completion is collected by the separate DMA IRQs.
// Channel DMA has no stop TC. NSS requires the last request already serviced.
void SPI::StopTransfer()
{
	SPI_CLEAR_BIT(SPIx->CR2, (IRQ_MASK | DMA_MASK));
	const uint8_t pending = _dma_pending;
	if (pending & SPI_CR2_TXDMAEN) _dma_tx.RequestStop();
	if (pending & SPI_CR2_RXDMAEN) _dma_rx.RequestStop();
	SPI_CLEAR_BIT(SPIx->CR1, SPI_CR1_SPE);
}

void SPI::NssReleased()
{
	if (_status != SysStatus::Busy || Master_slave != Master_sel::Slave || _nss_ended)
		return;
	_nss_ended = true;
	if (_mode == Mode::Polling) {
		SPI_CLEAR_BIT(SPIx->CR1, SPI_CR1_SPE);
		return;
	}
	uint32_t remaining = FifoFrames();
	uint32_t sr = SPIx->SR;
	_errors = _errors | ReadErrors(sr, remaining);
	StopTransfer();
	__DMB();
}

SysStatus SPI::Process()
{
	const SysStatus status = _status;
	if (status != SysStatus::Busy) return status;
	const uint8_t pending = _dma_pending;
	if (pending) {
#if defined(STM32F4) || defined(STM32F7)
		return SysStatus::Busy; // Stream IRQ also collects the stop TC.
#else
		// Channel DMA has no stop TC. NSS or an error already requested the stop.
		if (!_errors && !_nss_ended) return SysStatus::Busy;
		if ((pending & SPI_CR2_TXDMAEN) && _dma_tx.IsEnabled()) return SysStatus::Busy;
		if ((pending & SPI_CR2_RXDMAEN) && _dma_rx.IsEnabled()) return SysStatus::Busy;
		if (pending & SPI_CR2_TXDMAEN) {
			if (_dma_tx.GetErrorFlags()) _errors = _errors | static_cast<uint32_t>(Error::DmaTx);
			_dma_tx.ClearFlags();
		}
		if (pending & SPI_CR2_RXDMAEN) {
			if (_dma_rx.GetErrorFlags()) _errors = _errors | static_cast<uint32_t>(Error::DmaRx);
			if (!_errors) _rx_remaining = static_cast<uint16_t>(_dma_rx.GetCount());
			_dma_rx.ClearFlags();
		}
		_dma_pending = 0;
#endif
	}

	const bool slave = Master_slave == Master_sel::Slave;
	if (slave && !_nss_ended && !_errors) return SysStatus::Busy;
	uint32_t errors = _errors;
	bool rx_only = false;
	if (!slave && !errors) {
		if (_tx_remaining || _rx_remaining) return SysStatus::Busy;
		const uint32_t sr = SPIx->SR;
		if (!WireIdle(sr)) return SysStatus::Busy;
		SPI_CLEAR_BIT(SPIx->CR2, IRQ_MASK | DMA_MASK);
		// RXONLY was stopped by RX TC. Discard excess clocks by resetting SPI.
		rx_only = _mode == Mode::Dma && !_tx_data;
		if (!rx_only) SPI_CLEAR_BIT(SPIx->CR1, SPI_CR1_SPE);
		errors = _errors | (sr & (rx_only ? SPI_SR_MODF : SPI_ERRORS));
	}

	// Return DMA data to the CPU before storing any remaining slave FIFO frames.
	if (_mode == Mode::Dma && _rx_data) {
		const uint32_t bytes = (errors ? _capacity : _capacity - _rx_remaining) * (_half_word ? 2U : 1U);
#if defined(STM32F7)
		if (_cache_policy == System::CachePolicy::Cacheable) System::CacheInvalidate(_rx_data, bytes);
#endif
		if (slave && !errors) _rx_data += bytes;
	}
	if (slave && !errors) {
		uint32_t remaining = FifoFrames();
		uint32_t sr = SPIx->SR;
		if (_direction != Direction::TX) DrainRx(sr, remaining);
		errors = ReadErrors(sr, remaining);
	}
	if (slave || rx_only || errors) ResetPeripheral();
	SlaveSelect(DISABLE);
	_active_ss = nss_ctrl == NSS_ctrl::Software && _ss.IsValid() ? &_ss : nullptr;
	__DMB();
	_status = errors ? SysStatus::Error : SysStatus::OK;
	if (errors) OnError(errors);
	else OnComplete();
	return _status;
}

void SPI::ResetPeripheral()
{
	uint32_t cr1 = SPIx->CR1 & ~(SPI_CR1_SPE | SPI_CR1_RXONLY);
	if (Master_slave == Master_sel::Master) cr1 |= SPI_CR1_MSTR;
	const uint32_t cr2 = SPIx->CR2 & ~(IRQ_MASK | DMA_MASK);
	SPI_SET_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.rst_reg), _instance.rst_bit);
	SPI_CLEAR_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.rst_reg), _instance.rst_bit);
	SPIx->CR1 = cr1;
	SPIx->CR2 = cr2;
}

void SPI::OnDmaTxComplete()
{
	if (Master_slave == Master_sel::Slave) IRQ_en(IRQ::TXE, ENABLE);
}

void SPI::OnDmaRxComplete()
{
	// Slave keeps counting/discarding extra frames until NSS, without DMA writes
	// beyond the user allocation. Master has no more planned receive frames.
	if (Master_slave == Master_sel::Slave) IRQ_en(IRQ::RXNE, ENABLE);
}

void SPI::HandleIRQ()
{
	if (_status != SysStatus::Busy || _nss_ended) return;
	const uint32_t cr2 = SPIx->CR2;
	uint32_t sr = SPIx->SR;
	uint32_t remaining = FifoFrames();
	uint32_t errors = 0;
	if ((sr & SPI_ERRORS) && (cr2 & SPI_CR2_ERRIE)) errors = ReadErrors(sr, remaining);
	if (errors) {
		_errors = _errors | errors;
		StopTransfer();
		return;
	}
	if ((sr & SPI_SR_RXNE) && (cr2 & (SPI_CR2_RXNEIE | SPI_CR2_RXDMAEN)) == SPI_CR2_RXNEIE)
		DrainRx(sr, remaining);
	if ((cr2 & SPI_CR2_TXEIE) && (sr & SPI_SR_TXE)) OnTxEmpty();
}

void SPI::HandleDmaTxIRQ()
{
	if (!(_dma_pending & SPI_CR2_TXDMAEN)) return;
	const uint32_t flags = _dma_tx.GetIRQFlags();
	const uint32_t errors = flags & DMA_Sx::FLAG_ERRORS;
	if (errors) {
		_errors = _errors | static_cast<uint32_t>(Error::DmaTx);
		_dma_tx.Disable_IRQ(static_cast<DMA_Sx::IRQ>(DMA_ERROR_IRQ_MASK));
		StopTransfer();
	}
#if defined(STM32F4) || defined(STM32F7)
	if (!(flags & DMA_Sx::FLAG_TC)
		&& !((errors & DMA_LISR_TEIF0) && !_dma_tx.IsEnabled())) return;
#else
	if (!(flags & DMA_Sx::FLAG_TC) && !errors) return;
#endif
	const bool complete = !_errors && !_nss_ended;
	if (complete) {
		DMA_TX(DISABLE);
#if !defined(STM32F4) && !defined(STM32F7)
		_dma_tx.RequestStop();
#endif
		_tx_remaining = 0; // Normal TC: all requested frames were transferred.
	}
	_dma_tx.ClearFlags();
	__DMB();
	_dma_pending = _dma_pending & ~SPI_CR2_TXDMAEN;
	if (complete) OnDmaTxComplete();
}

void SPI::HandleDmaRxIRQ()
{
	if (!(_dma_pending & SPI_CR2_RXDMAEN)) return;
	const uint32_t flags = _dma_rx.GetIRQFlags();
	const uint32_t errors = flags & DMA_Sx::FLAG_ERRORS;
	if (errors) {
		_errors = _errors | static_cast<uint32_t>(Error::DmaRx);
		_dma_rx.Disable_IRQ(static_cast<DMA_Sx::IRQ>(DMA_ERROR_IRQ_MASK));
		StopTransfer();
	}
#if defined(STM32F4) || defined(STM32F7)
	if (!(flags & DMA_Sx::FLAG_TC)
		&& !((errors & DMA_LISR_TEIF0) && !_dma_rx.IsEnabled())) return;
#else
	if (!(flags & DMA_Sx::FLAG_TC) && !errors) return;
#endif
	const bool complete = !_errors && !_nss_ended;
	if (complete) {
		if (Master_slave == Master_sel::Master && (SPIx->CR1 & SPI_CR1_RXONLY))
			SPI_CLEAR_BIT(SPIx->CR1, SPI_CR1_SPE);
		DMA_RX(DISABLE);
#if !defined(STM32F4) && !defined(STM32F7)
		_dma_rx.RequestStop();
#endif
		_rx_remaining = 0; // Normal TC: all requested frames were transferred.
	} else if (!_errors) {
		_rx_remaining = static_cast<uint16_t>(_dma_rx.GetCount()); // Early NSS stop.
	}
	_dma_rx.ClearFlags();
	__DMB();
	_dma_pending = _dma_pending & ~SPI_CR2_RXDMAEN;
	if (complete) OnDmaRxComplete();
}

// Acquire and register one direction without changing a shared vector's state.
static bool AcquireSpiDma(DMA_Sx& dma, IIRQHandler& handler, const DMA_Sx::StreamSettings& settings)
{
	if (!dma.HasSelection()) return true;
	if (dma.SetUp(settings) != SysInitStatus::InitOK) return false;
	const IRQn_Type irq = dma.GetIRQn();
	const bool enabled = NVIC_GetEnableIRQ(irq) != 0;
	NVIC_DisableIRQ(irq);
	const bool ok = IRQ_Registry::Register(irq, &handler) == SysInitStatus::InitOK;
	if (enabled) NVIC_EnableIRQ(irq);
	if (!ok) dma.Release();
	return ok;
}

SysInitStatus SPI::SetUpDMA()
{
	DMA_Sx::StreamSettings cfg;
	cfg.data_size = _half_word ? DMA_Sx::SIZE::Half_Word : DMA_Sx::SIZE::Byte;
	cfg.minc = true;
	cfg.per_address = reinterpret_cast<uint32_t>(&SPIx->DR);
	cfg.direction = DMA_Sx::DIR::To_Per;
	if (!AcquireSpiDma(_dma_tx, _dma_tx_irq, cfg)) return SysInitStatus::InitError;
	cfg.direction = DMA_Sx::DIR::From_Per;
	if (!AcquireSpiDma(_dma_rx, _dma_rx_irq, cfg)) {
		if (_dma_tx.HasSelection()) {
			const IRQn_Type irq = _dma_tx.GetIRQn();
			const bool enabled = NVIC_GetEnableIRQ(irq) != 0;
			NVIC_DisableIRQ(irq);
			IRQ_Registry::Unregister(irq, &_dma_tx_irq);
			if (enabled) NVIC_EnableIRQ(irq);
			_dma_tx.Release();
		}
		return SysInitStatus::InitError;
	}
	if (_dma_tx.HasSelection()) NVIC_EnableIRQ(_dma_tx.GetIRQn());
	if (_dma_rx.HasSelection()) NVIC_EnableIRQ(_dma_rx.GetIRQn());
	return SysInitStatus::InitOK;
}

void SPI::DeInit()
{
	if (!SPIx) return;
	if (_status == SysStatus::Busy) {
		_nss_ended = true; // A late DMA completion must not re-enable SPI sources.
		StopTransfer();
		// DeInit is main-only: Release/Stream_EN may wait here, never in IRQ/Process.
		if (_dma_pending & SPI_CR2_TXDMAEN) _dma_tx.Stream_EN(DISABLE);
		if (_dma_pending & SPI_CR2_RXDMAEN) _dma_rx.Stream_EN(DISABLE);
#if defined(STM32F4) || defined(STM32F7)
		// EN=0 alone does not confirm a FIFO flush. An IRQ may already have
		// collected TC (pending bit cleared); TE ends the stream on hardware error.
		while ((_dma_pending & SPI_CR2_TXDMAEN)
			&& !(_dma_tx.GetIRQFlags() & (DMA_Sx::FLAG_TC | DMA_LISR_TEIF0))) {}
		while ((_dma_pending & SPI_CR2_RXDMAEN)
			&& !(_dma_rx.GetIRQFlags() & (DMA_Sx::FLAG_TC | DMA_LISR_TEIF0))) {}
#endif
#if defined(STM32F7)
		if (_cache_policy == System::CachePolicy::Cacheable
			&& _mode == Mode::Dma && _dma_rx.HasSelection() && _rx_data)
			System::CacheInvalidate(_rx_data, _capacity
				* (_half_word ? 2U : 1U));
#endif
	} else {
		SPI_CLEAR_BIT(SPIx->CR2, IRQ_MASK | DMA_MASK);
		SPI_CLEAR_BIT(SPIx->CR1, SPI_CR1_SPE);
	}
	SlaveSelect(DISABLE);
	_active_ss = nullptr;
	const IRQn_Type no_irq = static_cast<IRQn_Type>(-1);
	const IRQn_Type irqs[3] = {_instance.irq, _dma_tx.HasSelection() ? _dma_tx.GetIRQn() : no_irq,
							_dma_rx.HasSelection() ? _dma_rx.GetIRQn() : no_irq};
	IIRQHandler* const handlers[3] = {this, &_dma_tx_irq, &_dma_rx_irq};
	for (unsigned i = 0; i < 3; ++i) {
		if (irqs[i] == no_irq) continue;
		const bool enabled = NVIC_GetEnableIRQ(irqs[i]) != 0;
		NVIC_DisableIRQ(irqs[i]);
		IRQ_Registry::Unregister(irqs[i], handlers[i]);
		if (IRQ_Registry::HasHandlers(irqs[i])) {
			if (enabled) NVIC_EnableIRQ(irqs[i]);
		} else NVIC_ClearPendingIRQ(irqs[i]);
	}
	if (_dma_tx.HasSelection()) _dma_tx.Release();
	if (_dma_rx.HasSelection()) _dma_rx.Release();
	_dma_pending = 0;
	SPI_SET_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.rst_reg), _instance.rst_bit);
	SPI_CLEAR_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.rst_reg), _instance.rst_bit);
	SPIx = nullptr;
	// Keep the public receive count zero after another SetUp, before any start.
	_capacity = 0;
	_rx_remaining = 0;
	// Buffer pointers, TX count and NSS state are overwritten by PrepareTransfer.
	_errors = 0;
	_truncated = false;
	_status = SysStatus::NotInit;
}
