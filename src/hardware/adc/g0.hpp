// STM32G0 regular ADC inputs and register encodings.

// G051/G061/G071/G081/G0B1/G0C1 (devices with COMP) share the line with COMP.
#if defined(COMP1_BASE)
#  define ADC_N_G0_IRQN  ADC1_COMP_IRQn
#else
#  define ADC_N_G0_IRQN  ADC1_IRQn
#endif

static constexpr uint8_t  CH_TEMP    = 12;
static constexpr uint8_t  CH_VREFINT = 13;
static constexpr uint8_t  CH_VBAT    = 14;
static constexpr uint32_t EN_VREFINT = ADC_CCR_VREFEN;    // enable bits in ADC->CCR
static constexpr uint32_t EN_TEMP    = ADC_CCR_TSEN;
static constexpr uint32_t EN_VBAT    = ADC_CCR_VBATEN;

enum class Trigger : uint8_t {
	None = 0xFF,
	TIM1_CC4 = 1,
#if defined(TIM2_BASE)
	TIM2_TRGO = 2,
#endif
	TIM3_TRGO = 3,
#if defined(TIM15_BASE)
	TIM15_TRGO = 4,
#endif
#if defined(TIM6_BASE)
	TIM6_TRGO = 5,
#endif
#if defined(TIM4_BASE)
	TIM4_TRGO = 6,
#endif
	EXTI11 = 7
};

enum class SMPL : uint8_t {
	CYC_1_5   = 0,
	CYC_3_5   = 1,
	CYC_7_5   = 2,
	CYC_12_5  = 3,
	CYC_19_5  = 4,
	CYC_39_5  = 5,
	CYC_79_5  = 6,
	CYC_160_5 = 7,
	DEFAULT   = CYC_12_5,
};

enum class CH_SMPL : uint8_t {
	SMP1    = 0,
	SMP2    = 1,
	DEFAULT = SMP1,
};

/// External ADC1 channels for all STM32G0 lines.
struct IN {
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
	static constexpr ADC_PIN PB2_IN10  = { GPIOB_BASE,  2, 10, ADC1_BASE };
	static constexpr ADC_PIN PB10_IN11 = { GPIOB_BASE, 10, 11, ADC1_BASE };   ///< 48+ pin packages
	static constexpr ADC_PIN PB11_IN15 = { GPIOB_BASE, 11, 15, ADC1_BASE };   ///< 48+ pin packages
	static constexpr ADC_PIN PB12_IN16 = { GPIOB_BASE, 12, 16, ADC1_BASE };   ///< 48+ pin packages
#if defined(STM32G030xx) || defined(STM32G031xx) || defined(STM32G041xx) || \
	defined(STM32G050xx) || defined(STM32G051xx) || defined(STM32G061xx)
	// Alternatives for IN11/IN15/IN16 in packages without PB10-PB12 (≤ 32 pins)
	static constexpr ADC_PIN PB7_IN11  = { GPIOB_BASE,  7, 11, ADC1_BASE };
	static constexpr ADC_PIN PA11_IN15 = { GPIOA_BASE, 11, 15, ADC1_BASE };
	static constexpr ADC_PIN PA12_IN16 = { GPIOA_BASE, 12, 16, ADC1_BASE };
	// SWDIO / SWCLK — using them as analog inputs disables debugging
	static constexpr ADC_PIN PA13_IN17 = { GPIOA_BASE, 13, 17, ADC1_BASE };
	static constexpr ADC_PIN PA14_IN18 = { GPIOA_BASE, 14, 18, ADC1_BASE };
#else
	// G07x/G08x/G0Bx/G0Cx, 64+ pin packages
	static constexpr ADC_PIN PC4_IN17  = { GPIOC_BASE,  4, 17, ADC1_BASE };
	static constexpr ADC_PIN PC5_IN18  = { GPIOC_BASE,  5, 18, ADC1_BASE };
#endif
};

struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = {  5U, ADC1_BASE, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = { ADC1_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR2)), RCC_APBENR2_ADCEN, ADC_N_G0_IRQN,
		DMA::RX.ch
	};

};
#undef ADC_N_G0_IRQN
