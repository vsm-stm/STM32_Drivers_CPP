#include "adc.hpp"
#include "hardware/adc/registers.hpp"

#if defined(ADC_ISR_ADRDY)
// With a 1 ms tick, two ticks allow roughly 1..2 ms despite the starting phase.
static constexpr uint32_t ADC_TIMEOUT_MS = 2u;

bool ADC_N::Enable()
{
	if (ADCx->CR & ADC_CR_ADEN) return true;
	ADCx->ISR = ADC_ISR_ADRDY;
	const uint32_t start = System::GetTick();
	// ADEN can be ignored just after calibration; retry until ADRDY or timeout.
	while (!(ADCx->ISR & ADC_ISR_ADRDY)) {
		if (!(ADCx->CR & ADC_CR_ADEN)) ADC_MODIFY_REG(ADCx->CR, adc_hw::CR_COMMANDS, ADC_CR_ADEN);
		if (System::GetTick() - start >= ADC_TIMEOUT_MS) return false;
	}
	return true;
}

bool ADC_N::Disable()
{
	adc_hw::RequestStop(ADCx);
	if (!System::WaitBits(ADCx->CR, ADC_CR_ADSTART | ADC_CR_ADSTP, 0u, ADC_TIMEOUT_MS))
		return false;
	const uint32_t cr = ADCx->CR;
	if ((cr & ADC_CR_ADEN) && !(cr & ADC_CR_ADDIS))
		ADC_MODIFY_REG(ADCx->CR, adc_hw::CR_COMMANDS, ADC_CR_ADDIS);
	return System::WaitBits(ADCx->CR, ADC_CR_ADEN | ADC_CR_ADDIS, 0u, ADC_TIMEOUT_MS);
}

#else
static constexpr uint32_t RUN_FIELDS = ADC_CR2_EXTEN | ADC_CR2_EXTSEL
	| ADC_CR2_DMA | ADC_CR2_DDS | ADC_CR2_CONT;
#endif

#if defined(STM32G0)
static constexpr uint32_t CHSELR_EMPTY = 0xFFFFFFFFu;
static constexpr uint32_t SMPSEL_ALL = 0x7FFFFu << ADC_SMPR_SMPSEL0_Pos;

bool ADC_N::WriteChselr(uint32_t chsel)
{
	ADCx->ISR = ADC_ISR_CCRDY;
	ADCx->CHSELR = chsel;
	if (!System::WaitBits(ADCx->ISR, ADC_ISR_CCRDY, ADC_ISR_CCRDY, ADC_TIMEOUT_MS))
		return false;
	ADCx->ISR = ADC_ISR_CCRDY;
	return true;
}

bool ADC_N::WriteCfgr1(uint32_t clear, uint32_t set)
{
	if (!Disable()) return false;
	ADC_MODIFY_REG(ADCx->CFGR1, clear, set);
	return Enable();
}

bool ADC_N::SetSeqMode(bool seq)
{
	uint32_t chsel = CHSELR_EMPTY;
	if (!seq) {
		const uint32_t old = ADCx->CHSELR;
		chsel = 0;
		for (uint8_t i = 0; i < _ch_count; ++i)
			chsel |= 1u << ((old >> (i * 4u)) & 0xFu);
	}
	if (!WriteCfgr1(ADC_CFGR1_CHSELRMOD, seq ? ADC_CFGR1_CHSELRMOD : 0u))
		return false;
	_seq_mode = seq;
	return WriteChselr(chsel);
}
#endif

#if defined(STM32G4)
static uint8_t adc12_owners = 0;
#if defined(ADC345_COMMON_BASE)
static uint8_t adc345_owners = 0;
#endif

static uint8_t& GroupOwners(uintptr_t common)
{
#if defined(ADC345_COMMON_BASE)
	if (common == ADC345_COMMON_BASE) return adc345_owners;
#else
	(void)common;
#endif
	return adc12_owners;
}

static void ResetGroup(uint32_t mask)
{
	static_assert(RCC_AHB2ENR_ADC12EN == RCC_AHB2RSTR_ADC12RST);
#if defined(ADC345_COMMON_BASE)
	static_assert(RCC_AHB2ENR_ADC345EN == RCC_AHB2RSTR_ADC345RST);
#endif
	ADC_SET_BIT(RCC->AHB2RSTR, mask);
	ADC_CLEAR_BIT(RCC->AHB2RSTR, mask);
}
#endif

static void ClearRunFlags(ADC_TypeDef* adc)
{
#if defined(ADC_ISR_ADRDY)
	adc->ISR = ADC_ISR_EOC | ADC_ISR_EOS | ADC_ISR_OVR;
#else
	adc->SR = ~(ADC_SR_EOC | ADC_SR_OVR); // rc_w0: preserve unrelated flags.
#endif
}

