// STM32G4 regular ADC inputs and register encodings.

private:
// RM0440, regular triggers. Group-specific values carry a tag above EXTSEL.
static constexpr uint8_t TriggerADC12 = 1u << 5;
static constexpr uint8_t TriggerADC345 = 1u << 6;

public:
enum class Trigger : uint8_t {
	TIM1_CC1 = TriggerADC12 | 0, TIM1_CC2 = TriggerADC12 | 1, TIM1_CC3 = 2,
	TIM2_CC2 = TriggerADC12 | 3, TIM3_TRGO = 4, TIM4_CC4 = TriggerADC12 | 5,
	EXTI11 = 6, TIM8_TRGO = 7, TIM1_TRGO = 9, TIM2_TRGO = 11, TIM4_TRGO = 12,
	TIM6_TRGO = 13, TIM15_TRGO = 14, TIM3_CC4 = TriggerADC12 | 15,
	TIM20_TRGO = 16, TIM20_CC1 = 18, TIM20_CC2 = TriggerADC12 | 19,
	TIM20_CC3 = TriggerADC12 | 20, TIM7_TRGO = 30,
	TIM3_CC1 = TriggerADC345 | 0, TIM2_CC3 = TriggerADC345 | 1,
	TIM8_CC1 = TriggerADC345 | 3, EXTI2 = 5, TIM4_CC1 = TriggerADC345 | 6,
	TIM2_CC1 = TriggerADC345 | 15,
	None = 0xFF
};

private:
static constexpr bool TriggerMatchesGroup(Trigger source, const Instance& instance)
{
	if (source == Trigger::None) return true;
	const bool adc12 = instance.common == ADC12_COMMON_BASE;
	const uint8_t tag = adc12 ? TriggerADC345 : TriggerADC12;
	return source != (adc12 ? Trigger::EXTI2 : Trigger::EXTI11)
		&& !(static_cast<uint8_t>(source) & tag);
}

static constexpr uintptr_t TriggerTimerBase(Trigger source)
{
	switch (source) {
	case Trigger::TIM1_CC1:
	case Trigger::TIM1_CC2:
	case Trigger::TIM1_CC3:
	case Trigger::TIM1_TRGO: return TIM1_BASE;
	case Trigger::TIM2_CC1:
	case Trigger::TIM2_CC2:
	case Trigger::TIM2_CC3:
	case Trigger::TIM2_TRGO: return TIM2_BASE;
#if defined(TIM3_BASE)
	case Trigger::TIM3_CC1:
	case Trigger::TIM3_CC4:
	case Trigger::TIM3_TRGO: return TIM3_BASE;
#endif
#if defined(TIM4_BASE)
	case Trigger::TIM4_CC1:
	case Trigger::TIM4_CC4:
	case Trigger::TIM4_TRGO: return TIM4_BASE;
#endif
#if defined(TIM6_BASE)
	case Trigger::TIM6_TRGO: return TIM6_BASE;
#endif
#if defined(TIM7_BASE)
	case Trigger::TIM7_TRGO: return TIM7_BASE;
#endif
#if defined(TIM8_BASE)
	case Trigger::TIM8_CC1:
	case Trigger::TIM8_TRGO: return TIM8_BASE;
#endif
#if defined(TIM15_BASE)
	case Trigger::TIM15_TRGO: return TIM15_BASE;
#endif
#if defined(TIM20_BASE)
	case Trigger::TIM20_CC1:
	case Trigger::TIM20_CC2:
	case Trigger::TIM20_CC3:
	case Trigger::TIM20_TRGO: return TIM20_BASE;
#endif
	default: return 0;
	}
}

public:

enum class CH_SMPL : uint8_t {
	CYC_2_5, CYC_6_5, CYC_12_5, CYC_24_5, CYC_47_5, CYC_92_5, CYC_247_5, CYC_640_5,
	DEFAULT = CYC_12_5
};

// Internal inputs in VREFINT, TEMP, VBAT order. 0xFF denotes an absent input.
struct _1 {
	static constexpr Instance instance = {
		ADC1_BASE, RCC_BASE + offsetof(RCC_TypeDef, AHB2ENR), RCC_AHB2ENR_ADC12EN, ADC1_2_IRQn,
		5u, ADC12_COMMON_BASE, 1u << 0, { 18, 16, 17 }
	};

