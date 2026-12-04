// Device definitions included inside TIM, or constexpr DMA route checks after it.
#if defined(TIM_DMA_DEFS)
inline constexpr TimDmaRoute tim_dma_routes[] = {
#ifdef TIM1_BASE
	{ TIM1_BASE, 0, TIM::_1::DMA::CH1 },
	{ TIM1_BASE, 1, TIM::_1::DMA::CH2 },
	{ TIM1_BASE, 2, TIM::_1::DMA::CH3 },
	{ TIM1_BASE, 3, TIM::_1::DMA::CH4 },
#endif
#ifdef TIM2_BASE
	{ TIM2_BASE, 0, TIM::_2::DMA::CH1 },
	{ TIM2_BASE, 1, TIM::_2::DMA::CH2 },
	{ TIM2_BASE, 2, TIM::_2::DMA::CH3 },
	{ TIM2_BASE, 3, TIM::_2::DMA::CH4 },
#endif
#ifdef TIM3_BASE
	{ TIM3_BASE, 0, TIM::_3::DMA::CH1 },
	{ TIM3_BASE, 1, TIM::_3::DMA::CH2 },
	{ TIM3_BASE, 2, TIM::_3::DMA::CH3 },
	{ TIM3_BASE, 3, TIM::_3::DMA::CH4 },
#endif
#ifdef TIM4_BASE
	{ TIM4_BASE, 0, TIM::_4::DMA::CH1 },
	{ TIM4_BASE, 1, TIM::_4::DMA::CH2 },
	{ TIM4_BASE, 2, TIM::_4::DMA::CH3 },
	{ TIM4_BASE, 3, TIM::_4::DMA::CH4 },
#endif
#ifdef TIM15_BASE
	{ TIM15_BASE, 0, TIM::_15::DMA::CH1 },
	{ TIM15_BASE, 1, TIM::_15::DMA::CH2 },
#endif
#ifdef TIM16_BASE
	{ TIM16_BASE, 0, TIM::_16::DMA::CH1 },
#endif
#ifdef TIM17_BASE
	{ TIM17_BASE, 0, TIM::_17::DMA::CH1 },
#endif
};
#else
#define TIM_INFO(n, bus, up, cc, bdtr, channels, width) \
	{ TIM##n##_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR##bus)), RCC_APBENR##bus##_##TIM##n##EN, \
	  (RCC_BASE + offsetof(RCC_TypeDef, APBRSTR##bus)), RCC_APBRSTR##bus##_##TIM##n##RST, \
	  &System::TIMxAPB1Clock, up, cc, bdtr, channels, n, width }
#if defined(TIM4_BASE)
#define TIM3_VECTOR TIM3_TIM4_IRQn
#else
#define TIM3_VECTOR TIM3_IRQn
#endif
#if defined(LPTIM1_BASE)
#define TIM6_VECTOR TIM6_DAC_LPTIM1_IRQn
#define TIM7_VECTOR TIM7_LPTIM2_IRQn
#else
#define TIM6_VECTOR TIM6_IRQn
#define TIM7_VECTOR TIM7_IRQn
#endif
#if defined(FDCAN1_BASE)
#define TIM16_VECTOR TIM16_FDCAN_IT0_IRQn
#define TIM17_VECTOR TIM17_FDCAN_IT1_IRQn
#else
#define TIM16_VECTOR TIM16_IRQn
#define TIM17_VECTOR TIM17_IRQn
#endif

#if defined(TIM1_BASE)
struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1  = { 20U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2  = { 21U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3  = { 22U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4  = { 23U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TRIG = { 24U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq UP   = { 25U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(1, 2, TIM1_BRK_UP_TRG_COM_IRQn, TIM1_CC_IRQn, true, 4, 0xFFFFu);

	// TIM1 — advanced timer, APBENR2, AF=2 for all G0 pins
	struct CH1 {
		static constexpr TIM_PIN PA8  = { GPIOA_BASE,  8, 2, 0, TIM1_BASE };
	};
	struct CH2 {
		static constexpr TIM_PIN PA9  = { GPIOA_BASE,  9, 2, 1, TIM1_BASE };
		static constexpr TIM_PIN PB3  = { GPIOB_BASE,  3, 1, 1, TIM1_BASE };
	};
	struct CH3 {
		static constexpr TIM_PIN PA10 = { GPIOA_BASE, 10, 2, 2, TIM1_BASE };
	};
	struct CH4 {
		static constexpr TIM_PIN PA11 = { GPIOA_BASE, 11, 2, 3, TIM1_BASE };
	};
};
#endif

#if defined(TIM3_BASE)
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1  = { 32U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2  = { 33U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3  = { 34U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4  = { 35U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TRIG = { 36U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq UP   = { 37U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(3, 1, TIM3_VECTOR, TIM3_VECTOR, false, 4, 0xFFFFu);

	// TIM3 — general-purpose, APBENR1, AF=1 for all G0 pins
	struct CH1 {
		static constexpr TIM_PIN PA6  = { GPIOA_BASE,  6, 1, 0, TIM3_BASE };
		static constexpr TIM_PIN PB4  = { GPIOB_BASE,  4, 1, 0, TIM3_BASE };
		static constexpr TIM_PIN PC6  = { GPIOC_BASE,  6, 0, 0, TIM3_BASE };
	};
	struct CH2 {
		static constexpr TIM_PIN PA7  = { GPIOA_BASE,  7, 1, 1, TIM3_BASE };
		static constexpr TIM_PIN PB5  = { GPIOB_BASE,  5, 1, 1, TIM3_BASE };
		static constexpr TIM_PIN PC7  = { GPIOC_BASE,  7, 0, 1, TIM3_BASE };
	};
	struct CH3 {
		static constexpr TIM_PIN PB0  = { GPIOB_BASE,  0, 1, 2, TIM3_BASE };
		static constexpr TIM_PIN PC8  = { GPIOC_BASE,  8, 0, 2, TIM3_BASE };
	};
	struct CH4 {
		static constexpr TIM_PIN PB1  = { GPIOB_BASE,  1, 1, 3, TIM3_BASE };
		static constexpr TIM_PIN PC9  = { GPIOC_BASE,  9, 0, 3, TIM3_BASE };
	};
};
#endif

#if defined(TIM14_BASE)
struct _14 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(14, 2, TIM14_IRQn, TIM14_IRQn, false, 1, 0xFFFFu);

	// TIM14 — basic, APBENR2, single CH1
	struct CH1 {
		static constexpr TIM_PIN PA4  = { GPIOA_BASE,  4, 4, 0, TIM14_BASE };
		static constexpr TIM_PIN PA7  = { GPIOA_BASE,  7, 4, 0, TIM14_BASE };
		static constexpr TIM_PIN PB1  = { GPIOB_BASE,  1, 0, 0, TIM14_BASE };
	};
};
#endif

#if defined(TIM16_BASE)
struct _16 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 44U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq COM = { 45U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq UP  = { 46U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(16, 2, TIM16_VECTOR, TIM16_VECTOR, true, 1, 0xFFFFu);

	// TIM16 — semi-advanced, APBENR2, single CH1 with BDTR
	struct CH1 {
		static constexpr TIM_PIN PA6  = { GPIOA_BASE,  6, 5, 0, TIM16_BASE };
		static constexpr TIM_PIN PB8  = { GPIOB_BASE,  8, 2, 0, TIM16_BASE };
	};
};
#endif

#if defined(TIM17_BASE)
struct _17 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 47U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq COM = { 48U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq UP  = { 49U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(17, 2, TIM17_VECTOR, TIM17_VECTOR, true, 1, 0xFFFFu);

	// TIM17 — semi-advanced, APBENR2, single CH1 with BDTR
	struct CH1 {
		static constexpr TIM_PIN PA7  = { GPIOA_BASE,  7, 5, 0, TIM17_BASE };
		static constexpr TIM_PIN PB9  = { GPIOB_BASE,  9, 2, 0, TIM17_BASE };
	};
};
#endif

// ---------------------------------------------------------------------------
// STM32F4 / STM32F7
// ---------------------------------------------------------------------------
#ifdef TIM2_BASE
struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 26U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 27U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3 = { 28U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4 = { 29U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(2, 1, TIM2_IRQn, TIM2_IRQn, false, 4, UINT32_MAX);

};
#endif
#ifdef TIM4_BASE
struct _4 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 68U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 69U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH3 = { 70U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH4 = { 71U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(4, 1, TIM3_VECTOR, TIM3_VECTOR, false, 4, 0xFFFFu);

};
#endif
#ifdef TIM6_BASE
struct _6 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(6, 1, TIM6_VECTOR, TIM6_VECTOR, false, 0, 0xFFFFu);

};
#endif
#ifdef TIM7_BASE
struct _7 {
	struct DMA {
	};
	static constexpr Instance instance = TIM_INFO(7, 1, TIM7_VECTOR, TIM7_VECTOR, false, 0, 0xFFFFu);

};
#endif
#ifdef TIM15_BASE
struct _15 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 40U, 0U, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 41U, 0U, DMA_Sx::DIR::From_Per };
	};
	static constexpr Instance instance = TIM_INFO(15, 2, TIM15_IRQn, TIM15_IRQn, true, 2, 0xFFFFu);

};
#endif

#undef TIM3_VECTOR
#undef TIM6_VECTOR
#undef TIM7_VECTOR
#undef TIM16_VECTOR
#undef TIM17_VECTOR
#undef TIM_INFO
#endif