// Setup is performed once; IRQ registration is published only after hardware setup.
#if defined(STM32L0)
SysInitStatus ADC_N::SetUp(SMPL sampling)
#elif defined(STM32G4)
SysInitStatus ADC_N::SetUp()
#else
SysInitStatus ADC_N::SetUp(SMPL smp1, SMPL smp2)
#endif
{
	if (ADCx) return SysInitStatus::InitError;
#if defined(STM32G4)
	uint8_t& owners = GroupOwners(_instance.common);
	if (owners & _instance.owner_bit) return SysInitStatus::InitError;
#elif !defined(STM32L0)
	if (_timer && !_timer->GetPeriod())
		return SysInitStatus::InitError;
#endif
	ADCx = reinterpret_cast<ADC_TypeDef*>(_instance.periph);
	ADC_SET_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.clk_reg), _instance.clk_bit);
	(void)*reinterpret_cast<volatile uint32_t*>(_instance.clk_reg);

#if defined(STM32G4)
	if (!owners) {
		ResetGroup(_instance.clk_bit);
		auto* common = reinterpret_cast<ADC_Common_TypeDef*>(_instance.common);
		common->CCR = ADC_CCR_CKMODE; // HCLK / 4, independent ADCs.
	}
	owners |= _instance.owner_bit;
#else
	if (ADCx == ADC1) ADC_CLEAR_BIT(ADC->CCR, (EN_VREFINT | EN_TEMP | EN_VBAT));
#endif
	bool ready = true;
#if defined(ADC_ISR_ADRDY)
	ADCx->IER = 0;
	ready = System::WaitBits(ADCx->CR, ADC_CR_ADCAL, 0u, ADC_TIMEOUT_MS) && Disable();
	if (ready) {
#if defined(STM32G4)
		ADCx->CFGR = 0;
		ADCx->CFGR2 = 0;
		ADC_CLEAR_BIT(ADCx->CR, ADC_CR_DEEPPWD | ADC_CR_ADCALDIF);
#else
		ADCx->CFGR1 = 0;
#if defined(STM32G0)
		ADCx->CFGR2 = ADC_CFGR2_CKMODE_0; // Synchronous PCLK/2.
#else
		ADCx->CFGR2 = ADC_CFGR2_CKMODE_1; // Synchronous PCLK2/4.
#endif
#endif
		ADC_MODIFY_REG(ADCx->CR, adc_hw::CR_COMMANDS, ADC_CR_ADVREGEN);
		System::Delay_ms(1);             // Regulator startup.
		ADC_MODIFY_REG(ADCx->CR, adc_hw::CR_COMMANDS, ADC_CR_ADCAL);
		ready = System::WaitBits(ADCx->CR, ADC_CR_ADCAL, 0u, ADC_TIMEOUT_MS);
	}
	if (ready) {
#if defined(STM32G0)
		ADCx->SMPR = (static_cast<uint32_t>(smp1) << ADC_SMPR_SMP1_Pos)
			| (static_cast<uint32_t>(smp2) << ADC_SMPR_SMP2_Pos);
#elif defined(STM32L0)
		ADCx->SMPR = static_cast<uint32_t>(sampling);
		ADCx->CHSELR = 0;
#else
		ADCx->SMPR1 = 0;
		ADCx->SMPR2 = 0;
		ADCx->SQR1 = 0;
		ADCx->SQR2 = 0;
		ADCx->SQR3 = 0;
		ADCx->SQR4 = 0;
		ADCx->DIFSEL = 0;
#endif
		adc_hw::ConfigureRun(ADCx, _dma.HasSelection(), IsRepeating(),
			_conversion == Conversion::Continuous, _trigger != Trigger::None, static_cast<uint8_t>(_trigger));
		ready = Enable();
#if defined(STM32G0)
		_seq_mode = true;
		_ascending = true;
		_last_ch = 0;
		ready = ready && WriteChselr(CHSELR_EMPTY);
		_sequence_valid = ready;
#endif
	}
#else
	(void)smp1;
	(void)smp2;
	ADCx->CR2 = 0;
	ADCx->CR1 = 0;
	// ADCPRE is shared by the ADCs even when conversion is independent.
	if ((ADC->CCR & ADC_CCR_ADCPRE) != ADC_CCR_ADCPRE_0)
		ADC_MODIFY_REG(ADC->CCR, ADC_CCR_ADCPRE, ADC_CCR_ADCPRE_0);
	ADCx->SMPR1 = 0;
	ADCx->SMPR2 = 0;
	ADCx->SQR1 = 0;
	ADCx->SQR2 = 0;
	ADCx->SQR3 = 0;
	ADCx->CR2 = ADC_CR2_ADON;
	System::Delay_ms(1);                 // ADC stabilization.
	_last_data = 0;
