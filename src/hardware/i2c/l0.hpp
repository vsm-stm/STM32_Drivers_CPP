// STM32L0 I2C v2 instances and channel-specific CSELR routes. Included inside I2C.

#if defined(STM32L010x4) || defined(STM32L011xx) || defined(STM32L021xx)
#define I2C_L0_PINS_021
#elif defined(STM32L010x6) || defined(STM32L031xx) || defined(STM32L041xx)
#define I2C_L0_PINS_031
#elif defined(STM32L010xB) || defined(STM32L071xx) || defined(STM32L072xx) \
	|| defined(STM32L073xx) || defined(STM32L081xx) || defined(STM32L082xx) || defined(STM32L083xx)
#define I2C_L0_PINS_071
#endif

#ifdef I2C1_BASE
struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq TX_DMA1_Channel2 = { DMA1_Channel2_BASE, 6U, I2C1_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Channel3 = { DMA1_Channel3_BASE, 6U, I2C1_BASE, DMA_Sx::DIR::From_Per };
#ifdef I2C_L0_PINS_021
		static constexpr DMA_Sx::DMAReq TX_DMA1_Channel4 = { DMA1_Channel4_BASE, 6U, I2C1_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Channel5 = { DMA1_Channel5_BASE, 6U, I2C1_BASE, DMA_Sx::DIR::From_Per };
#endif
#ifdef DMA1_Channel7_BASE
		static constexpr DMA_Sx::DMAReq TX_DMA1_Channel6 = { DMA1_Channel6_BASE, 6U, I2C1_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Channel7 = { DMA1_Channel7_BASE, 6U, I2C1_BASE, DMA_Sx::DIR::From_Per };
#endif
	};
	static constexpr Instance instance = { I2C1_BASE, RCC_BASE + offsetof(RCC_TypeDef, APB1ENR),
		RCC_APB1ENR_I2C1EN, RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR), RCC_APB1RSTR_I2C1RST,
		RCC_BASE + offsetof(RCC_TypeDef, CCIPR), RCC_CCIPR_I2C1SEL, I2C1_IRQn, I2C1_IRQn,
#ifdef SYSCFG_CFGR2_I2C1_FMP
		SYSCFG_CFGR2_I2C1_FMP
#else
		0U
#endif
	};

	struct SCL {
#ifdef I2C_L0_PINS_021
		static constexpr PIN PA4 = { GPIOA_BASE, 4, 3, I2C1_BASE };
#endif
#if defined(I2C_L0_PINS_021) || defined(I2C_L0_PINS_031)
		static constexpr PIN PA9 = { GPIOA_BASE, 9, 1, I2C1_BASE };
#elif defined(I2C_L0_PINS_071)
		static constexpr PIN PA9 = { GPIOA_BASE, 9, 6, I2C1_BASE };
#endif
		static constexpr PIN PB6 = { GPIOB_BASE, 6, 1, I2C1_BASE };
		static constexpr PIN PB8 = { GPIOB_BASE, 8, 4, I2C1_BASE };
	};
	struct SDA {
#if defined(I2C_L0_PINS_021) || defined(I2C_L0_PINS_031)
		static constexpr PIN PA10 = { GPIOA_BASE, 10, 1, I2C1_BASE };
#elif defined(I2C_L0_PINS_071)
		static constexpr PIN PA10 = { GPIOA_BASE, 10, 6, I2C1_BASE };
#endif
#ifdef I2C_L0_PINS_021
		static constexpr PIN PA13 = { GPIOA_BASE, 13, 3, I2C1_BASE };
#else
		static constexpr PIN PB9  = { GPIOB_BASE,  9, 4, I2C1_BASE };
#endif
		static constexpr PIN PB7  = { GPIOB_BASE,  7, 1, I2C1_BASE };
	};
};
#endif

#ifdef I2C2_BASE
struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq TX_DMA1_Channel4 = { DMA1_Channel4_BASE, 7U, I2C2_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Channel5 = { DMA1_Channel5_BASE, 7U, I2C2_BASE, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = { I2C2_BASE, RCC_BASE + offsetof(RCC_TypeDef, APB1ENR),
		RCC_APB1ENR_I2C2EN, RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR), RCC_APB1RSTR_I2C2RST,
		0U, 0U, I2C2_IRQn, I2C2_IRQn, SYSCFG_CFGR2_I2C2_FMP };

	struct SCL {
		static constexpr PIN PB10 = { GPIOB_BASE, 10, 6, I2C2_BASE };
		static constexpr PIN PB13 = { GPIOB_BASE, 13, 5, I2C2_BASE };
	};
	struct SDA {
		static constexpr PIN PB11 = { GPIOB_BASE, 11, 6, I2C2_BASE };
		static constexpr PIN PB14 = { GPIOB_BASE, 14, 5, I2C2_BASE };
	};
};
#endif

#ifdef I2C3_BASE
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq TX_DMA1_Channel2 = { DMA1_Channel2_BASE, 14U, I2C3_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Channel3 = { DMA1_Channel3_BASE, 14U, I2C3_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX_DMA1_Channel4 = { DMA1_Channel4_BASE, 14U, I2C3_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq RX_DMA1_Channel5 = { DMA1_Channel5_BASE, 14U, I2C3_BASE, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = { I2C3_BASE, RCC_BASE + offsetof(RCC_TypeDef, APB1ENR),
		RCC_APB1ENR_I2C3EN, RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR), RCC_APB1RSTR_I2C3RST,
		RCC_BASE + offsetof(RCC_TypeDef, CCIPR), RCC_CCIPR_I2C3SEL, I2C3_IRQn, I2C3_IRQn,
		SYSCFG_CFGR2_I2C3_FMP };

	struct SCL {
		static constexpr PIN PA8 = { GPIOA_BASE, 8, 7, I2C3_BASE };
#ifdef GPIOC_BASE
		static constexpr PIN PC0 = { GPIOC_BASE, 0, 7, I2C3_BASE };
#endif
	};
	struct SDA {
		static constexpr PIN PB4 = { GPIOB_BASE, 4, 7, I2C3_BASE };
#ifdef GPIOC_BASE
		static constexpr PIN PC1 = { GPIOC_BASE, 1, 7, I2C3_BASE };
		static constexpr PIN PC9 = { GPIOC_BASE, 9, 7, I2C3_BASE };
#endif
	};
};
#endif

#undef I2C_L0_PINS_021
#undef I2C_L0_PINS_031
#undef I2C_L0_PINS_071
