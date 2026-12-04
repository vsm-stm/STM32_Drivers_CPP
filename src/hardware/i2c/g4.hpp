// STM32G4 I2C v2 pins and DMAMUX requests (RM0440). Included inside I2C.

#if defined(GPIOG_BASE) && (defined(STM32G414xx) || defined(STM32G471xx) || defined(STM32G473xx) \
	|| defined(STM32G474xx) || defined(STM32G483xx) || defined(STM32G484xx))
#define I2C_G4_PORT_G
#endif

#ifdef I2C1_BASE
struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 16U, I2C1_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 17U, I2C1_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C1_BASE, RCC_BASE + offsetof(RCC_TypeDef, APB1ENR1),
		RCC_APB1ENR1_I2C1EN, RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR1), RCC_APB1RSTR1_I2C1RST,
		RCC_BASE + offsetof(RCC_TypeDef, CCIPR), RCC_CCIPR_I2C1SEL, I2C1_EV_IRQn, I2C1_ER_IRQn,
		SYSCFG_CFGR1_I2C1_FMP, DMA::TX.ch, DMA::RX.ch };

	struct SCL {
		static constexpr PIN PA13 = { GPIOA_BASE, 13, 4, I2C1_BASE };
		static constexpr PIN PA15 = { GPIOA_BASE, 15, 4, I2C1_BASE };
		static constexpr PIN PB8  = { GPIOB_BASE,  8, 4, I2C1_BASE };
	};
	struct SDA {
		static constexpr PIN PA14 = { GPIOA_BASE, 14, 4, I2C1_BASE };
		static constexpr PIN PB7  = { GPIOB_BASE,  7, 4, I2C1_BASE };
		static constexpr PIN PB9  = { GPIOB_BASE,  9, 4, I2C1_BASE };
	};
};
#endif

#ifdef I2C2_BASE
struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 18U, I2C2_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 19U, I2C2_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C2_BASE, RCC_BASE + offsetof(RCC_TypeDef, APB1ENR1),
		RCC_APB1ENR1_I2C2EN, RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR1), RCC_APB1RSTR1_I2C2RST,
		RCC_BASE + offsetof(RCC_TypeDef, CCIPR), RCC_CCIPR_I2C2SEL, I2C2_EV_IRQn, I2C2_ER_IRQn,
		SYSCFG_CFGR1_I2C2_FMP, DMA::TX.ch, DMA::RX.ch };

	struct SCL {
		static constexpr PIN PA9 = { GPIOA_BASE, 9, 4, I2C2_BASE };
#ifdef GPIOC_BASE
		static constexpr PIN PC4 = { GPIOC_BASE, 4, 4, I2C2_BASE };
#endif
#ifdef I2C_G4_PORT_G
		static constexpr PIN PF6 = { GPIOF_BASE, 6, 4, I2C2_BASE };
#endif
	};
	struct SDA {
		static constexpr PIN PA8 = { GPIOA_BASE, 8, 4, I2C2_BASE };
#ifdef GPIOF_BASE
		static constexpr PIN PF0 = { GPIOF_BASE, 0, 4, I2C2_BASE };
#endif
	};
};
#endif

#ifdef I2C3_BASE
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 20U, I2C3_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 21U, I2C3_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C3_BASE, RCC_BASE + offsetof(RCC_TypeDef, APB1ENR1),
		RCC_APB1ENR1_I2C3EN, RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR1), RCC_APB1RSTR1_I2C3RST,
		RCC_BASE + offsetof(RCC_TypeDef, CCIPR), RCC_CCIPR_I2C3SEL, I2C3_EV_IRQn, I2C3_ER_IRQn,
		SYSCFG_CFGR1_I2C3_FMP, DMA::TX.ch, DMA::RX.ch };

	struct SCL {
		static constexpr PIN PA8 = { GPIOA_BASE, 8, 2, I2C3_BASE };
#ifdef GPIOC_BASE
		static constexpr PIN PC8 = { GPIOC_BASE, 8, 8, I2C3_BASE };
#endif
#ifdef I2C_G4_PORT_G
		static constexpr PIN PF3 = { GPIOF_BASE, 3, 4, I2C3_BASE };
		static constexpr PIN PG7 = { GPIOG_BASE, 7, 4, I2C3_BASE };
#endif
	};
	struct SDA {
		static constexpr PIN PB5 = { GPIOB_BASE, 5, 8, I2C3_BASE };
#ifdef GPIOC_BASE
		static constexpr PIN PC9  = { GPIOC_BASE,  9, 8, I2C3_BASE };
		static constexpr PIN PC11 = { GPIOC_BASE, 11, 8, I2C3_BASE };
#endif
#ifdef I2C_G4_PORT_G
		static constexpr PIN PF4 = { GPIOF_BASE, 4, 4, I2C3_BASE };
		static constexpr PIN PG8 = { GPIOG_BASE, 8, 4, I2C3_BASE };
#endif
	};
};
#endif

#ifdef I2C4_BASE
struct _4 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 22U, I2C4_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 23U, I2C4_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C4_BASE, RCC_BASE + offsetof(RCC_TypeDef, APB1ENR2),
		RCC_APB1ENR2_I2C4EN, RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR2), RCC_APB1RSTR2_I2C4RST,
		RCC_BASE + offsetof(RCC_TypeDef, CCIPR2), RCC_CCIPR2_I2C4SEL, I2C4_EV_IRQn, I2C4_ER_IRQn,
		SYSCFG_CFGR1_I2C4_FMP, DMA::TX.ch, DMA::RX.ch };

	struct SCL {
		static constexpr PIN PA13 = { GPIOA_BASE, 13, 3, I2C4_BASE };
		static constexpr PIN PC6  = { GPIOC_BASE,  6, 8, I2C4_BASE };
		static constexpr PIN PF14 = { GPIOF_BASE, 14, 4, I2C4_BASE };
#ifdef I2C_G4_PORT_G
		static constexpr PIN PG3  = { GPIOG_BASE,  3, 4, I2C4_BASE };
#endif
	};
	struct SDA {
		static constexpr PIN PB7  = { GPIOB_BASE,  7, 3, I2C4_BASE };
		static constexpr PIN PC7  = { GPIOC_BASE,  7, 8, I2C4_BASE };
		static constexpr PIN PF15 = { GPIOF_BASE, 15, 4, I2C4_BASE };
#ifdef I2C_G4_PORT_G
		static constexpr PIN PG4  = { GPIOG_BASE,  4, 4, I2C4_BASE };
#endif
	};
};
#endif

#undef I2C_G4_PORT_G