#endif
	ClearRunFlags(ADCx);
	if (!ready) {
		ReleaseHardware();
		return SysInitStatus::InitError;
	}

	const bool enabled = NVIC_GetEnableIRQ(_instance.irqn) != 0;
	NVIC_DisableIRQ(_instance.irqn);
	if (IRQ_Registry::Register(_instance.irqn, this) != SysInitStatus::InitOK) {
		ReleaseHardware();
		if (enabled) NVIC_EnableIRQ(_instance.irqn);
		return SysInitStatus::InitError;
	}
	_ch_count = 0;
	_status = SysStatus::OK;
	if (_dma.HasSelection() && SetUpDMA() != SysInitStatus::InitOK) {
		DeInit();
		if (enabled) NVIC_EnableIRQ(_instance.irqn);
		return SysInitStatus::InitError;
	}
	NVIC_EnableIRQ(_instance.irqn);
	return SysInitStatus::InitOK;
}

#if defined(STM32L0)
SysStatus ADC_N::AddRank(uint8_t ch)
{
	const uint32_t selected = ADCx->CHSELR;
	const uint32_t bit = 1u << ch;
	if (selected & bit) return SysStatus::Error;
	ADCx->CHSELR = selected | bit;
	++_ch_count;
	return SysStatus::OK;
}
#else
bool ADC_N::InSequence(uint8_t ch) const
{
#if defined(STM32G0)
	const uint32_t chsel = ADCx->CHSELR;
	if (!_seq_mode) return (chsel >> ch) & 1u;
	for (uint8_t i = 0; i < _ch_count; ++i)
		if (((chsel >> (i * 4u)) & 0xFu) == ch) return true;
#elif defined(STM32G4)
	for (uint8_t i = 0; i < _ch_count; ++i) {
		uint32_t shift;
		const uint32_t sqr = adc_hw::RankRegister(ADCx, i, shift);
		if (((sqr >> shift) & 0x1Fu) == ch) return true;
	}
#else
	for (uint8_t i = 0; i < _ch_count; ++i) {
		const uint32_t sqr = i < 6 ? ADCx->SQR3 : i < 12 ? ADCx->SQR2 : ADCx->SQR1;
		if (((sqr >> ((i % 6u) * 5u)) & 0x1Fu) == ch) return true;
	}
#endif
	return false;
}

// This helper only appends a hardware rank and its per-channel sampling field.
SysStatus ADC_N::AddRank(uint8_t ch, CH_SMPL smpl)
{
#if defined(STM32G0)
	if (!_sequence_valid) return SysStatus::Timeout;
#endif
	const bool present = InSequence(ch);
#if defined(STM32G0)
	const uint32_t sel_bit = 1u << (ADC_SMPR_SMPSEL0_Pos + ch);
	const bool sel2 = smpl == CH_SMPL::SMP2;
	if (present && (((ADCx->SMPR & sel_bit) != 0u) != sel2)) return SysStatus::Error;
	const bool ascending = !_ch_count || ch > _last_ch;
	if (!_seq_mode || ch > 14 || _ch_count >= 8) {
		if (!_ascending || !ascending) return SysStatus::Error;
		if ((_seq_mode && !SetSeqMode(false)) || !WriteChselr(ADCx->CHSELR | (1u << ch))) {
			_sequence_valid = false;
			_status = SysStatus::Timeout;
			return SysStatus::Timeout;
		}
	} else {
		const uint32_t shift = _ch_count * 4u;
		if (!WriteChselr((ADCx->CHSELR & ~(0xFu << shift)) | (static_cast<uint32_t>(ch) << shift))) {
			_sequence_valid = false;
			_status = SysStatus::Timeout;
			return SysStatus::Timeout;
		}
	}
	if (sel2) ADC_SET_BIT(ADCx->SMPR, sel_bit);
	else ADC_CLEAR_BIT(ADCx->SMPR, sel_bit);
	_ascending = _ascending && ascending;
	_last_ch = ch;
#else
	if (_ch_count >= 16) return SysStatus::Error;
	const uint32_t v = static_cast<uint32_t>(smpl);
#if defined(STM32G4)
	volatile uint32_t& smpr = ch < 10 ? ADCx->SMPR1 : ADCx->SMPR2;
#else
	volatile uint32_t& smpr = ch < 10 ? ADCx->SMPR2 : ADCx->SMPR1;
#endif
	const uint32_t shift = (ch < 10 ? ch : ch - 10u) * 3u;
	if (present && ((smpr >> shift) & 7u) != v) return SysStatus::Error;
	ADC_MODIFY_REG(smpr, 7u << shift, v << shift);
	const uint8_t n = _ch_count;
#if defined(STM32G4)
	uint32_t rank_shift;
	volatile uint32_t& sqr = adc_hw::RankRegister(ADCx, n, rank_shift);
#else
	volatile uint32_t& sqr = n < 6 ? ADCx->SQR3 : n < 12 ? ADCx->SQR2 : ADCx->SQR1;
	const uint32_t rank_shift = (n % 6u) * 5u;
#endif
	ADC_MODIFY_REG(sqr, 0x1Fu << rank_shift, static_cast<uint32_t>(ch) << rank_shift);
	ADC_MODIFY_REG(ADCx->SQR1, ADC_SQR1_L, static_cast<uint32_t>(n) << ADC_SQR1_L_Pos);
#if !defined(STM32G4)
	if (n) ADC_SET_BIT(ADCx->CR1, ADC_CR1_SCAN);
#endif
#endif
	++_ch_count;
	return SysStatus::OK;
}
#endif

