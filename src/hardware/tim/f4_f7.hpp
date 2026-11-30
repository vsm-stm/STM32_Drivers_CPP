// Device definitions included inside TIM, or constexpr DMA route checks after it.
#if defined(TIM_DMA_DEFS)
inline constexpr TimDmaRoute tim_dma_routes[] = {
#ifdef TIM1_BASE
	{ TIM1_BASE, 0, TIM::_1::DMA::CH1_DMA2_Stream1 },
	{ TIM1_BASE, 0, TIM::_1::DMA::CH1_DMA2_Stream3 },
	{ TIM1_BASE, 1, TIM::_1::DMA::CH2_DMA2_Stream2 },
	{ TIM1_BASE, 2, TIM::_1::DMA::CH3_DMA2_Stream6 },
	{ TIM1_BASE, 3, TIM::_1::DMA::CH4_DMA2_Stream4 },
#endif
#ifdef TIM2_BASE
	{ TIM2_BASE, 0, TIM::_2::DMA::CH1_DMA1_Stream5 },
	{ TIM2_BASE, 1, TIM::_2::DMA::CH2_DMA1_Stream6 },
	{ TIM2_BASE, 2, TIM::_2::DMA::CH3_DMA1_Stream1 },
	{ TIM2_BASE, 3, TIM::_2::DMA::CH4_DMA1_Stream7 },
#endif
#ifdef TIM3_BASE
	{ TIM3_BASE, 0, TIM::_3::DMA::CH1_DMA1_Stream4 },
	{ TIM3_BASE, 1, TIM::_3::DMA::CH2_DMA1_Stream5 },
	{ TIM3_BASE, 2, TIM::_3::DMA::CH3_DMA1_Stream7 },
	{ TIM3_BASE, 3, TIM::_3::DMA::CH4_DMA1_Stream2 },
#endif
#ifdef TIM4_BASE
	{ TIM4_BASE, 0, TIM::_4::DMA::CH1_DMA1_Stream0 },
	{ TIM4_BASE, 1, TIM::_4::DMA::CH2_DMA1_Stream3 },
	{ TIM4_BASE, 2, TIM::_4::DMA::CH3_DMA1_Stream7 },
#endif
#ifdef TIM5_BASE
	{ TIM5_BASE, 0, TIM::_5::DMA::CH1_DMA1_Stream2 },
	{ TIM5_BASE, 1, TIM::_5::DMA::CH2_DMA1_Stream4 },
	{ TIM5_BASE, 2, TIM::_5::DMA::CH3_DMA1_Stream0 },
	{ TIM5_BASE, 3, TIM::_5::DMA::CH4_DMA1_Stream1 },
	{ TIM5_BASE, 3, TIM::_5::DMA::CH4_DMA1_Stream3 },
#endif
#ifdef TIM8_BASE
	{ TIM8_BASE, 0, TIM::_8::DMA::CH1_DMA2_Stream2 },
	{ TIM8_BASE, 1, TIM::_8::DMA::CH2_DMA2_Stream3 },
	{ TIM8_BASE, 2, TIM::_8::DMA::CH3_DMA2_Stream4 },
	{ TIM8_BASE, 3, TIM::_8::DMA::CH4_DMA2_Stream7 },
#endif
};
#else
#define TIM_INFO(n, bus, up, cc, bdtr, channels, width) \
	{ TIM##n##_BASE, (RCC_BASE + offsetof(RCC_TypeDef, bus##ENR)), RCC_##bus##ENR_##TIM##n##EN, \
	  (RCC_BASE + offsetof(RCC_TypeDef, bus##RSTR)), RCC_##bus##RSTR_##TIM##n##RST, \
	  &System::TIMx##bus##Clock, up, cc, bdtr, channels, n, width }
#if defined(TIM10_BASE)
#define TIM1_UP_VECTOR TIM1_UP_TIM10_IRQn
#else
#define TIM1_UP_VECTOR TIM1_UP_IRQn
#endif
#if defined(DAC_BASE) || defined(DAC1_BASE)
#define TIM6_VECTOR TIM6_DAC_IRQn
#else
#define TIM6_VECTOR TIM6_IRQn
#endif

#if defined(TIM1_BASE)
struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1_DMA2_Stream1 = { DMA2_Stream1_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH1_DMA2_Stream3 = { DMA2_Stream3_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2_DMA2_Stream2 = { DMA2_Stream2_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3_DMA2_Stream6 = { DMA2_Stream6_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4_DMA2_Stream4 = { DMA2_Stream4_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(1, APB2, TIM1_UP_VECTOR, TIM1_CC_IRQn, true, 4, 0xFFFFu);

	struct CH1 {
		static constexpr TIM_PIN PA8  = { GPIOA_BASE,  8, 1, 0, TIM1_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE9  = { GPIOE_BASE,  9, 1, 0, TIM1_BASE };
#endif
	};
	struct CH2 {
		static constexpr TIM_PIN PA9  = { GPIOA_BASE,  9, 1, 1, TIM1_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE11 = { GPIOE_BASE, 11, 1, 1, TIM1_BASE };
#endif
	};
	struct CH3 {
		static constexpr TIM_PIN PA10 = { GPIOA_BASE, 10, 1, 2, TIM1_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE13 = { GPIOE_BASE, 13, 1, 2, TIM1_BASE };
#endif
	};
	struct CH4 {
		static constexpr TIM_PIN PA11 = { GPIOA_BASE, 11, 1, 3, TIM1_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE14 = { GPIOE_BASE, 14, 1, 3, TIM1_BASE };
#endif
	};
};
#endif

#if defined(TIM2_BASE)
struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1_DMA1_Stream5 = { DMA1_Stream5_BASE, 3U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2_DMA1_Stream6 = { DMA1_Stream6_BASE, 3U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3_DMA1_Stream1 = { DMA1_Stream1_BASE, 3U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4_DMA1_Stream7 = { DMA1_Stream7_BASE, 3U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(2, APB1, TIM2_IRQn, TIM2_IRQn, false, 4, UINT32_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA0  = { GPIOA_BASE,  0, 1, 0, TIM2_BASE };
		static constexpr TIM_PIN PA5  = { GPIOA_BASE,  5, 1, 0, TIM2_BASE };
		static constexpr TIM_PIN PA15 = { GPIOA_BASE, 15, 1, 0, TIM2_BASE };
	};
	struct CH2 {
		static constexpr TIM_PIN PA1  = { GPIOA_BASE,  1, 1, 1, TIM2_BASE };
		static constexpr TIM_PIN PB3  = { GPIOB_BASE,  3, 1, 1, TIM2_BASE };
	};
	struct CH3 {
		static constexpr TIM_PIN PA2  = { GPIOA_BASE,  2, 1, 2, TIM2_BASE };
		static constexpr TIM_PIN PB10 = { GPIOB_BASE, 10, 1, 2, TIM2_BASE };
	};
	struct CH4 {
		static constexpr TIM_PIN PA3  = { GPIOA_BASE,  3, 1, 3, TIM2_BASE };
		static constexpr TIM_PIN PB11 = { GPIOB_BASE, 11, 1, 3, TIM2_BASE };
	};
};
#endif

#if defined(TIM3_BASE)
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1_DMA1_Stream4 = { DMA1_Stream4_BASE, 5U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2_DMA1_Stream5 = { DMA1_Stream5_BASE, 5U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3_DMA1_Stream7 = { DMA1_Stream7_BASE, 5U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4_DMA1_Stream2 = { DMA1_Stream2_BASE, 5U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(3, APB1, TIM3_IRQn, TIM3_IRQn, false, 4, 0xFFFFu);

	struct CH1 {
		static constexpr TIM_PIN PA6  = { GPIOA_BASE,  6, 2, 0, TIM3_BASE };
		static constexpr TIM_PIN PB4  = { GPIOB_BASE,  4, 2, 0, TIM3_BASE };
		static constexpr TIM_PIN PC6  = { GPIOC_BASE,  6, 2, 0, TIM3_BASE };
	};
	struct CH2 {
		static constexpr TIM_PIN PA7  = { GPIOA_BASE,  7, 2, 1, TIM3_BASE };
		static constexpr TIM_PIN PB5  = { GPIOB_BASE,  5, 2, 1, TIM3_BASE };
		static constexpr TIM_PIN PC7  = { GPIOC_BASE,  7, 2, 1, TIM3_BASE };
	};
	struct CH3 {
		static constexpr TIM_PIN PB0  = { GPIOB_BASE,  0, 2, 2, TIM3_BASE };
		static constexpr TIM_PIN PC8  = { GPIOC_BASE,  8, 2, 2, TIM3_BASE };
	};
	struct CH4 {
		static constexpr TIM_PIN PB1  = { GPIOB_BASE,  1, 2, 3, TIM3_BASE };
		static constexpr TIM_PIN PC9  = { GPIOC_BASE,  9, 2, 3, TIM3_BASE };
	};
};
#endif

#if defined(TIM4_BASE)
struct _4 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1_DMA1_Stream0 = { DMA1_Stream0_BASE, 2U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2_DMA1_Stream3 = { DMA1_Stream3_BASE, 2U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3_DMA1_Stream7 = { DMA1_Stream7_BASE, 2U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(4, APB1, TIM4_IRQn, TIM4_IRQn, false, 4, 0xFFFFu);

	struct CH1 {
		static constexpr TIM_PIN PB6  = { GPIOB_BASE,  6, 2, 0, TIM4_BASE };
#if defined(GPIOD_BASE)
		static constexpr TIM_PIN PD12 = { GPIOD_BASE, 12, 2, 0, TIM4_BASE };
#endif
	};
	struct CH2 {
		static constexpr TIM_PIN PB7  = { GPIOB_BASE,  7, 2, 1, TIM4_BASE };
#if defined(GPIOD_BASE)
		static constexpr TIM_PIN PD13 = { GPIOD_BASE, 13, 2, 1, TIM4_BASE };
#endif
	};
	struct CH3 {
		static constexpr TIM_PIN PB8  = { GPIOB_BASE,  8, 2, 2, TIM4_BASE };
#if defined(GPIOD_BASE)
		static constexpr TIM_PIN PD14 = { GPIOD_BASE, 14, 2, 2, TIM4_BASE };
#endif
	};
	struct CH4 {
		static constexpr TIM_PIN PB9  = { GPIOB_BASE,  9, 2, 3, TIM4_BASE };
#if defined(GPIOD_BASE)
		static constexpr TIM_PIN PD15 = { GPIOD_BASE, 15, 2, 3, TIM4_BASE };
#endif
	};
};
#endif

// Existing AF routes are retained. Select a pin bonded out in the chosen package.
#if defined(TIM5_BASE)
struct _5 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1_DMA1_Stream2 = { DMA1_Stream2_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2_DMA1_Stream4 = { DMA1_Stream4_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3_DMA1_Stream0 = { DMA1_Stream0_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4_DMA1_Stream1 = { DMA1_Stream1_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4_DMA1_Stream3 = { DMA1_Stream3_BASE, 6U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(5, APB1, TIM5_IRQn, TIM5_IRQn, false, 4, UINT32_MAX);

	// TIM5 — general-purpose, 32-bit ARR, AF2. PA0-PA3 are shared with TIM2
	// (AF1) on the same pins. Also available on PH10-12/PI0-3 on 176-pin
	// packages; omitted here since those ports aren't fully bonded out on
	// smaller packages (e.g. LQFP144 such as STM32F429ZI).
	struct CH1 {
		static constexpr TIM_PIN PA0  = { GPIOA_BASE,  0, 2, 0, TIM5_BASE };
	};
	struct CH2 {
		static constexpr TIM_PIN PA1  = { GPIOA_BASE,  1, 2, 1, TIM5_BASE };
	};
	struct CH3 {
		static constexpr TIM_PIN PA2  = { GPIOA_BASE,  2, 2, 2, TIM5_BASE };
	};
	struct CH4 {
		static constexpr TIM_PIN PA3  = { GPIOA_BASE,  3, 2, 3, TIM5_BASE };
	};
};
#endif

#if defined(TIM9_BASE)
struct _9 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(9, APB2, TIM1_BRK_TIM9_IRQn, TIM1_BRK_TIM9_IRQn, false, 2, 0xFFFFu);

	// TIM9 — general-purpose, 2 channels, AF3.
	struct CH1 {
		static constexpr TIM_PIN PA2  = { GPIOA_BASE,  2, 3, 0, TIM9_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE5  = { GPIOE_BASE,  5, 3, 0, TIM9_BASE };
#endif
	};
	struct CH2 {
		static constexpr TIM_PIN PA3  = { GPIOA_BASE,  3, 3, 1, TIM9_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE6  = { GPIOE_BASE,  6, 3, 1, TIM9_BASE };
#endif
	};
};
#endif

#if defined(TIM10_BASE)
struct _10 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(10, APB2, TIM1_UP_TIM10_IRQn, TIM1_UP_TIM10_IRQn, false, 1, 0xFFFFu);

	// TIM10 — general-purpose, single channel, AF3.
	struct CH1 {
		static constexpr TIM_PIN PB8  = { GPIOB_BASE,  8, 3, 0, TIM10_BASE };
#if defined(GPIOF_BASE)
		static constexpr TIM_PIN PF6  = { GPIOF_BASE,  6, 3, 0, TIM10_BASE };
#endif
	};
};
#endif

#if defined(TIM11_BASE)
struct _11 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(11, APB2, TIM1_TRG_COM_TIM11_IRQn, TIM1_TRG_COM_TIM11_IRQn, false, 1, 0xFFFFu);

	// TIM11 — general-purpose, single channel, AF3.
	struct CH1 {
		static constexpr TIM_PIN PB9  = { GPIOB_BASE,  9, 3, 0, TIM11_BASE };
#if defined(GPIOF_BASE)
		static constexpr TIM_PIN PF7  = { GPIOF_BASE,  7, 3, 0, TIM11_BASE };
#endif
	};
};
#endif

#if defined(TIM12_BASE)
struct _12 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(12, APB1, TIM8_BRK_TIM12_IRQn, TIM8_BRK_TIM12_IRQn, false, 2, 0xFFFFu);

	// TIM12 — general-purpose, 2 channels, AF9.
	struct CH1 {
		static constexpr TIM_PIN PB14 = { GPIOB_BASE, 14, 9, 0, TIM12_BASE };
#if defined(GPIOH_BASE)
		static constexpr TIM_PIN PH6  = { GPIOH_BASE,  6, 9, 0, TIM12_BASE };
#endif
	};
	struct CH2 {
		static constexpr TIM_PIN PB15 = { GPIOB_BASE, 15, 9, 1, TIM12_BASE };
#if defined(GPIOH_BASE)
		static constexpr TIM_PIN PH9  = { GPIOH_BASE,  9, 9, 1, TIM12_BASE };
#endif
	};
};
#endif

#if defined(TIM13_BASE)
struct _13 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(13, APB1, TIM8_UP_TIM13_IRQn, TIM8_UP_TIM13_IRQn, false, 1, 0xFFFFu);

	// TIM13 — general-purpose, single channel, AF9.
	struct CH1 {
		static constexpr TIM_PIN PA6  = { GPIOA_BASE,  6, 9, 0, TIM13_BASE };
#if defined(GPIOF_BASE)
		static constexpr TIM_PIN PF8  = { GPIOF_BASE,  8, 9, 0, TIM13_BASE };
#endif
	};
};
#endif

#if defined(TIM14_BASE)
struct _14 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(14, APB1, TIM8_TRG_COM_TIM14_IRQn, TIM8_TRG_COM_TIM14_IRQn, false, 1, 0xFFFFu);

	// TIM14 — general-purpose, single channel, AF9.
	struct CH1 {
		static constexpr TIM_PIN PA7  = { GPIOA_BASE,  7, 9, 0, TIM14_BASE };
#if defined(GPIOF_BASE)
		static constexpr TIM_PIN PF9  = { GPIOF_BASE,  9, 9, 0, TIM14_BASE };
#endif
	};
};
#endif

#if defined(TIM8_BASE)
struct _8 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1_DMA2_Stream2 = { DMA2_Stream2_BASE, 7U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2_DMA2_Stream3 = { DMA2_Stream3_BASE, 7U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3_DMA2_Stream4 = { DMA2_Stream4_BASE, 7U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4_DMA2_Stream7 = { DMA2_Stream7_BASE, 7U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(8, APB2, TIM8_UP_TIM13_IRQn, TIM8_CC_IRQn, true, 4, 0xFFFFu);

	struct CH1 {
		static constexpr TIM_PIN PC6  = { GPIOC_BASE,  6, 3, 0, TIM8_BASE };
	};
	struct CH2 {
		static constexpr TIM_PIN PC7  = { GPIOC_BASE,  7, 3, 1, TIM8_BASE };
	};
	struct CH3 {
		static constexpr TIM_PIN PC8  = { GPIOC_BASE,  8, 3, 2, TIM8_BASE };
	};
	struct CH4 {
		static constexpr TIM_PIN PC9  = { GPIOC_BASE,  9, 3, 3, TIM8_BASE };
	};
};
#endif

#ifdef TIM6_BASE
struct _6 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(6, APB1, TIM6_VECTOR, TIM6_VECTOR, false, 0, 0xFFFFu);

};
#endif
#ifdef TIM7_BASE
struct _7 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(7, APB1, TIM7_IRQn, TIM7_IRQn, false, 0, 0xFFFFu);

};
#endif

#undef TIM1_UP_VECTOR
#undef TIM6_VECTOR
#undef TIM_INFO
#endif
