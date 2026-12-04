/**
 * @file dac.cpp
 * @brief Configure one direct-output DAC channel without resetting the shared block.
 */
#include "dac.hpp"

#if defined(DAC1)

#if defined(STM32G4)
static constexpr uint32_t DAC_READY_TIMEOUT_MS = 2U;
#endif

SysInitStatus DAC_Module::SetUp()
{
	if (data_out) return SysInitStatus::InitError;
	DAC_TypeDef* const DACx = reinterpret_cast<DAC_TypeDef*>(_instance.periph);
	DAC_SET_BIT(*reinterpret_cast<volatile uint32_t*>(_instance.clk_reg), _instance.clk_bit);
	(void)*reinterpret_cast<volatile uint32_t*>(_instance.clk_reg);

#if defined(DAC_CR_EN2)
	const bool first_channel = ch == CHANNEL::CH1;
	const uint32_t shift = first_channel ? DAC_CR_EN1_Pos : DAC_CR_EN2_Pos;
	volatile uint32_t* const output = first_channel ? &DACx->DHR12R1 : &DACx->DHR12R2;
#else
	constexpr bool first_channel = true;
	constexpr uint32_t shift = DAC_CR_EN1_Pos;
	volatile uint32_t* const output = &DACx->DHR12R1;
#endif
	PIN(GPIOA, first_channel ? _instance.ch1_pin : _instance.ch2_pin).SetUp(PIN::TYPE::ANALOG);
	// CR channel fields have identical layout, shifted by EN2_Pos for CH2.
	constexpr uint32_t channel_mask = DAC_CR_EN1 | DAC_CR_TEN1 | DAC_CR_TSEL1
		| DAC_CR_WAVE1 | DAC_CR_MAMP1 | DAC_CR_DMAEN1 | DAC_CR_DMAUDRIE1
#if defined(STM32G0) || defined(STM32G4)
		| DAC_CR_CEN1;
#else
		| DAC_CR_BOFF1;
#endif
	DAC_CLEAR_BIT(DACx->CR, (channel_mask << shift));
#if defined(STM32G4)
	// MODE=0 selects a buffered external output. HFSEL is shared by both channels.
	const uint32_t hclk = System::SystemCoreClock;
	const uint32_t hfsel = hclk >= 160U * MHz ? DAC_MCR_HFSEL_1 :
		hclk >= 80U * MHz ? DAC_MCR_HFSEL_0 : 0U;
	const uint32_t mode_mask = (DAC_MCR_MODE1 | DAC_MCR_SINFORMAT1 | DAC_MCR_DMADOUBLE1) << shift;
	DAC_MODIFY_REG(DACx->MCR, mode_mask | DAC_MCR_HFSEL, hfsel);
#elif defined(STM32G0)
	// MODE=0 selects a buffered external output.
	DAC_CLEAR_BIT(DACx->MCR, (DAC_MCR_MODE1 << shift));
#endif
	DACx->SR = DAC_SR_DMAUDR1 << shift; // W1C: clear only this channel's old underrun.
	*output = 0;
	const uint32_t enable = DAC_CR_EN1 << shift;
	DAC_SET_BIT(DACx->CR, enable);
#if defined(STM32G4)
	const uint32_t ready = DAC_SR_DAC1RDY << shift;
	if (!System::WaitBits(DACx->SR, ready, ready, DAC_READY_TIMEOUT_MS)) {
		DAC_CLEAR_BIT(DACx->CR, enable);
		return SysInitStatus::InitError;
	}
#endif
	data_out = output;
	return SysInitStatus::InitOK;
}

void DAC_Module::DeInit()
{
	if (!data_out) return;
	DAC_TypeDef* const DACx = reinterpret_cast<DAC_TypeDef*>(_instance.periph);
#if defined(DAC_CR_EN2)
	const uint32_t enable = ch == CHANNEL::CH1 ? DAC_CR_EN1 : DAC_CR_EN2;
#else
	constexpr uint32_t enable = DAC_CR_EN1;
#endif
	DAC_CLEAR_BIT(DACx->CR, enable);
	data_out = nullptr;
}

#endif // Supported family with DAC.