#if defined(STM32L0)
SysStatus ADC_N::AddChannel(ADC_PIN pin)
#else
SysStatus ADC_N::AddChannel(ADC_PIN pin, CH_SMPL smpl)
#endif
{
	if (!ADCx) return SysStatus::NotInit;
	if (IsBusy()) return SysStatus::Busy;
	if (!pin.IsValid() || pin.periph_base != reinterpret_cast<uint32_t>(ADCx))
		return SysStatus::Error;
#if defined(STM32L0)
	const SysStatus result = AddRank(pin.channel);
#else
	const SysStatus result = AddRank(pin.channel, smpl);
#endif
	if (result == SysStatus::OK) pin.SetUp(PIN::TYPE::ANALOG);
	return result;
}

#if defined(STM32L0)
SysStatus ADC_N::AddChannel(INTERNAL in)
#else
SysStatus ADC_N::AddChannel(INTERNAL in, CH_SMPL smpl)
#endif
{
	if (!ADCx) return SysStatus::NotInit;
	if (IsBusy()) return SysStatus::Busy;
#if defined(STM32G4)
	static constexpr uint32_t enable_bits[] = { ADC_CCR_VREFEN, ADC_CCR_VSENSESEL, ADC_CCR_VBATSEL };
	const uint8_t index = static_cast<uint8_t>(in);
	if (index >= sizeof(_instance.internal_channels)) return SysStatus::Error;
	const uint8_t ch = _instance.internal_channels[index];
	if (ch == 0xFFu) return SysStatus::Error;
	const uint32_t en = enable_bits[index];
	auto* common = reinterpret_cast<ADC_Common_TypeDef*>(_instance.common);
#else
	if (ADCx != ADC1) return SysStatus::Error;
	auto* common = ADC;
	uint8_t ch;
	uint32_t en;
	switch (in) {
		case INTERNAL::VREFINT: ch = CH_VREFINT; en = EN_VREFINT; break;
		case INTERNAL::TEMP: ch = CH_TEMP; en = EN_TEMP; break;
		case INTERNAL::VBAT: ch = CH_VBAT; en = EN_VBAT; break;
		default: return SysStatus::Error;
	}
#if defined(STM32L0)
	if (!en) return SysStatus::Error;
#else
	if constexpr (CH_TEMP == CH_VBAT) {
		const bool vbat = (common->CCR & EN_VBAT) != 0u;
		if ((in == INTERNAL::TEMP && vbat)
			|| (in == INTERNAL::VBAT && InSequence(CH_VBAT) && !vbat))
			return SysStatus::Error;
	}
#endif
#endif
#if defined(STM32L0)
	const SysStatus result = AddRank(ch);
#else
	const SysStatus result = AddRank(ch, smpl);
#endif
	if (result != SysStatus::OK) return result;
	if (!(common->CCR & en)) {
		ADC_SET_BIT(common->CCR, en);
		System::Delay_ms(1); // Source startup, not sampling time.
	}
	return SysStatus::OK;
}

SysStatus ADC_N::ClearChannels()
{
	if (!ADCx) return SysStatus::NotInit;
	if (IsBusy()) return SysStatus::Busy;
#if defined(STM32G0)
	// Also re-establish the hardware mode after an earlier CHSELR timeout.
	if (!WriteCfgr1(ADC_CFGR1_CHSELRMOD, ADC_CFGR1_CHSELRMOD)
		|| !WriteChselr(CHSELR_EMPTY)) {
		_sequence_valid = false;
		_status = SysStatus::Timeout;
		return SysStatus::Timeout;
	}
	_seq_mode = true;
	_ascending = true;
	_sequence_valid = true;
	_last_ch = 0;
	ADC_CLEAR_BIT(ADCx->SMPR, SMPSEL_ALL);
#elif defined(STM32L0)
	ADCx->CHSELR = 0;
#else
	ADCx->SQR1 = 0;
	ADCx->SQR2 = 0;
	ADCx->SQR3 = 0;
#if defined(STM32G4)
	ADCx->SQR4 = 0;
#else
	ADC_CLEAR_BIT(ADCx->CR1, ADC_CR1_SCAN);
#endif
#endif
	_ch_count = 0;
#if !defined(STM32G4)
	if (ADCx == ADC1) ADC_CLEAR_BIT(ADC->CCR, (EN_VREFINT | EN_TEMP | EN_VBAT));
#endif
	ClearRunFlags(ADCx);
	_status = SysStatus::OK;
	return SysStatus::OK;
}

