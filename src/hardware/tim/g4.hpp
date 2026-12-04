// STM32G4 ordinary timers. GPIO alternate functions follow the STM32CubeMX pin data.
#if defined(TIM_DMA_DEFS)
inline constexpr TimDmaRoute tim_dma_routes[] = {
#if defined(TIM1_BASE)
	{ TIM1_BASE, 0, TIM::_1::DMA::CH1 },
	{ TIM1_BASE, 1, TIM::_1::DMA::CH2 },
	{ TIM1_BASE, 2, TIM::_1::DMA::CH3 },
	{ TIM1_BASE, 3, TIM::_1::DMA::CH4 },
#endif
#if defined(TIM2_BASE)
	{ TIM2_BASE, 0, TIM::_2::DMA::CH1 },
	{ TIM2_BASE, 1, TIM::_2::DMA::CH2 },
	{ TIM2_BASE, 2, TIM::_2::DMA::CH3 },
	{ TIM2_BASE, 3, TIM::_2::DMA::CH4 },
#endif
#if defined(TIM3_BASE)
	{ TIM3_BASE, 0, TIM::_3::DMA::CH1 },
	{ TIM3_BASE, 1, TIM::_3::DMA::CH2 },
	{ TIM3_BASE, 2, TIM::_3::DMA::CH3 },
	{ TIM3_BASE, 3, TIM::_3::DMA::CH4 },
#endif
#if defined(TIM4_BASE)
	{ TIM4_BASE, 0, TIM::_4::DMA::CH1 },
	{ TIM4_BASE, 1, TIM::_4::DMA::CH2 },
	{ TIM4_BASE, 2, TIM::_4::DMA::CH3 },
	{ TIM4_BASE, 3, TIM::_4::DMA::CH4 },
#endif
#if defined(TIM5_BASE)
	{ TIM5_BASE, 0, TIM::_5::DMA::CH1 },
	{ TIM5_BASE, 1, TIM::_5::DMA::CH2 },
	{ TIM5_BASE, 2, TIM::_5::DMA::CH3 },
	{ TIM5_BASE, 3, TIM::_5::DMA::CH4 },
#endif
#if defined(TIM8_BASE)
	{ TIM8_BASE, 0, TIM::_8::DMA::CH1 },
	{ TIM8_BASE, 1, TIM::_8::DMA::CH2 },
	{ TIM8_BASE, 2, TIM::_8::DMA::CH3 },
	{ TIM8_BASE, 3, TIM::_8::DMA::CH4 },
#endif
#if defined(TIM15_BASE)
	{ TIM15_BASE, 0, TIM::_15::DMA::CH1 },
#endif
#if defined(TIM16_BASE)
	{ TIM16_BASE, 0, TIM::_16::DMA::CH1 },
#endif
#if defined(TIM17_BASE)
	{ TIM17_BASE, 0, TIM::_17::DMA::CH1 },
#endif
#if defined(TIM20_BASE)
	{ TIM20_BASE, 0, TIM::_20::DMA::CH1 },
	{ TIM20_BASE, 1, TIM::_20::DMA::CH2 },
	{ TIM20_BASE, 2, TIM::_20::DMA::CH3 },
	{ TIM20_BASE, 3, TIM::_20::DMA::CH4 },
#endif
};
#else
#define TIM_INFO(n, enr, rstr, bus, up, cc, bdtr, channels, width) \
	{ TIM##n##_BASE, RCC_BASE + offsetof(RCC_TypeDef, enr), RCC_##enr##_TIM##n##EN, \
	  RCC_BASE + offsetof(RCC_TypeDef, rstr), RCC_##rstr##_TIM##n##RST, \
	  &System::TIMx##bus##Clock, up, cc, bdtr, channels, n, width }

#if defined(TIM1_BASE)
struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 42U, TIM1_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 43U, TIM1_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH3 = { 44U, TIM1_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH4 = { 45U, TIM1_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(1, APB2ENR, APB2RSTR, APB2, TIM1_UP_TIM16_IRQn, TIM1_CC_IRQn, true, 4, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA8 = { GPIOA_BASE, 8, 6, 0, TIM1_BASE };
		static constexpr TIM_PIN PC0 = { GPIOC_BASE, 0, 2, 0, TIM1_BASE };
		static constexpr TIM_PIN PE9 = { GPIOE_BASE, 9, 2, 0, TIM1_BASE };
	};

	struct CH2 {
		static constexpr TIM_PIN PA9 = { GPIOA_BASE, 9, 6, 1, TIM1_BASE };
		static constexpr TIM_PIN PC1 = { GPIOC_BASE, 1, 2, 1, TIM1_BASE };
		static constexpr TIM_PIN PE11 = { GPIOE_BASE, 11, 2, 1, TIM1_BASE };
	};

	struct CH3 {
		static constexpr TIM_PIN PA10 = { GPIOA_BASE, 10, 6, 2, TIM1_BASE };
		static constexpr TIM_PIN PC2 = { GPIOC_BASE, 2, 2, 2, TIM1_BASE };
		static constexpr TIM_PIN PE13 = { GPIOE_BASE, 13, 2, 2, TIM1_BASE };
	};

	struct CH4 {
		static constexpr TIM_PIN PA11 = { GPIOA_BASE, 11, 11, 3, TIM1_BASE };
		static constexpr TIM_PIN PC3 = { GPIOC_BASE, 3, 2, 3, TIM1_BASE };
		static constexpr TIM_PIN PE14 = { GPIOE_BASE, 14, 2, 3, TIM1_BASE };
	};
};
#endif

#if defined(TIM2_BASE)
struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 56U, TIM2_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 57U, TIM2_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH3 = { 58U, TIM2_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH4 = { 59U, TIM2_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(2, APB1ENR1, APB1RSTR1, APB1, TIM2_IRQn, TIM2_IRQn, false, 4, UINT32_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA0 = { GPIOA_BASE, 0, 1, 0, TIM2_BASE };
		static constexpr TIM_PIN PA5 = { GPIOA_BASE, 5, 1, 0, TIM2_BASE };
		static constexpr TIM_PIN PA15 = { GPIOA_BASE, 15, 1, 0, TIM2_BASE };
		static constexpr TIM_PIN PD3 = { GPIOD_BASE, 3, 2, 0, TIM2_BASE };
	};

	struct CH2 {
		static constexpr TIM_PIN PA1 = { GPIOA_BASE, 1, 1, 1, TIM2_BASE };
		static constexpr TIM_PIN PB3 = { GPIOB_BASE, 3, 1, 1, TIM2_BASE };
		static constexpr TIM_PIN PD4 = { GPIOD_BASE, 4, 2, 1, TIM2_BASE };
	};

	struct CH3 {
		static constexpr TIM_PIN PA2 = { GPIOA_BASE, 2, 1, 2, TIM2_BASE };
		static constexpr TIM_PIN PA9 = { GPIOA_BASE, 9, 10, 2, TIM2_BASE };
		static constexpr TIM_PIN PB10 = { GPIOB_BASE, 10, 1, 2, TIM2_BASE };
		static constexpr TIM_PIN PD7 = { GPIOD_BASE, 7, 2, 2, TIM2_BASE };
	};

	struct CH4 {
		static constexpr TIM_PIN PA3 = { GPIOA_BASE, 3, 1, 3, TIM2_BASE };
		static constexpr TIM_PIN PA10 = { GPIOA_BASE, 10, 10, 3, TIM2_BASE };
		static constexpr TIM_PIN PB11 = { GPIOB_BASE, 11, 1, 3, TIM2_BASE };
		static constexpr TIM_PIN PD6 = { GPIOD_BASE, 6, 2, 3, TIM2_BASE };
	};
};
#endif

#if defined(TIM3_BASE)
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 61U, TIM3_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 62U, TIM3_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH3 = { 63U, TIM3_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH4 = { 64U, TIM3_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(3, APB1ENR1, APB1RSTR1, APB1, TIM3_IRQn, TIM3_IRQn, false, 4, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA6 = { GPIOA_BASE, 6, 2, 0, TIM3_BASE };
		static constexpr TIM_PIN PB4 = { GPIOB_BASE, 4, 2, 0, TIM3_BASE };
		static constexpr TIM_PIN PC6 = { GPIOC_BASE, 6, 2, 0, TIM3_BASE };
		static constexpr TIM_PIN PE2 = { GPIOE_BASE, 2, 2, 0, TIM3_BASE };
	};

	struct CH2 {
		static constexpr TIM_PIN PA4 = { GPIOA_BASE, 4, 2, 1, TIM3_BASE };
		static constexpr TIM_PIN PA7 = { GPIOA_BASE, 7, 2, 1, TIM3_BASE };
		static constexpr TIM_PIN PB5 = { GPIOB_BASE, 5, 2, 1, TIM3_BASE };
		static constexpr TIM_PIN PC7 = { GPIOC_BASE, 7, 2, 1, TIM3_BASE };
		static constexpr TIM_PIN PE3 = { GPIOE_BASE, 3, 2, 1, TIM3_BASE };
	};

	struct CH3 {
		static constexpr TIM_PIN PB0 = { GPIOB_BASE, 0, 2, 2, TIM3_BASE };
		static constexpr TIM_PIN PC8 = { GPIOC_BASE, 8, 2, 2, TIM3_BASE };
		static constexpr TIM_PIN PE4 = { GPIOE_BASE, 4, 2, 2, TIM3_BASE };
	};

	struct CH4 {
		static constexpr TIM_PIN PB1 = { GPIOB_BASE, 1, 2, 3, TIM3_BASE };
		static constexpr TIM_PIN PB7 = { GPIOB_BASE, 7, 10, 3, TIM3_BASE };
		static constexpr TIM_PIN PC9 = { GPIOC_BASE, 9, 2, 3, TIM3_BASE };
		static constexpr TIM_PIN PE5 = { GPIOE_BASE, 5, 2, 3, TIM3_BASE };
	};
};
#endif

#if defined(TIM4_BASE)
struct _4 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 67U, TIM4_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 68U, TIM4_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH3 = { 69U, TIM4_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH4 = { 70U, TIM4_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(4, APB1ENR1, APB1RSTR1, APB1, TIM4_IRQn, TIM4_IRQn, false, 4, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA11 = { GPIOA_BASE, 11, 10, 0, TIM4_BASE };
		static constexpr TIM_PIN PB6 = { GPIOB_BASE, 6, 2, 0, TIM4_BASE };
		static constexpr TIM_PIN PD12 = { GPIOD_BASE, 12, 2, 0, TIM4_BASE };
	};

	struct CH2 {
		static constexpr TIM_PIN PA12 = { GPIOA_BASE, 12, 10, 1, TIM4_BASE };
		static constexpr TIM_PIN PB7 = { GPIOB_BASE, 7, 2, 1, TIM4_BASE };
		static constexpr TIM_PIN PD13 = { GPIOD_BASE, 13, 2, 1, TIM4_BASE };
	};

	struct CH3 {
		static constexpr TIM_PIN PA13 = { GPIOA_BASE, 13, 10, 2, TIM4_BASE };
		static constexpr TIM_PIN PB8 = { GPIOB_BASE, 8, 2, 2, TIM4_BASE };
		static constexpr TIM_PIN PD14 = { GPIOD_BASE, 14, 2, 2, TIM4_BASE };
	};

	struct CH4 {
		static constexpr TIM_PIN PB9 = { GPIOB_BASE, 9, 2, 3, TIM4_BASE };
		static constexpr TIM_PIN PD15 = { GPIOD_BASE, 15, 2, 3, TIM4_BASE };
		static constexpr TIM_PIN PF6 = { GPIOF_BASE, 6, 2, 3, TIM4_BASE };
	};
};
#endif

#if defined(TIM5_BASE)
struct _5 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 72U, TIM5_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 73U, TIM5_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH3 = { 74U, TIM5_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH4 = { 75U, TIM5_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(5, APB1ENR1, APB1RSTR1, APB1, TIM5_IRQn, TIM5_IRQn, false, 4, UINT32_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA0 = { GPIOA_BASE, 0, 2, 0, TIM5_BASE };
		static constexpr TIM_PIN PB2 = { GPIOB_BASE, 2, 2, 0, TIM5_BASE };
		static constexpr TIM_PIN PF6 = { GPIOF_BASE, 6, 6, 0, TIM5_BASE };
	};

	struct CH2 {
		static constexpr TIM_PIN PA1 = { GPIOA_BASE, 1, 2, 1, TIM5_BASE };
		static constexpr TIM_PIN PC12 = { GPIOC_BASE, 12, 1, 1, TIM5_BASE };
		static constexpr TIM_PIN PF7 = { GPIOF_BASE, 7, 6, 1, TIM5_BASE };
	};

	struct CH3 {
		static constexpr TIM_PIN PA2 = { GPIOA_BASE, 2, 2, 2, TIM5_BASE };
		static constexpr TIM_PIN PE8 = { GPIOE_BASE, 8, 1, 2, TIM5_BASE };
		static constexpr TIM_PIN PF8 = { GPIOF_BASE, 8, 6, 2, TIM5_BASE };
	};

	struct CH4 {
		static constexpr TIM_PIN PA3 = { GPIOA_BASE, 3, 2, 3, TIM5_BASE };
		static constexpr TIM_PIN PE9 = { GPIOE_BASE, 9, 1, 3, TIM5_BASE };
		static constexpr TIM_PIN PF9 = { GPIOF_BASE, 9, 6, 3, TIM5_BASE };
	};
};
#endif

#if defined(TIM6_BASE)
struct _6 {
	static constexpr Instance instance = TIM_INFO(6, APB1ENR1, APB1RSTR1, APB1, TIM6_DAC_IRQn, TIM6_DAC_IRQn, false, 0, UINT16_MAX);
};
#endif

#if defined(TIM7_BASE)
struct _7 {
	static constexpr Instance instance = TIM_INFO(7, APB1ENR1, APB1RSTR1, APB1, TIM7_DAC_IRQn, TIM7_DAC_IRQn, false, 0, UINT16_MAX);
};
#endif

#if defined(TIM8_BASE)
struct _8 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 49U, TIM8_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 50U, TIM8_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH3 = { 51U, TIM8_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH4 = { 52U, TIM8_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(8, APB2ENR, APB2RSTR, APB2, TIM8_UP_IRQn, TIM8_CC_IRQn, true, 4, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA15 = { GPIOA_BASE, 15, 2, 0, TIM8_BASE };
		static constexpr TIM_PIN PB6 = { GPIOB_BASE, 6, 5, 0, TIM8_BASE };
		static constexpr TIM_PIN PC6 = { GPIOC_BASE, 6, 4, 0, TIM8_BASE };
	};

	struct CH2 {
		static constexpr TIM_PIN PA14 = { GPIOA_BASE, 14, 5, 1, TIM8_BASE };
		static constexpr TIM_PIN PB8 = { GPIOB_BASE, 8, 10, 1, TIM8_BASE };
		static constexpr TIM_PIN PC7 = { GPIOC_BASE, 7, 4, 1, TIM8_BASE };
	};

	struct CH3 {
		static constexpr TIM_PIN PB9 = { GPIOB_BASE, 9, 10, 2, TIM8_BASE };
		static constexpr TIM_PIN PC8 = { GPIOC_BASE, 8, 4, 2, TIM8_BASE };
	};

	struct CH4 {
		static constexpr TIM_PIN PC9 = { GPIOC_BASE, 9, 4, 3, TIM8_BASE };
		static constexpr TIM_PIN PD1 = { GPIOD_BASE, 1, 4, 3, TIM8_BASE };
	};
};
#endif

#if defined(TIM15_BASE)
struct _15 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 78U, TIM15_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(15, APB2ENR, APB2RSTR, APB2, TIM1_BRK_TIM15_IRQn, TIM1_BRK_TIM15_IRQn, true, 2, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA2 = { GPIOA_BASE, 2, 9, 0, TIM15_BASE };
		static constexpr TIM_PIN PB14 = { GPIOB_BASE, 14, 1, 0, TIM15_BASE };
		static constexpr TIM_PIN PF9 = { GPIOF_BASE, 9, 3, 0, TIM15_BASE };
	};

	struct CH2 {
		static constexpr TIM_PIN PA3 = { GPIOA_BASE, 3, 9, 1, TIM15_BASE };
		static constexpr TIM_PIN PB15 = { GPIOB_BASE, 15, 1, 1, TIM15_BASE };
		static constexpr TIM_PIN PF10 = { GPIOF_BASE, 10, 3, 1, TIM15_BASE };
	};
};
#endif

#if defined(TIM16_BASE)
struct _16 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 82U, TIM16_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(16, APB2ENR, APB2RSTR, APB2, TIM1_UP_TIM16_IRQn, TIM1_UP_TIM16_IRQn, true, 1, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA6 = { GPIOA_BASE, 6, 1, 0, TIM16_BASE };
		static constexpr TIM_PIN PA12 = { GPIOA_BASE, 12, 1, 0, TIM16_BASE };
		static constexpr TIM_PIN PB4 = { GPIOB_BASE, 4, 1, 0, TIM16_BASE };
		static constexpr TIM_PIN PB8 = { GPIOB_BASE, 8, 1, 0, TIM16_BASE };
		static constexpr TIM_PIN PE0 = { GPIOE_BASE, 0, 4, 0, TIM16_BASE };
	};
};
#endif

#if defined(TIM17_BASE)
struct _17 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 84U, TIM17_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(17, APB2ENR, APB2RSTR, APB2, TIM1_TRG_COM_TIM17_IRQn, TIM1_TRG_COM_TIM17_IRQn, true, 1, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA7 = { GPIOA_BASE, 7, 1, 0, TIM17_BASE };
		static constexpr TIM_PIN PB5 = { GPIOB_BASE, 5, 10, 0, TIM17_BASE };
		static constexpr TIM_PIN PB9 = { GPIOB_BASE, 9, 1, 0, TIM17_BASE };
		static constexpr TIM_PIN PE1 = { GPIOE_BASE, 1, 4, 0, TIM17_BASE };
	};
};
#endif

#if defined(TIM20_BASE)
struct _20 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1 = { 86U, TIM20_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH2 = { 87U, TIM20_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH3 = { 88U, TIM20_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH4 = { 89U, TIM20_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(20, APB2ENR, APB2RSTR, APB2, TIM20_UP_IRQn, TIM20_CC_IRQn, true, 4, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PB2 = { GPIOB_BASE, 2, 3, 0, TIM20_BASE };
		static constexpr TIM_PIN PE2 = { GPIOE_BASE, 2, 6, 0, TIM20_BASE };
		static constexpr TIM_PIN PF12 = { GPIOF_BASE, 12, 2, 0, TIM20_BASE };
	};

	struct CH2 {
		static constexpr TIM_PIN PC2 = { GPIOC_BASE, 2, 6, 1, TIM20_BASE };
		static constexpr TIM_PIN PE3 = { GPIOE_BASE, 3, 6, 1, TIM20_BASE };
		static constexpr TIM_PIN PF13 = { GPIOF_BASE, 13, 2, 1, TIM20_BASE };
	};

	struct CH3 {
		static constexpr TIM_PIN PC8 = { GPIOC_BASE, 8, 6, 2, TIM20_BASE };
		static constexpr TIM_PIN PF2 = { GPIOF_BASE, 2, 2, 2, TIM20_BASE };
		static constexpr TIM_PIN PF14 = { GPIOF_BASE, 14, 2, 2, TIM20_BASE };
	};

	struct CH4 {
		static constexpr TIM_PIN PE1 = { GPIOE_BASE, 1, 6, 3, TIM20_BASE };
		static constexpr TIM_PIN PF3 = { GPIOF_BASE, 3, 2, 3, TIM20_BASE };
		static constexpr TIM_PIN PF15 = { GPIOF_BASE, 15, 2, 3, TIM20_BASE };
	};
};
#endif

#undef TIM_INFO
#endif