	static constexpr ADC_PIN PA0_IN1 = { GPIOA_BASE, 0, 1, ADC1_BASE };
	static constexpr ADC_PIN PA1_IN2 = { GPIOA_BASE, 1, 2, ADC1_BASE };
	static constexpr ADC_PIN PA2_IN3 = { GPIOA_BASE, 2, 3, ADC1_BASE };
	static constexpr ADC_PIN PA3_IN4 = { GPIOA_BASE, 3, 4, ADC1_BASE };
	static constexpr ADC_PIN PB0_IN15 = { GPIOB_BASE, 0, 15, ADC1_BASE };
	static constexpr ADC_PIN PB1_IN12 = { GPIOB_BASE, 1, 12, ADC1_BASE };
	static constexpr ADC_PIN PB11_IN14 = { GPIOB_BASE, 11, 14, ADC1_BASE };
	static constexpr ADC_PIN PB12_IN11 = { GPIOB_BASE, 12, 11, ADC1_BASE };
	static constexpr ADC_PIN PB14_IN5 = { GPIOB_BASE, 14, 5, ADC1_BASE };
	static constexpr ADC_PIN PC0_IN6 = { GPIOC_BASE, 0, 6, ADC1_BASE };
	static constexpr ADC_PIN PC1_IN7 = { GPIOC_BASE, 1, 7, ADC1_BASE };
	static constexpr ADC_PIN PC2_IN8 = { GPIOC_BASE, 2, 8, ADC1_BASE };
	static constexpr ADC_PIN PC3_IN9 = { GPIOC_BASE, 3, 9, ADC1_BASE };
	static constexpr ADC_PIN PF0_IN10 = { GPIOF_BASE, 0, 10, ADC1_BASE };
};

struct _2 {
	static constexpr Instance instance = {
		ADC2_BASE, RCC_BASE + offsetof(RCC_TypeDef, AHB2ENR), RCC_AHB2ENR_ADC12EN, ADC1_2_IRQn,
		36u, ADC12_COMMON_BASE, 1u << 1, { 0xFF, 0xFF, 0xFF }
	};

	static constexpr ADC_PIN PA0_IN1 = { GPIOA_BASE, 0, 1, ADC2_BASE };
	static constexpr ADC_PIN PA1_IN2 = { GPIOA_BASE, 1, 2, ADC2_BASE };
	static constexpr ADC_PIN PA4_IN17 = { GPIOA_BASE, 4, 17, ADC2_BASE };
	static constexpr ADC_PIN PA5_IN13 = { GPIOA_BASE, 5, 13, ADC2_BASE };
	static constexpr ADC_PIN PA6_IN3 = { GPIOA_BASE, 6, 3, ADC2_BASE };
	static constexpr ADC_PIN PA7_IN4 = { GPIOA_BASE, 7, 4, ADC2_BASE };
	static constexpr ADC_PIN PB2_IN12 = { GPIOB_BASE, 2, 12, ADC2_BASE };
	static constexpr ADC_PIN PB11_IN14 = { GPIOB_BASE, 11, 14, ADC2_BASE };
	static constexpr ADC_PIN PB15_IN15 = { GPIOB_BASE, 15, 15, ADC2_BASE };
	static constexpr ADC_PIN PC0_IN6 = { GPIOC_BASE, 0, 6, ADC2_BASE };
	static constexpr ADC_PIN PC1_IN7 = { GPIOC_BASE, 1, 7, ADC2_BASE };
	static constexpr ADC_PIN PC2_IN8 = { GPIOC_BASE, 2, 8, ADC2_BASE };
	static constexpr ADC_PIN PC3_IN9 = { GPIOC_BASE, 3, 9, ADC2_BASE };
	static constexpr ADC_PIN PC4_IN5 = { GPIOC_BASE, 4, 5, ADC2_BASE };
	static constexpr ADC_PIN PC5_IN11 = { GPIOC_BASE, 5, 11, ADC2_BASE };
	static constexpr ADC_PIN PF1_IN10 = { GPIOF_BASE, 1, 10, ADC2_BASE };
};

#if defined(ADC3_BASE)
struct _3 {
	static constexpr Instance instance = {
		ADC3_BASE, RCC_BASE + offsetof(RCC_TypeDef, AHB2ENR), RCC_AHB2ENR_ADC345EN, ADC3_IRQn,
		37u, ADC345_COMMON_BASE, 1u << 2, { 18, 0xFF, 17 }
	};

	static constexpr ADC_PIN PB0_IN12 = { GPIOB_BASE, 0, 12, ADC3_BASE };
	static constexpr ADC_PIN PB1_IN1 = { GPIOB_BASE, 1, 1, ADC3_BASE };
	static constexpr ADC_PIN PB13_IN5 = { GPIOB_BASE, 13, 5, ADC3_BASE };
	static constexpr ADC_PIN PD10_IN7 = { GPIOD_BASE, 10, 7, ADC3_BASE };
#if !defined(STM32G411xC)
	static constexpr ADC_PIN PD11_IN8 = { GPIOD_BASE, 11, 8, ADC3_BASE };
	static constexpr ADC_PIN PD12_IN9 = { GPIOD_BASE, 12, 9, ADC3_BASE };
	static constexpr ADC_PIN PD13_IN10 = { GPIOD_BASE, 13, 10, ADC3_BASE };
	static constexpr ADC_PIN PD14_IN11 = { GPIOD_BASE, 14, 11, ADC3_BASE };
#endif
	static constexpr ADC_PIN PE7_IN4 = { GPIOE_BASE, 7, 4, ADC3_BASE };
	static constexpr ADC_PIN PE8_IN6 = { GPIOE_BASE, 8, 6, ADC3_BASE };
	static constexpr ADC_PIN PE9_IN2 = { GPIOE_BASE, 9, 2, ADC3_BASE };
	static constexpr ADC_PIN PE10_IN14 = { GPIOE_BASE, 10, 14, ADC3_BASE };
	static constexpr ADC_PIN PE11_IN15 = { GPIOE_BASE, 11, 15, ADC3_BASE };
	static constexpr ADC_PIN PE12_IN16 = { GPIOE_BASE, 12, 16, ADC3_BASE };
	static constexpr ADC_PIN PE13_IN3 = { GPIOE_BASE, 13, 3, ADC3_BASE };
};
#endif