// Constructor-bound DMA is acquired once, with its own registry object.
SysInitStatus ADC_N::SetUpDMA()
{
	DMA_Sx::StreamSettings cfg;
	cfg.direction = DMA_Sx::DIR::From_Per;
	cfg.data_size = DMA_Sx::SIZE::Half_Word;
	cfg.minc = true;
	cfg.circ = IsRepeating();
	cfg.per_address = reinterpret_cast<uint32_t>(&ADCx->DR);
	if (_dma.SetUp(cfg) != SysInitStatus::InitOK) return SysInitStatus::InitError;

	const IRQn_Type irqn = _dma.GetIRQn();
	const bool enabled = NVIC_GetEnableIRQ(irqn) != 0;
	NVIC_DisableIRQ(irqn);
	if (IRQ_Registry::Register(irqn, &_dma_irq) != SysInitStatus::InitOK) {
		_dma.Release();
		if (enabled) NVIC_EnableIRQ(irqn);
		return SysInitStatus::InitError;
	}
	_dma_tc_irq = true;
	NVIC_EnableIRQ(irqn);
	return SysInitStatus::InitOK;
}

SysStatus ADC_N::Start(uint16_t* buf, uint32_t len)
{
	if (!ADCx) return SysStatus::NotInit;
	if (IsBusy()) return SysStatus::Busy;
#if defined(STM32G0)
	if (!_sequence_valid) return SysStatus::Timeout;
#endif
#if defined(ADC_ISR_ADRDY)
	if (ADCx->CR & (ADC_CR_ADSTART | ADC_CR_ADSTP)) return SysStatus::Busy;
#endif
	if (!_ch_count) return SysStatus::Error;
	const bool has_dma = _dma.HasSelection();
	const bool repeating = IsRepeating();
	if (has_dma) {
		if (!buf || (reinterpret_cast<uintptr_t>(buf) & 1u) || !len
			|| len > 0xFFFFu || (repeating ? len % _ch_count != 0u : len != _ch_count)
			|| (_dma_ht_irq && (len & 1u)))
			return SysStatus::Error;
		if (_dma.IsEnabled()) return SysStatus::Busy;
	} else if (buf || len) return SysStatus::Error;
	_status = SysStatus::OK; // A previously polled single capture has already ended.
	ClearRunFlags(ADCx); // Clear an earlier EOC before enabling ADC DMA requests.
#if defined(STM32F4) || defined(STM32F7)
	uint32_t bits = has_dma ? ADC_CR2_DMA : 0u;
	if (has_dma && repeating) bits |= ADC_CR2_DDS;
	if (_conversion == Conversion::Continuous) bits |= ADC_CR2_CONT;
	if (_trigger != Trigger::None)
		bits |= static_cast<uint32_t>(_trigger) << ADC_CR2_EXTSEL_Pos;
	const bool enabled = (ADCx->CR2 & ADC_CR2_ADON) != 0u;
	ADC_MODIFY_REG(ADCx->CR2, RUN_FIELDS, bits | ADC_CR2_ADON);
	if (!enabled) System::Delay_ms(1);
#endif
	_errors = 0;
	if (has_dma) {
		uint32_t dma_irqs = static_cast<uint32_t>(DMA_Sx::IRQ::TE);
#if defined(STM32F4) || defined(STM32F7)
		dma_irqs |= static_cast<uint32_t>(DMA_Sx::IRQ::DME);
#endif
		if (_dma_tc_irq) dma_irqs |= static_cast<uint32_t>(DMA_Sx::IRQ::TC);
		if (_dma_ht_irq) dma_irqs |= static_cast<uint32_t>(DMA_Sx::IRQ::HTC);
		_dma.PrepareTransfer(reinterpret_cast<uint32_t>(buf), len, ENABLE, dma_irqs);
#if defined(STM32F7)
		if (_cache_policy == System::CachePolicy::Cacheable)
			System::CacheCleanInvalidate(buf, len * sizeof(uint16_t));
		_buf_bytes = len * sizeof(uint16_t);
#endif
		_buf = buf;
	}
	_status = SysStatus::Busy;
	if (has_dma) _dma.Stream_EN(ENABLE);
#if defined(ADC_ISR_ADRDY)
	ADC_MODIFY_REG(ADCx->CR, adc_hw::CR_COMMANDS, ADC_CR_ADSTART);
#else
	if (_trigger != Trigger::None) ADC_SET_BIT(ADCx->CR2, ADC_CR2_EXTEN_0);
	else ADC_SET_BIT(ADCx->CR2, ADC_CR2_SWSTART);
#endif
#if !defined(STM32L0) && !defined(STM32G4)
	if (_timer) _timer->Start(); // Timer last, after ADC is armed.
#endif
	return SysStatus::OK;
}

