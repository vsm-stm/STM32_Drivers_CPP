// STM32F7 I2C v2 instances and DMA stream selections. Included inside I2C.

#if defined(STM32F745xx) || defined(STM32F746xx) || defined(STM32F750xx) || defined(STM32F756xx)
#  define I2C_LINE_F746
#endif

#if defined(I2C1_BASE)
struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX_DMA1_Stream0 = { DMA1_Stream0_BASE, 1U, I2C1_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Stream5 = { DMA1_Stream5_BASE, 1U, I2C1_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX_DMA1_Stream6 = { DMA1_Stream6_BASE, 1U, I2C1_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq TX_DMA1_Stream7 = { DMA1_Stream7_BASE, 1U, I2C1_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C1_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APB1ENR)), RCC_APB1ENR_I2C1EN, (RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR)), RCC_APB1RSTR_I2C1RST,
	  (RCC_BASE + offsetof(RCC_TypeDef, DCKCFGR2)), RCC_DCKCFGR2_I2C1SEL, I2C1_EV_IRQn, I2C1_ER_IRQn,
	  SYSCFG_PMC_I2C1_FMP };

	struct SCL {
		static constexpr PIN PB6  = { GPIOB_BASE,  6,  4, I2C1_BASE };
		static constexpr PIN PB8  = { GPIOB_BASE,  8,  4, I2C1_BASE };
	};
	struct SDA {
		static constexpr PIN PB7  = { GPIOB_BASE,  7,  4, I2C1_BASE };
		static constexpr PIN PB9  = { GPIOB_BASE,  9,  4, I2C1_BASE };
	};
};
#endif

#if defined(I2C2_BASE)
struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX_DMA1_Stream2 = { DMA1_Stream2_BASE, 7U, I2C2_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Stream3 = { DMA1_Stream3_BASE, 7U, I2C2_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX_DMA1_Stream7 = { DMA1_Stream7_BASE, 7U, I2C2_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C2_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APB1ENR)), RCC_APB1ENR_I2C2EN, (RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR)), RCC_APB1RSTR_I2C2RST,
	  (RCC_BASE + offsetof(RCC_TypeDef, DCKCFGR2)), RCC_DCKCFGR2_I2C2SEL, I2C2_EV_IRQn, I2C2_ER_IRQn,
	  SYSCFG_PMC_I2C2_FMP };

	struct SCL {
		static constexpr PIN PB10 = { GPIOB_BASE, 10,  4, I2C2_BASE };
#if defined(GPIOF_BASE)
		static constexpr PIN PF1  = { GPIOF_BASE,  1,  4, I2C2_BASE };
#endif
#if defined(GPIOH_BASE)
		static constexpr PIN PH4  = { GPIOH_BASE,  4,  4, I2C2_BASE };
#endif
	};
	struct SDA {
		static constexpr PIN PB11 = { GPIOB_BASE, 11,  4, I2C2_BASE };
#if defined(GPIOF_BASE)
		static constexpr PIN PF0  = { GPIOF_BASE,  0,  4, I2C2_BASE };
#endif
#if defined(GPIOH_BASE)
		static constexpr PIN PH5  = { GPIOH_BASE,  5,  4, I2C2_BASE };
#endif
	};
};
#endif

#if defined(I2C3_BASE)
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX_DMA1_Stream2 = { DMA1_Stream2_BASE, 3U, I2C3_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX_DMA1_Stream4 = { DMA1_Stream4_BASE, 3U, I2C3_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Stream1 = { DMA1_Stream1_BASE, 1U, I2C3_BASE, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = { I2C3_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APB1ENR)), RCC_APB1ENR_I2C3EN, (RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR)), RCC_APB1RSTR_I2C3RST,
	  (RCC_BASE + offsetof(RCC_TypeDef, DCKCFGR2)), RCC_DCKCFGR2_I2C3SEL, I2C3_EV_IRQn, I2C3_ER_IRQn,
	  SYSCFG_PMC_I2C3_FMP };

	struct SCL {
		static constexpr PIN PA8  = { GPIOA_BASE,  8,  4, I2C3_BASE };
#if defined(GPIOH_BASE)
		static constexpr PIN PH7  = { GPIOH_BASE,  7,  4, I2C3_BASE };
#endif
	};
	struct SDA {
#if defined(GPIOC_BASE)
		static constexpr PIN PC9  = { GPIOC_BASE,  9,  4, I2C3_BASE };
#endif
#if defined(GPIOH_BASE)
		static constexpr PIN PH8  = { GPIOH_BASE,  8,  4, I2C3_BASE };
#endif
	};
};
#endif

#if defined(I2C4_BASE)
struct _4 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX_DMA1_Stream2 = { DMA1_Stream2_BASE, 2U, I2C4_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX_DMA1_Stream5 = { DMA1_Stream5_BASE, 2U, I2C4_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C4_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APB1ENR)), RCC_APB1ENR_I2C4EN, (RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR)), RCC_APB1RSTR_I2C4RST,
	  (RCC_BASE + offsetof(RCC_TypeDef, DCKCFGR2)), RCC_DCKCFGR2_I2C4SEL, I2C4_EV_IRQn, I2C4_ER_IRQn,
	  SYSCFG_PMC_I2C4_FMP };

	struct SCL {
#if !defined(I2C_LINE_F746)
		static constexpr PIN PB6  = { GPIOB_BASE,  6, 11, I2C4_BASE };
#endif
#if !defined(I2C_LINE_F746)
		static constexpr PIN PB8  = { GPIOB_BASE,  8,  1, I2C4_BASE };
#endif
#if defined(GPIOD_BASE)
		static constexpr PIN PD12 = { GPIOD_BASE, 12,  4, I2C4_BASE };
#endif
#if defined(GPIOF_BASE)
		static constexpr PIN PF14 = { GPIOF_BASE, 14,  4, I2C4_BASE };
#endif
#if defined(GPIOH_BASE)
		static constexpr PIN PH11 = { GPIOH_BASE, 11,  4, I2C4_BASE };
#endif
	};
	struct SDA {
#if !defined(I2C_LINE_F746)
		static constexpr PIN PB7  = { GPIOB_BASE,  7, 11, I2C4_BASE };
#endif
#if !defined(I2C_LINE_F746)
		static constexpr PIN PB9  = { GPIOB_BASE,  9,  1, I2C4_BASE };
#endif
#if defined(GPIOD_BASE)
		static constexpr PIN PD13 = { GPIOD_BASE, 13,  4, I2C4_BASE };
#endif
#if defined(GPIOF_BASE)
		static constexpr PIN PF15 = { GPIOF_BASE, 15,  4, I2C4_BASE };
#endif
#if defined(GPIOH_BASE)
		static constexpr PIN PH12 = { GPIOH_BASE, 12,  4, I2C4_BASE };
#endif
	};
};
#endif

#undef I2C_LINE_F746
