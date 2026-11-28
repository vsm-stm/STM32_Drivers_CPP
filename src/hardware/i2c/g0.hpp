// STM32G0 I2C pins, vectors and DMAMUX requests. Included inside I2C.

#if defined(I2C3_BASE)
#  define I2C2_IRQ_LINE I2C2_3_IRQn     // G0B0/G0B1/G0C1: I2C2 and I2C3 share one line
#else
#  define I2C2_IRQ_LINE I2C2_IRQn
#endif
#if defined(RCC_CCIPR_I2C2SEL)
#  define I2C2_KSEL RCC_CCIPR_I2C2SEL
#else
#  define I2C2_KSEL 0u                  // I2C2 always clocked from PCLK
#endif

#if defined(STM32G0B0xx) || defined(STM32G0B1xx) || defined(STM32G0C1xx)
#  define I2C_LINE_G0Bx
#endif

#if defined(I2C1_BASE)
struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 10U, I2C1_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 11U, I2C1_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C1_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_I2C1EN, (RCC_BASE + offsetof(RCC_TypeDef, APBRSTR1)), RCC_APBRSTR1_I2C1RST,
	  (RCC_BASE + offsetof(RCC_TypeDef, CCIPR)), RCC_CCIPR_I2C1SEL, I2C1_IRQn, I2C1_IRQn,
	  SYSCFG_CFGR1_I2C1_FMP,
		DMA::TX.ch, DMA::RX.ch
	};

	struct SCL {
		static constexpr PIN PA9  = { GPIOA_BASE,  9,  6, I2C1_BASE };
		static constexpr PIN PB6  = { GPIOB_BASE,  6,  6, I2C1_BASE };
		static constexpr PIN PB8  = { GPIOB_BASE,  8,  6, I2C1_BASE };
	};
	struct SDA {
		static constexpr PIN PA10 = { GPIOA_BASE, 10,  6, I2C1_BASE };
		static constexpr PIN PB7  = { GPIOB_BASE,  7,  6, I2C1_BASE };
		static constexpr PIN PB9  = { GPIOB_BASE,  9,  6, I2C1_BASE };
	};
};
#endif

#if defined(I2C2_BASE)
struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 12U, I2C2_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 13U, I2C2_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C2_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_I2C2EN, (RCC_BASE + offsetof(RCC_TypeDef, APBRSTR1)), RCC_APBRSTR1_I2C2RST,
	  (RCC_BASE + offsetof(RCC_TypeDef, CCIPR)), I2C2_KSEL, I2C2_IRQ_LINE, I2C2_IRQ_LINE,
	  SYSCFG_CFGR1_I2C2_FMP,
		DMA::TX.ch, DMA::RX.ch
	};

	struct SCL {
#if defined(I2C_LINE_G0Bx)
		static constexpr PIN PA7  = { GPIOA_BASE,  7,  8, I2C2_BASE };
#endif
#if defined(I2C_LINE_G0Bx)
		static constexpr PIN PA9  = { GPIOA_BASE,  9,  8, I2C2_BASE };
#endif
		static constexpr PIN PA11 = { GPIOA_BASE, 11,  6, I2C2_BASE };
#if defined(I2C_LINE_G0Bx)
		static constexpr PIN PB3  = { GPIOB_BASE,  3,  8, I2C2_BASE };
#endif
		static constexpr PIN PB10 = { GPIOB_BASE, 10,  6, I2C2_BASE };
		static constexpr PIN PB13 = { GPIOB_BASE, 13,  6, I2C2_BASE };
	};
	struct SDA {
#if defined(I2C_LINE_G0Bx)
		static constexpr PIN PA6  = { GPIOA_BASE,  6,  8, I2C2_BASE };
#endif
#if defined(I2C_LINE_G0Bx)
		static constexpr PIN PA10 = { GPIOA_BASE, 10,  8, I2C2_BASE };
#endif
		static constexpr PIN PA12 = { GPIOA_BASE, 12,  6, I2C2_BASE };
#if defined(I2C_LINE_G0Bx)
		static constexpr PIN PB4  = { GPIOB_BASE,  4,  8, I2C2_BASE };
#endif
		static constexpr PIN PB11 = { GPIOB_BASE, 11,  6, I2C2_BASE };
		static constexpr PIN PB14 = { GPIOB_BASE, 14,  6, I2C2_BASE };
	};
};
#endif

#if defined(I2C3_BASE)
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 62U, I2C3_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 63U, I2C3_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { I2C3_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_I2C3EN, (RCC_BASE + offsetof(RCC_TypeDef, APBRSTR1)), RCC_APBRSTR1_I2C3RST,
	  (RCC_BASE + offsetof(RCC_TypeDef, CCIPR)), 0u, I2C2_3_IRQn, I2C2_3_IRQn,
	  SYSCFG_CFGR1_I2C3_FMP,
		DMA::TX.ch, DMA::RX.ch
	};

	struct SCL {
		static constexpr PIN PA7  = { GPIOA_BASE,  7,  9, I2C3_BASE };
		static constexpr PIN PB3  = { GPIOB_BASE,  3,  6, I2C3_BASE };
#if defined(GPIOC_BASE)
		static constexpr PIN PC0  = { GPIOC_BASE,  0,  6, I2C3_BASE };
#endif
	};
	struct SDA {
		static constexpr PIN PA6  = { GPIOA_BASE,  6,  9, I2C3_BASE };
		static constexpr PIN PB4  = { GPIOB_BASE,  4,  6, I2C3_BASE };
#if defined(GPIOC_BASE)
		static constexpr PIN PC1  = { GPIOC_BASE,  1,  6, I2C3_BASE };
#endif
	};
};
#endif

#undef I2C_LINE_G0Bx
#undef I2C2_IRQ_LINE
#undef I2C2_KSEL