bool ADC_N::IsBusy() const
{
	if (!ADCx || _status != SysStatus::Busy) return false;
	if (_dma.HasSelection() || IsRepeating()) return true;
#if defined(ADC_ISR_ADRDY)
	return (ADCx->CR & ADC_CR_ADSTART) != 0u;
#else
	return !(ADCx->SR & ADC_SR_EOC);
#endif
}

SysStatus ADC_N::GetStatus() const
{
	return _status == SysStatus::Busy && !IsBusy() ? SysStatus::OK : _status;
}

uint16_t ADC_N::GetData()
{
	if (!ADCx) return 0;
#if defined(STM32F4) || defined(STM32F7)
	if (!_dma.HasSelection() && !IsRepeating() && _status == SysStatus::Busy) {
		if (!(ADCx->SR & ADC_SR_EOC)) return _last_data;
		_status = SysStatus::OK;
	}
	_last_data = static_cast<uint16_t>(ADCx->DR);
	return _last_data;
#else
	return static_cast<uint16_t>(ADCx->DR);
#endif
}

// Main-loop Stop/DeInit only. Failed DMA data is discarded without cache handover.
uint32_t ADC_N::StopDMA()
{
	if (!_dma.HasSelection() || !_buf) return 0;
	// Main owns this stop. Preserve completion/error flags until they are read;
	// no pending DMA callback may consume the software-stop TC in the meantime.
	_dma.Disable_IRQ(DMA_Sx::IRQ::HTC);
	_dma.Disable_IRQ(DMA_Sx::IRQ::TC);
	_dma.Disable_IRQ(DMA_Sx::IRQ::TE);
#if defined(STM32F4) || defined(STM32F7)
	_dma.Disable_IRQ(DMA_Sx::IRQ::DME);
#endif
	_dma.Stream_EN(DISABLE);
	uint32_t flags = _dma.GetIRQFlags();
#if defined(STM32F4) || defined(STM32F7)
	// Main only: EN can clear before the FIFO finishes; TC confirms software
	// stop. Hardware TE terminates without requiring a normal TC event.
	while (!(flags & (DMA_Sx::FLAG_TC | DMA_LISR_TEIF0))) flags = _dma.GetIRQFlags();
#endif
	const uint32_t errors = flags & DMA_Sx::FLAG_ERRORS;
	_dma.ClearFlags();
#if defined(STM32F7)
	if (_cache_policy == System::CachePolicy::Cacheable && !errors && !_errors)
		System::CacheInvalidate(_buf, _buf_bytes);
	_buf_bytes = 0;
#endif
	_buf = nullptr;
	return errors;
}

SysStatus ADC_N::Stop()
{
	if (!ADCx) return SysStatus::NotInit;
	_status = SysStatus::NotInit; // Suppress notifications while stopping in main.
#if !defined(STM32L0) && !defined(STM32G4)
	if (_timer) _timer->Stop();
#endif
#if defined(ADC_ISR_ADRDY)
	adc_hw::RequestStop(ADCx);
	const bool stopped = System::WaitBits(ADCx->CR, ADC_CR_ADSTART | ADC_CR_ADSTP, 0u, ADC_TIMEOUT_MS);
#else
	ADC_CLEAR_BIT(ADCx->CR2, (ADC_CR2_ADON | RUN_FIELDS));
#endif
	const uint32_t errors = StopDMA() | _errors;
#if defined(ADC_ISR_ADRDY)
	if (!stopped) {
		_status = SysStatus::Timeout;
		return SysStatus::Timeout;
	}
#endif
	ClearRunFlags(ADCx);
	_status = errors ? SysStatus::Error : SysStatus::OK;
	return _status;
}

void ADC_N::IRQ_en(IRQ irq, FunctionalState en)
{
	if (!ADCx) return;
	if (irq == IRQ::DMA_TC || irq == IRQ::DMA_HT) {
		if (!_dma.HasSelection()) return;
		if (irq == IRQ::DMA_HT && IsBusy()) return; // Fix half-buffer layout before Start.
		if (irq == IRQ::DMA_TC && !IsRepeating() && en == DISABLE) return;
		bool& enabled = irq == IRQ::DMA_HT ? _dma_ht_irq : _dma_tc_irq;
		enabled = en != DISABLE;
		const DMA_Sx::IRQ source = irq == IRQ::DMA_HT ? DMA_Sx::IRQ::HTC : DMA_Sx::IRQ::TC;
		if (en) _dma.Enable_IRQ(source, false);
		else _dma.Disable_IRQ(source);
		return;
	}
#if defined(ADC_ISR_ADRDY)
	if (en) ADC_SET_BIT(ADCx->IER, static_cast<uint32_t>(irq));
	else ADC_CLEAR_BIT(ADCx->IER, static_cast<uint32_t>(irq));
#else
	if (en) ADC_SET_BIT(ADCx->CR1, static_cast<uint32_t>(irq));
	else ADC_CLEAR_BIT(ADCx->CR1, static_cast<uint32_t>(irq));
#endif
}

