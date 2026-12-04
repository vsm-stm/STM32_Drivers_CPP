// STM32F4 I2C v1 instances. FMPI2C1 is a separate hardware block.

#if defined(STM32F410Cx) || defined(STM32F410Rx) || defined(STM32F410Tx)
#  define I2C_LINE_F410
#endif
#if defined(STM32F411xE)
#  define I2C_LINE_F411
#endif
#if defined(STM32F412Cx) || defined(STM32F412Rx) || defined(STM32F412Vx) || defined(STM32F412Zx)
#  define I2C_LINE_F412
#endif
#if defined(STM32F413xx) || defined(STM32F423xx)
#  define I2C_LINE_F413
#endif
#if defined(STM32F405xx) || defined(STM32F407xx) || defined(STM32F415xx) || defined(STM32F417xx)
#  define I2C_LINE_F417
#endif
#if defined(STM32F427xx) || defined(STM32F429xx) || defined(STM32F437xx) || defined(STM32F439xx)
#  define I2C_LINE_F427
#endif
#if defined(STM32F446xx)
#  define I2C_LINE_F446
#endif
#if defined(STM32F469xx) || defined(STM32F479xx)
#  define I2C_LINE_F469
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
		I2C1_EV_IRQn, I2C1_ER_IRQn };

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
		I2C2_EV_IRQn, I2C2_ER_IRQn };

	struct SCL {
		static constexpr PIN PB10 = { GPIOB_BASE, 10,  4, I2C2_BASE };
#if defined(GPIOF_BASE)
		static constexpr PIN PF1  = { GPIOF_BASE,  1,  4, I2C2_BASE };
#endif
#if (defined(I2C_LINE_F417) || defined(I2C_LINE_F427) || defined(I2C_LINE_F469)) && defined(GPIOH_BASE)
		static constexpr PIN PH4  = { GPIOH_BASE,  4,  4, I2C2_BASE };
#endif
	};
	struct SDA {
#if defined(I2C_LINE_F446)
		static constexpr PIN PB3  = { GPIOB_BASE,  3,  4, I2C2_BASE };
#endif
#if !(defined(I2C_LINE_F417) || defined(I2C_LINE_F427) || defined(I2C_LINE_F446) || defined(I2C_LINE_F469))
		static constexpr PIN PB3  = { GPIOB_BASE,  3,  9, I2C2_BASE };
#endif
#if (defined(I2C_LINE_F410) || defined(I2C_LINE_F411) || defined(I2C_LINE_F412) || defined(I2C_LINE_F413))
		static constexpr PIN PB9  = { GPIOB_BASE,  9,  9, I2C2_BASE };
#endif
		static constexpr PIN PB11 = { GPIOB_BASE, 11,  4, I2C2_BASE };
#if defined(I2C_LINE_F446) && defined(GPIOC_BASE)
		static constexpr PIN PC12 = { GPIOC_BASE, 12,  4, I2C2_BASE };
#endif
#if defined(GPIOF_BASE)
		static constexpr PIN PF0  = { GPIOF_BASE,  0,  4, I2C2_BASE };
#endif
#if (defined(I2C_LINE_F417) || defined(I2C_LINE_F427) || defined(I2C_LINE_F469)) && defined(GPIOH_BASE)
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
	};
	static constexpr Instance instance = { I2C3_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APB1ENR)), RCC_APB1ENR_I2C3EN, (RCC_BASE + offsetof(RCC_TypeDef, APB1RSTR)), RCC_APB1RSTR_I2C3RST,
		I2C3_EV_IRQn, I2C3_ER_IRQn };

	struct SCL {
		static constexpr PIN PA8  = { GPIOA_BASE,  8,  4, I2C3_BASE };
#if (defined(I2C_LINE_F417) || defined(I2C_LINE_F427) || defined(I2C_LINE_F469)) && defined(GPIOH_BASE)
		static constexpr PIN PH7  = { GPIOH_BASE,  7,  4, I2C3_BASE };
#endif
	};
	struct SDA {
#if defined(I2C_LINE_F446)
		static constexpr PIN PB4  = { GPIOB_BASE,  4,  4, I2C3_BASE };
#endif
#if !(defined(I2C_LINE_F417) || defined(I2C_LINE_F427) || defined(I2C_LINE_F446) || defined(I2C_LINE_F469))
		static constexpr PIN PB4  = { GPIOB_BASE,  4,  9, I2C3_BASE };
#endif
#if (defined(I2C_LINE_F411) || defined(I2C_LINE_F412) || defined(I2C_LINE_F413))
		static constexpr PIN PB8  = { GPIOB_BASE,  8,  9, I2C3_BASE };
#endif
#if defined(GPIOC_BASE)
		static constexpr PIN PC9  = { GPIOC_BASE,  9,  4, I2C3_BASE };
#endif
#if (defined(I2C_LINE_F417) || defined(I2C_LINE_F427) || defined(I2C_LINE_F469)) && defined(GPIOH_BASE)
		static constexpr PIN PH8  = { GPIOH_BASE,  8,  4, I2C3_BASE };
#endif
	};
};
#endif

#undef I2C_LINE_F410
#undef I2C_LINE_F411
#undef I2C_LINE_F412
#undef I2C_LINE_F413
#undef I2C_LINE_F417
#undef I2C_LINE_F427
#undef I2C_LINE_F446
#undef I2C_LINE_F469
