// STM32F4/F7 regular ADC inputs and register encodings.

static constexpr uint32_t EN_VREFINT = ADC_CCR_TSVREFE;   // enable bits in ADC->CCR
static constexpr uint32_t EN_TEMP    = ADC_CCR_TSVREFE;   // one bit for both
static constexpr uint32_t EN_VBAT    = ADC_CCR_VBATE;
static constexpr uint8_t  CH_VREFINT = 17;
static constexpr uint8_t  CH_VBAT    = 18;
#if defined(STM32F401xC) || defined(STM32F401xE) || defined(STM32F405xx) || defined(STM32F407xx) || \
	defined(STM32F410Cx) || defined(STM32F410Rx) || defined(STM32F410Tx) || defined(STM32F415xx) || defined(STM32F417xx)
static constexpr uint8_t  CH_TEMP    = 16;
#else
static constexpr uint8_t  CH_TEMP    = 18;   // shared with VBAT
#endif

enum class Trigger : uint8_t {
	None = 0xFF,
#if defined(STM32F7)
	TIM1_CC1 = 0, TIM1_CC2 = 1, TIM1_CC3 = 2,
	TIM2_CC2 = 3, TIM5_TRGO = 4, TIM4_CC4 = 5, TIM3_CC4 = 6,
	TIM8_TRGO = 7, TIM1_TRGO = 9, TIM2_TRGO = 11, TIM4_TRGO = 12,
	TIM6_TRGO = 13, EXTI11 = 15
#elif defined(STM32F4)
	TIM1_CC1 = 0, TIM1_CC2 = 1, TIM1_CC3 = 2,
#if defined(TIM2_BASE)
	TIM2_CC2 = 3, TIM2_CC3 = 4, TIM2_CC4 = 5, TIM2_TRGO = 6,
#endif
#if defined(TIM3_BASE)
	TIM3_CC1 = 7, TIM3_TRGO = 8,
#endif
#if defined(TIM4_BASE)
	TIM4_CC4 = 9,
#endif
	TIM5_CC1 = 10, TIM5_CC2 = 11, TIM5_CC3 = 12,
#if defined(TIM8_BASE)
	TIM8_CC1 = 13, TIM8_TRGO = 14,
#endif
	EXTI11 = 15
#endif
};

enum class SMPL : uint8_t {
	DEFAULT = 0,   ///< stub: SetUp() ignores it, see CH_SMPL
};

enum class CH_SMPL : uint8_t {
	CYC_3   = 0,
	CYC_15  = 1,
	CYC_28  = 2,
	CYC_56  = 3,
	CYC_84  = 4,
	CYC_112 = 5,
	CYC_144 = 6,
	CYC_480 = 7,
	DEFAULT = CYC_15,
};

/// ADC1 channels (shared pin mapping with ADC2 — different adc_base).
struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX_DMA2_Stream0 = { DMA2_Stream0_BASE, 0U, ADC1_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA2_Stream4 = { DMA2_Stream4_BASE, 0U, ADC1_BASE, DMA_Sx::DIR::From_Per };  // Stream4 Ch0
	};
	static constexpr Instance instance = { ADC1_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APB2ENR)), RCC_APB2ENR_ADC1EN, ADC_IRQn };

	static constexpr ADC_PIN PA0_IN0   = { GPIOA_BASE,  0,  0, ADC1_BASE };
	static constexpr ADC_PIN PA1_IN1   = { GPIOA_BASE,  1,  1, ADC1_BASE };
	static constexpr ADC_PIN PA2_IN2   = { GPIOA_BASE,  2,  2, ADC1_BASE };
	static constexpr ADC_PIN PA3_IN3   = { GPIOA_BASE,  3,  3, ADC1_BASE };
	static constexpr ADC_PIN PA4_IN4   = { GPIOA_BASE,  4,  4, ADC1_BASE };
	static constexpr ADC_PIN PA5_IN5   = { GPIOA_BASE,  5,  5, ADC1_BASE };
	static constexpr ADC_PIN PA6_IN6   = { GPIOA_BASE,  6,  6, ADC1_BASE };
	static constexpr ADC_PIN PA7_IN7   = { GPIOA_BASE,  7,  7, ADC1_BASE };
	static constexpr ADC_PIN PB0_IN8   = { GPIOB_BASE,  0,  8, ADC1_BASE };
	static constexpr ADC_PIN PB1_IN9   = { GPIOB_BASE,  1,  9, ADC1_BASE };
	static constexpr ADC_PIN PC0_IN10  = { GPIOC_BASE,  0, 10, ADC1_BASE };
	static constexpr ADC_PIN PC1_IN11  = { GPIOC_BASE,  1, 11, ADC1_BASE };
	static constexpr ADC_PIN PC2_IN12  = { GPIOC_BASE,  2, 12, ADC1_BASE };
	static constexpr ADC_PIN PC3_IN13  = { GPIOC_BASE,  3, 13, ADC1_BASE };
	static constexpr ADC_PIN PC4_IN14  = { GPIOC_BASE,  4, 14, ADC1_BASE };
	static constexpr ADC_PIN PC5_IN15  = { GPIOC_BASE,  5, 15, ADC1_BASE };
};