// Shared error action, not a dispatcher: no DMA/ADC flag polling or wait loops.
void ADC_N::StopOnError(uint32_t errors)
{
	_errors = _errors | errors;
#if !defined(STM32L0) && !defined(STM32G4)
	if (_timer) _timer->Stop();
#endif
#if defined(ADC_ISR_ADRDY)
	adc_hw::RequestStop(ADCx);
#else
	ADC_CLEAR_BIT(ADCx->CR2, (ADC_CR2_ADON | RUN_FIELDS));
#endif
	if (_buf) {
		_dma.Disable_IRQ(DMA_Sx::IRQ::HTC);
		_dma.Disable_IRQ(DMA_Sx::IRQ::TE);
#if defined(STM32F4) || defined(STM32F7)
		_dma.Disable_IRQ(DMA_Sx::IRQ::DME);
		_dma.Enable_IRQ(DMA_Sx::IRQ::TC, false); // Also needed if circular TC was off.
		_dma.RequestStop();
		// Ensure the DMA handler observes a stop that was already complete.
		NVIC_SetPendingIRQ(_dma.GetIRQn());
		return;
#else
		_dma.RequestStop(); // Error packet is discarded; no CNDTR/buffer read.
		_dma.ClearFlags();
#endif
	}
	_buf = nullptr;
	__DMB();
	_status = SysStatus::Error;
	OnError(_errors);
}

// ADC flags only. DMA completion and errors have a distinct registered handler.
void ADC_N::HandleIRQ()
{
	if (!ADCx) return;
#if defined(ADC_ISR_ADRDY)
	const uint32_t sr = ADCx->ISR;
	const uint32_t flags = sr & ADCx->IER & (ADC_ISR_EOC | ADC_ISR_EOS | ADC_ISR_OVR);
	if (!flags) return;
	ADCx->ISR = flags;
	const bool eoc = (flags & ADC_ISR_EOC) != 0u;
	const bool eos = (flags & ADC_ISR_EOS) != 0u;
	const bool overrun = (flags & ADC_ISR_OVR) != 0u;
#else
	const uint32_t sr = ADCx->SR;
	const uint32_t cr1 = ADCx->CR1;
	const bool eos = (sr & ADC_SR_EOC) && (cr1 & ADC_CR1_EOCIE);
	const bool overrun = (sr & ADC_SR_OVR) && (cr1 & ADC_CR1_OVRIE);
	const uint32_t flags = (eos ? ADC_SR_EOC : 0u) | (overrun ? ADC_SR_OVR : 0u);
	if (!flags) return;
	ADCx->SR = ~flags;
#endif
	const bool dma = _dma.HasSelection();
	if (_status != SysStatus::Busy && !(dma && _status == SysStatus::OK)) return;
	if (_errors) return; // Await the separate DMA error-stop completion.
	if (overrun && (dma || _conversion != Conversion::Continuous)) {
		StopOnError(static_cast<uint32_t>(Error::Overrun));
		return;
	}
	if (!dma && !IsRepeating()) {
#if defined(ADC_ISR_ADRDY)
		if (!(ADCx->CR & ADC_CR_ADSTART)) _status = SysStatus::OK;
#else
		if (sr & ADC_SR_EOC) _status = SysStatus::OK;
#endif
	}
#if defined(ADC_ISR_ADRDY)
	if (eoc) OnEOC();
#endif
	if (eos) OnEOS();
}

