#pragma once

namespace adc_hw {

#if defined(ADC_ISR_ADRDY)

// CR commands are set by writing 1. Writing 0 leaves them to hardware.
inline constexpr uint32_t CR_COMMANDS = ADC_CR_ADCAL | ADC_CR_ADEN | ADC_CR_ADDIS
	| ADC_CR_ADSTART | ADC_CR_ADSTP
#if defined(STM32G4)
	| ADC_CR_JADSTART | ADC_CR_JADSTP
#endif
	;

// The ADC must be idle when changing its regular conversion configuration.
inline void ConfigureRun(ADC_TypeDef* adc, bool dma, bool circular, bool continuous,
	bool triggered, uint8_t source)
{
#if defined(STM32G4)
	uint32_t cfg = ADC_CFGR_JQDIS; // This driver uses only the regular group.
	if (dma) cfg |= ADC_CFGR_DMAEN | (circular ? ADC_CFGR_DMACFG : 0u);
	if (continuous) cfg |= ADC_CFGR_CONT | (dma ? 0u : ADC_CFGR_OVRMOD);
	if (triggered)
		cfg |= ADC_CFGR_EXTEN_0 | ((uint32_t{source} << ADC_CFGR_EXTSEL_Pos) & ADC_CFGR_EXTSEL);
	adc->CFGR = cfg;
#else
#if defined(STM32G0)
	uint32_t cfg = ADC_CFGR1_CHSELRMOD;
#else
	uint32_t cfg = 0; // Forward bitmask scan on L0.
#endif
	if (dma) cfg |= ADC_CFGR1_DMAEN | (circular ? ADC_CFGR1_DMACFG : 0u);
	if (continuous) cfg |= ADC_CFGR1_CONT | (dma ? 0u : ADC_CFGR1_OVRMOD);
	if (triggered)
		cfg |= ADC_CFGR1_EXTEN_0 | ((uint32_t{source} << ADC_CFGR1_EXTSEL_Pos) & ADC_CFGR1_EXTSEL);
	adc->CFGR1 = cfg;
#endif
}

inline void RequestStop(ADC_TypeDef* adc)
{
	const uint32_t cr = adc->CR;
	if ((cr & (ADC_CR_ADSTART | ADC_CR_ADSTP | ADC_CR_ADDIS)) != ADC_CR_ADSTART) return;
#if ADC_USE_ATOMIC
	ADC_MODIFY_REG(adc->CR, CR_COMMANDS, ADC_CR_ADSTP);
#else
	adc->CR = (cr & ~CR_COMMANDS) | ADC_CR_ADSTP;
#endif
}

#endif

#if defined(STM32G4)

// Zero-based rank. SQR1 holds length plus four ranks, then SQR2/SQR3
// hold five each and SQR4 holds the final two. Rank fields are six bits apart.
inline volatile uint32_t& RankRegister(ADC_TypeDef* adc, uint8_t rank, uint32_t& shift)
{
	constexpr uint32_t rank_stride = ADC_SQR1_SQ2_Pos - ADC_SQR1_SQ1_Pos;
	if (rank < 4) { shift = ADC_SQR1_SQ1_Pos + rank * rank_stride; return adc->SQR1; }
	if (rank < 9) { shift = (rank - 4u) * rank_stride; return adc->SQR2; }
	if (rank < 14) { shift = (rank - 9u) * rank_stride; return adc->SQR3; }
	shift = (rank - 14u) * rank_stride;
	return adc->SQR4;
}

#endif

} // namespace adc_hw