#if defined(ADC2_BASE)
/// ADC2 — same GPIO pins as ADC1, different adc_base.
/// Absent on F401/F410/F411/F412/F413/F423.
struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX_DMA2_Stream2 = { DMA2_Stream2_BASE, 1U, ADC2_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA2_Stream3 = { DMA2_Stream3_BASE, 1U, ADC2_BASE, DMA_Sx::DIR::From_Per };  // Stream3 Ch1
	};
	static constexpr Instance instance = { ADC2_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APB2ENR)), RCC_APB2ENR_ADC2EN, ADC_IRQn };

	static constexpr ADC_PIN PA0_IN0   = { GPIOA_BASE,  0,  0, ADC2_BASE };
	static constexpr ADC_PIN PA1_IN1   = { GPIOA_BASE,  1,  1, ADC2_BASE };
	static constexpr ADC_PIN PA2_IN2   = { GPIOA_BASE,  2,  2, ADC2_BASE };
	static constexpr ADC_PIN PA3_IN3   = { GPIOA_BASE,  3,  3, ADC2_BASE };
	static constexpr ADC_PIN PA4_IN4   = { GPIOA_BASE,  4,  4, ADC2_BASE };
	static constexpr ADC_PIN PA5_IN5   = { GPIOA_BASE,  5,  5, ADC2_BASE };
	static constexpr ADC_PIN PA6_IN6   = { GPIOA_BASE,  6,  6, ADC2_BASE };
	static constexpr ADC_PIN PA7_IN7   = { GPIOA_BASE,  7,  7, ADC2_BASE };
	static constexpr ADC_PIN PB0_IN8   = { GPIOB_BASE,  0,  8, ADC2_BASE };
	static constexpr ADC_PIN PB1_IN9   = { GPIOB_BASE,  1,  9, ADC2_BASE };
	static constexpr ADC_PIN PC0_IN10  = { GPIOC_BASE,  0, 10, ADC2_BASE };
	static constexpr ADC_PIN PC1_IN11  = { GPIOC_BASE,  1, 11, ADC2_BASE };
	static constexpr ADC_PIN PC2_IN12  = { GPIOC_BASE,  2, 12, ADC2_BASE };
	static constexpr ADC_PIN PC3_IN13  = { GPIOC_BASE,  3, 13, ADC2_BASE };
	static constexpr ADC_PIN PC4_IN14  = { GPIOC_BASE,  4, 14, ADC2_BASE };
	static constexpr ADC_PIN PC5_IN15  = { GPIOC_BASE,  5, 15, ADC2_BASE };
};
#endif  // ADC2_BASE

#if defined(ADC3_BASE)
/// ADC3 — PA0-PA3, PC0-PC3 shared with ADC1/2, the rest on PORTF.
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX_DMA2_Stream0 = { DMA2_Stream0_BASE, 2U, ADC3_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA2_Stream1 = { DMA2_Stream1_BASE, 2U, ADC3_BASE, DMA_Sx::DIR::From_Per };  // Stream1 Ch2
	};
	static constexpr Instance instance = { ADC3_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APB2ENR)), RCC_APB2ENR_ADC3EN, ADC_IRQn };

	static constexpr ADC_PIN PA0_IN0   = { GPIOA_BASE,  0,  0, ADC3_BASE };
	static constexpr ADC_PIN PA1_IN1   = { GPIOA_BASE,  1,  1, ADC3_BASE };
	static constexpr ADC_PIN PA2_IN2   = { GPIOA_BASE,  2,  2, ADC3_BASE };
	static constexpr ADC_PIN PA3_IN3   = { GPIOA_BASE,  3,  3, ADC3_BASE };
	static constexpr ADC_PIN PC0_IN10  = { GPIOC_BASE,  0, 10, ADC3_BASE };
	static constexpr ADC_PIN PC1_IN11  = { GPIOC_BASE,  1, 11, ADC3_BASE };
	static constexpr ADC_PIN PC2_IN12  = { GPIOC_BASE,  2, 12, ADC3_BASE };
	static constexpr ADC_PIN PC3_IN13  = { GPIOC_BASE,  3, 13, ADC3_BASE };
	static constexpr ADC_PIN PF3_IN9   = { GPIOF_BASE,  3,  9, ADC3_BASE };
	static constexpr ADC_PIN PF4_IN14  = { GPIOF_BASE,  4, 14, ADC3_BASE };
	static constexpr ADC_PIN PF5_IN15  = { GPIOF_BASE,  5, 15, ADC3_BASE };
	static constexpr ADC_PIN PF6_IN4   = { GPIOF_BASE,  6,  4, ADC3_BASE };
	static constexpr ADC_PIN PF7_IN5   = { GPIOF_BASE,  7,  5, ADC3_BASE };
	static constexpr ADC_PIN PF8_IN6   = { GPIOF_BASE,  8,  6, ADC3_BASE };
	static constexpr ADC_PIN PF9_IN7   = { GPIOF_BASE,  9,  7, ADC3_BASE };
	static constexpr ADC_PIN PF10_IN8  = { GPIOF_BASE, 10,  8, ADC3_BASE };
};
#endif  // ADC3_BASE
