// STM32L0 regular ADC inputs and register encodings.

enum class Trigger : uint8_t {
	TIM6_TRGO = 0, TIM21_CC2 = 1, TIM2_TRGO = 2, TIM2_CC4 = 3,
	TIM22_TRGO = 4, TIM2_CC3 = 5, TIM3_TRGO = 6, EXTI11 = 7,
	TIM21_TRGO = 4 | (1u << 3), // Category 1 routes selector 4 to TIM21.
	None = 0xFF
};

private:
static constexpr uintptr_t TriggerTimerBase(Trigger source)
{
	switch (source) {
#if defined(TIM6_BASE)
	case Trigger::TIM6_TRGO: return TIM6_BASE;
#endif
	case Trigger::TIM21_CC2: return TIM21_BASE;
#if defined(STM32L010x4) || defined(STM32L011xx) || defined(STM32L021xx)
	case Trigger::TIM21_TRGO: return TIM21_BASE;
#elif defined(TIM22_BASE)
	case Trigger::TIM22_TRGO: return TIM22_BASE;
#endif
	case Trigger::TIM2_TRGO:
	case Trigger::TIM2_CC4:
#if !defined(STM32L010x4) && !defined(STM32L051xx) && !defined(STM32L052xx) && \
	!defined(STM32L053xx) && !defined(STM32L062xx) && !defined(STM32L063xx)
	case Trigger::TIM2_CC3:
#endif
		return TIM2_BASE;
#if defined(TIM3_BASE)
	case Trigger::TIM3_TRGO: return TIM3_BASE;
#endif
	default: return 0;
	}
}

public:

enum class SMPL : uint8_t {
	CYC_1_5, CYC_3_5, CYC_7_5, CYC_12_5, CYC_19_5, CYC_39_5, CYC_79_5, CYC_160_5,
	DEFAULT = CYC_12_5
};

static constexpr uint8_t CH_VREFINT = 17;
static constexpr uint8_t CH_TEMP = 18;
static constexpr uint8_t CH_VBAT = 0;
static constexpr uint32_t EN_VREFINT = ADC_CCR_VREFEN;
#if defined(ADC_CCR_TSEN)
static constexpr uint32_t EN_TEMP = ADC_CCR_TSEN;
#else
static constexpr uint32_t EN_TEMP = 0;
#endif
static constexpr uint32_t EN_VBAT = 0; // L0 has no VBAT input.

struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX_DMA1_Channel1 = { DMA1_Channel1_BASE, 0u, ADC1_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Channel2 = { DMA1_Channel2_BASE, 0u, ADC1_BASE, DMA_Sx::DIR::From_Per };
#if defined(STM32L010x4) || defined(STM32L011xx) || defined(STM32L021xx)
		static constexpr DMA_Sx::DMAReq RX_DMA1_Channel4 = { DMA1_Channel4_BASE, 0u, ADC1_BASE, DMA_Sx::DIR::From_Per };
#endif
	};

	static constexpr Instance instance = {
		ADC1_BASE, RCC_BASE + offsetof(RCC_TypeDef, APB2ENR), RCC_APB2ENR_ADCEN, ADC1_IRQn
	};

	static constexpr ADC_PIN PA0_IN0 = { GPIOA_BASE, 0, 0, ADC1_BASE };
	static constexpr ADC_PIN PA1_IN1 = { GPIOA_BASE, 1, 1, ADC1_BASE };
	static constexpr ADC_PIN PA2_IN2 = { GPIOA_BASE, 2, 2, ADC1_BASE };
	static constexpr ADC_PIN PA3_IN3 = { GPIOA_BASE, 3, 3, ADC1_BASE };
	static constexpr ADC_PIN PA4_IN4 = { GPIOA_BASE, 4, 4, ADC1_BASE };
	static constexpr ADC_PIN PA5_IN5 = { GPIOA_BASE, 5, 5, ADC1_BASE };
	static constexpr ADC_PIN PA6_IN6 = { GPIOA_BASE, 6, 6, ADC1_BASE };
	static constexpr ADC_PIN PA7_IN7 = { GPIOA_BASE, 7, 7, ADC1_BASE };
	static constexpr ADC_PIN PB0_IN8 = { GPIOB_BASE, 0, 8, ADC1_BASE };
	static constexpr ADC_PIN PB1_IN9 = { GPIOB_BASE, 1, 9, ADC1_BASE };
#if !defined(STM32L010x4) && !defined(STM32L010x6) && !defined(STM32L011xx) && \
	!defined(STM32L021xx) && !defined(STM32L031xx) && !defined(STM32L041xx)
	static constexpr ADC_PIN PC0_IN10 = { GPIOC_BASE, 0, 10, ADC1_BASE };
	static constexpr ADC_PIN PC1_IN11 = { GPIOC_BASE, 1, 11, ADC1_BASE };
	static constexpr ADC_PIN PC2_IN12 = { GPIOC_BASE, 2, 12, ADC1_BASE };
#if !defined(STM32L082xx)
	static constexpr ADC_PIN PC3_IN13 = { GPIOC_BASE, 3, 13, ADC1_BASE };
	static constexpr ADC_PIN PC4_IN14 = { GPIOC_BASE, 4, 14, ADC1_BASE };
	static constexpr ADC_PIN PC5_IN15 = { GPIOC_BASE, 5, 15, ADC1_BASE };
#endif
#endif
};