void ADC_N::HandleDmaIRQ()
{
	// Registration guarantees DMA ownership. Stop/DeInit own flags while stopping.
	const SysStatus status = _status;
	if (status == SysStatus::NotInit) return;
	const uint32_t flags = _dma.GetIRQFlags();
	if (!flags) return;
	if (status != SysStatus::Busy || !_buf) {
		_dma.ClearFlags();
		return;
	}
	const uint32_t dma_errors = flags & DMA_Sx::FLAG_ERRORS;
#if defined(ADC_ISR_ADRDY)
	if (dma_errors) {
		StopOnError(static_cast<uint32_t>(Error::Dma));
		return;
	}
#else
	if (dma_errors && !(_errors & static_cast<uint32_t>(Error::Dma)))
		StopOnError(static_cast<uint32_t>(Error::Dma));
	if (_errors) {
		// No spin: a later TC IRQ confirms software stop. Hardware TE can stop
		// without TC. Checking EN also rejects a stale circular TC during abort.
		if (_dma.IsEnabled()) return;
		if (!(flags & DMA_Sx::FLAG_TC) && !(dma_errors & DMA_LISR_TEIF0)) return;
		if (!_dma_tc_irq) _dma.Disable_IRQ(DMA_Sx::IRQ::TC);
		_dma.ClearFlags();
		_buf = nullptr;
#if defined(STM32F7)
		_buf_bytes = 0;
#endif
		__DMB();
		_status = SysStatus::Error;
		OnError(_errors);
		return;
	}
#endif
	const bool half = _dma_ht_irq && (flags & DMA_Sx::FLAG_HT);
	const bool complete = _dma_tc_irq && (flags & DMA_Sx::FLAG_TC);
	if (!half && !complete) return;
	__DMB(); // Observe completed DMA writes before accessing/notifying buffer data.
	if (half) {
		_dma.ClearHT_Flag();
#if defined(STM32F7)
		if (_cache_policy == System::CachePolicy::Cacheable)
			System::CacheInvalidate(_buf, _buf_bytes / 2u);
#endif
		OnDmaHalf();
	}
	if (!complete) return;
	_dma.ClearTC_Flag();
	if (!IsRepeating()) {
		_dma.RequestStop(); // TC already confirms finite completion; no EN wait.
#if defined(STM32F7)
		if (_cache_policy == System::CachePolicy::Cacheable) System::CacheInvalidate(_buf, _buf_bytes);
		_buf_bytes = 0;
#endif
		_buf = nullptr;
		__DMB();
		_status = SysStatus::OK;
	}
#if defined(STM32F7)
	else if (_cache_policy == System::CachePolicy::Cacheable) {
		if (_dma_ht_irq)
			System::CacheInvalidate(_buf + _buf_bytes / (2u * sizeof(uint16_t)), _buf_bytes / 2u);
		else System::CacheInvalidate(_buf, _buf_bytes);
	}
#endif
	OnDmaComplete();
}

void ADC_N::DeInit()
{
	if (!ADCx) return;
	_status = SysStatus::NotInit;
#if !defined(STM32L0) && !defined(STM32G4)
	if (_timer) _timer->Stop();
#endif
#if defined(ADC_ISR_ADRDY)
	ADCx->IER = 0;
	adc_hw::RequestStop(ADCx);
#else
	ADCx->CR1 = 0;
	ADCx->CR2 = 0;
#endif
	StopDMA();
	const IRQn_Type none = static_cast<IRQn_Type>(-1);
	const IRQn_Type irqs[2] = { _instance.irqn, _dma.GetIRQn() };
	IIRQHandler* const handlers[2] = { this, &_dma_irq };
	for (unsigned i = 0; i < 2; ++i) {
		if (irqs[i] == none) continue;
		const bool enabled = NVIC_GetEnableIRQ(irqs[i]) != 0;
		NVIC_DisableIRQ(irqs[i]);
		IRQ_Registry::Unregister(irqs[i], handlers[i]);
		if (IRQ_Registry::HasHandlers(irqs[i])) {
			if (enabled) NVIC_EnableIRQ(irqs[i]);
		} else NVIC_ClearPendingIRQ(irqs[i]);
	}
	_dma.Release(); // Returns NotInit without MMIO if setup never acquired DMA.
	ReleaseHardware();
	_dma_ht_irq = false;
	_dma_tc_irq = false;
	_errors = 0;
	_ch_count = 0;
}

void ADC_N::ReleaseHardware()
{
#if defined(STM32G0)
	ADC_SET_BIT(RCC->APBRSTR2, RCC_APBRSTR2_ADCRST);
	ADC_CLEAR_BIT(RCC->APBRSTR2, RCC_APBRSTR2_ADCRST);
#elif defined(STM32L0)
	ADC_SET_BIT(RCC->APB2RSTR, RCC_APB2RSTR_ADCRST);
	ADC_CLEAR_BIT(RCC->APB2RSTR, RCC_APB2RSTR_ADCRST);
#elif defined(STM32G4)
	uint8_t& owners = GroupOwners(_instance.common);
	owners &= ~_instance.owner_bit;
	if (owners) {
		// The reset and the clock gate affect the whole group.
		if (Disable()) ADC_MODIFY_REG(ADCx->CR, ADC_CR_ADVREGEN, ADC_CR_DEEPPWD);
		ADCx = nullptr;
		return;
	}
	ResetGroup(_instance.clk_bit);
#else
	ADCx->CR1 = 0;
	ADCx->CR2 = 0;
	ADCx->SQR1 = 0;
	ADCx->SQR2 = 0;
	ADCx->SQR3 = 0;
	ADCx->SMPR1 = 0;
	ADCx->SMPR2 = 0;
	_last_data = 0;
	if (ADCx == ADC1) ADC_CLEAR_BIT(ADC->CCR, (EN_VREFINT | EN_TEMP | EN_VBAT));
#endif
	ADC_CLEAR_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.clk_reg), _instance.clk_bit);
	ADCx = nullptr;
}