#if defined(ADC4_BASE)
struct _4 {
	static constexpr Instance instance = {
		ADC4_BASE, RCC_BASE + offsetof(RCC_TypeDef, AHB2ENR), RCC_AHB2ENR_ADC345EN, ADC4_IRQn,
		38u, ADC345_COMMON_BASE, 1u << 3, { 18, 0xFF, 0xFF }
	};

	static constexpr ADC_PIN PB12_IN3 = { GPIOB_BASE, 12, 3, ADC4_BASE };
	static constexpr ADC_PIN PB14_IN4 = { GPIOB_BASE, 14, 4, ADC4_BASE };
	static constexpr ADC_PIN PB15_IN5 = { GPIOB_BASE, 15, 5, ADC4_BASE };
	static constexpr ADC_PIN PD8_IN12 = { GPIOD_BASE, 8, 12, ADC4_BASE };
	static constexpr ADC_PIN PD9_IN13 = { GPIOD_BASE, 9, 13, ADC4_BASE };
	static constexpr ADC_PIN PD10_IN7 = { GPIOD_BASE, 10, 7, ADC4_BASE };
	static constexpr ADC_PIN PD11_IN8 = { GPIOD_BASE, 11, 8, ADC4_BASE };
	static constexpr ADC_PIN PD12_IN9 = { GPIOD_BASE, 12, 9, ADC4_BASE };
	static constexpr ADC_PIN PD13_IN10 = { GPIOD_BASE, 13, 10, ADC4_BASE };
	static constexpr ADC_PIN PD14_IN11 = { GPIOD_BASE, 14, 11, ADC4_BASE };
	static constexpr ADC_PIN PE8_IN6 = { GPIOE_BASE, 8, 6, ADC4_BASE };
	static constexpr ADC_PIN PE10_IN14 = { GPIOE_BASE, 10, 14, ADC4_BASE };
	static constexpr ADC_PIN PE11_IN15 = { GPIOE_BASE, 11, 15, ADC4_BASE };
	static constexpr ADC_PIN PE12_IN16 = { GPIOE_BASE, 12, 16, ADC4_BASE };
	static constexpr ADC_PIN PE14_IN1 = { GPIOE_BASE, 14, 1, ADC4_BASE };
	static constexpr ADC_PIN PE15_IN2 = { GPIOE_BASE, 15, 2, ADC4_BASE };
};
#endif

#if defined(ADC5_BASE)
struct _5 {
	static constexpr Instance instance = {
		ADC5_BASE, RCC_BASE + offsetof(RCC_TypeDef, AHB2ENR), RCC_AHB2ENR_ADC345EN, ADC5_IRQn,
		39u, ADC345_COMMON_BASE, 1u << 4, { 18, 4, 17 }
	};

	static constexpr ADC_PIN PA8_IN1 = { GPIOA_BASE, 8, 1, ADC5_BASE };
	static constexpr ADC_PIN PA9_IN2 = { GPIOA_BASE, 9, 2, ADC5_BASE };
	static constexpr ADC_PIN PD8_IN12 = { GPIOD_BASE, 8, 12, ADC5_BASE };
	static constexpr ADC_PIN PD9_IN13 = { GPIOD_BASE, 9, 13, ADC5_BASE };
	static constexpr ADC_PIN PD10_IN7 = { GPIOD_BASE, 10, 7, ADC5_BASE };
	static constexpr ADC_PIN PD11_IN8 = { GPIOD_BASE, 11, 8, ADC5_BASE };
	static constexpr ADC_PIN PD12_IN9 = { GPIOD_BASE, 12, 9, ADC5_BASE };
	static constexpr ADC_PIN PD13_IN10 = { GPIOD_BASE, 13, 10, ADC5_BASE };
	static constexpr ADC_PIN PD14_IN11 = { GPIOD_BASE, 14, 11, ADC5_BASE };
	static constexpr ADC_PIN PE8_IN6 = { GPIOE_BASE, 8, 6, ADC5_BASE };
	static constexpr ADC_PIN PE10_IN14 = { GPIOE_BASE, 10, 14, ADC5_BASE };
	static constexpr ADC_PIN PE11_IN15 = { GPIOE_BASE, 11, 15, ADC5_BASE };
	static constexpr ADC_PIN PE12_IN16 = { GPIOE_BASE, 12, 16, ADC5_BASE };
};
#endif
