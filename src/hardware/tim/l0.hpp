// STM32L0 ordinary timers. GPIO alternate functions follow the STM32CubeMX pin data.
#if defined(TIM_DMA_DEFS)
inline constexpr TimDmaRoute tim_dma_routes[] = {
#if defined(TIM2_BASE)
	{ TIM2_BASE, 0, TIM::_2::DMA::CH1_DMA1_Channel5 },
	{ TIM2_BASE, 1, TIM::_2::DMA::CH2_DMA1_Channel3 },
	{ TIM2_BASE, 2, TIM::_2::DMA::CH3_DMA1_Channel1 },
	{ TIM2_BASE, 3, TIM::_2::DMA::CH4_DMA1_Channel4 },
#endif
#if defined(TIM3_BASE)
	{ TIM3_BASE, 0, TIM::_3::DMA::CH1_DMA1_Channel5 },
	{ TIM3_BASE, 2, TIM::_3::DMA::CH3_DMA1_Channel2 },
#endif
};
#else
#define TIM_INFO(n, bus, up, cc, bdtr, channels, width) \
	{ TIM##n##_BASE, RCC_BASE + offsetof(RCC_TypeDef, bus##ENR), RCC_##bus##ENR##_TIM##n##EN, \
	  RCC_BASE + offsetof(RCC_TypeDef, bus##RSTR), RCC_##bus##RSTR##_TIM##n##RST, \
	  &System::TIMx##bus##Clock, up, cc, bdtr, channels, n, width }

#if defined(TIM2_BASE)
struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1_DMA1_Channel5 = { DMA1_Channel5_BASE, 8U, TIM2_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH2_DMA1_Channel3 = { DMA1_Channel3_BASE, 8U, TIM2_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH3_DMA1_Channel1 = { DMA1_Channel1_BASE, 8U, TIM2_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH4_DMA1_Channel4 = { DMA1_Channel4_BASE, 8U, TIM2_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(2, APB1, TIM2_IRQn, TIM2_IRQn, false, 4, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA0 = { GPIOA_BASE, 0, 2, 0, TIM2_BASE };
		static constexpr TIM_PIN PA5 = { GPIOA_BASE, 5, 5, 0, TIM2_BASE };
		static constexpr TIM_PIN PA8 = { GPIOA_BASE, 8, 5, 0, TIM2_BASE };
		static constexpr TIM_PIN PA15 = { GPIOA_BASE, 15, 5, 0, TIM2_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE9 = { GPIOE_BASE, 9, 0, 0, TIM2_BASE };
#endif
	};

	struct CH2 {
		static constexpr TIM_PIN PA1 = { GPIOA_BASE, 1, 2, 1, TIM2_BASE };
		static constexpr TIM_PIN PB0 = { GPIOB_BASE, 0, 2, 1, TIM2_BASE };
		static constexpr TIM_PIN PB3 = { GPIOB_BASE, 3, 2, 1, TIM2_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE10 = { GPIOE_BASE, 10, 0, 1, TIM2_BASE };
#endif
	};

	struct CH3 {
		static constexpr TIM_PIN PA2 = { GPIOA_BASE, 2, 2, 2, TIM2_BASE };
		static constexpr TIM_PIN PA10 = { GPIOA_BASE, 10, 5, 2, TIM2_BASE };
		static constexpr TIM_PIN PB0 = { GPIOB_BASE, 0, 5, 2, TIM2_BASE };
		static constexpr TIM_PIN PB6 = { GPIOB_BASE, 6, 5, 2, TIM2_BASE };
		static constexpr TIM_PIN PB10 = { GPIOB_BASE, 10, 2, 2, TIM2_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE11 = { GPIOE_BASE, 11, 0, 2, TIM2_BASE };
#endif
	};

	struct CH4 {
		static constexpr TIM_PIN PA3 = { GPIOA_BASE, 3, 2, 3, TIM2_BASE };
		static constexpr TIM_PIN PB1 = { GPIOB_BASE, 1, 5, 3, TIM2_BASE };
		static constexpr TIM_PIN PB7 = { GPIOB_BASE, 7, 5, 3, TIM2_BASE };
		static constexpr TIM_PIN PB11 = { GPIOB_BASE, 11, 2, 3, TIM2_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE12 = { GPIOE_BASE, 12, 0, 3, TIM2_BASE };
#endif
	};
};
#endif

#if defined(TIM3_BASE)
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq CH1_DMA1_Channel5 = { DMA1_Channel5_BASE, 10U, TIM3_BASE, DMA_Sx::DIR::To_Per };
		static constexpr DMA_Sx::DMAReq CH3_DMA1_Channel2 = { DMA1_Channel2_BASE, 10U, TIM3_BASE, DMA_Sx::DIR::To_Per };
	};

	static constexpr Instance instance = TIM_INFO(3, APB1, TIM3_IRQn, TIM3_IRQn, false, 4, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA6 = { GPIOA_BASE, 6, 2, 0, TIM3_BASE };
		static constexpr TIM_PIN PB4 = { GPIOB_BASE, 4, 2, 0, TIM3_BASE };
		static constexpr TIM_PIN PC6 = { GPIOC_BASE, 6, 2, 0, TIM3_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE3 = { GPIOE_BASE, 3, 2, 0, TIM3_BASE };
#endif
	};

	struct CH2 {
		static constexpr TIM_PIN PA7 = { GPIOA_BASE, 7, 2, 1, TIM3_BASE };
		static constexpr TIM_PIN PB5 = { GPIOB_BASE, 5, 4, 1, TIM3_BASE };
		static constexpr TIM_PIN PC7 = { GPIOC_BASE, 7, 2, 1, TIM3_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE4 = { GPIOE_BASE, 4, 2, 1, TIM3_BASE };
#endif
	};

	struct CH3 {
		static constexpr TIM_PIN PB0 = { GPIOB_BASE, 0, 2, 2, TIM3_BASE };
		static constexpr TIM_PIN PC8 = { GPIOC_BASE, 8, 2, 2, TIM3_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE5 = { GPIOE_BASE, 5, 2, 2, TIM3_BASE };
#endif
	};

	struct CH4 {
		static constexpr TIM_PIN PB1 = { GPIOB_BASE, 1, 2, 3, TIM3_BASE };
		static constexpr TIM_PIN PC9 = { GPIOC_BASE, 9, 2, 3, TIM3_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE6 = { GPIOE_BASE, 6, 2, 3, TIM3_BASE };
#endif
	};
};
#endif

#if defined(TIM6_BASE)
struct _6 {
	static constexpr Instance instance = TIM_INFO(6, APB1, TIM6_IRQn, TIM6_IRQn, false, 0, UINT16_MAX);
};
#endif

#if defined(TIM7_BASE)
struct _7 {
	static constexpr Instance instance = TIM_INFO(7, APB1, TIM7_IRQn, TIM7_IRQn, false, 0, UINT16_MAX);
};
#endif

#if defined(TIM21_BASE)
struct _21 {
	static constexpr Instance instance = TIM_INFO(21, APB2, TIM21_IRQn, TIM21_IRQn, false, 2, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA2 = { GPIOA_BASE, 2, 0, 0, TIM21_BASE };
		static constexpr TIM_PIN PA10 = { GPIOA_BASE, 10, 0, 0, TIM21_BASE };
		static constexpr TIM_PIN PB5 = { GPIOB_BASE, 5, 5, 0, TIM21_BASE };
		static constexpr TIM_PIN PB6 = { GPIOB_BASE, 6, 5, 0, TIM21_BASE };
#if defined(STM32L010x6) || defined(STM32L031xx) || defined(STM32L041xx)
		static constexpr TIM_PIN PB13 = { GPIOB_BASE, 13, 5, 0, TIM21_BASE };
#else
		static constexpr TIM_PIN PB13 = { GPIOB_BASE, 13, 6, 0, TIM21_BASE };
#endif
#if defined(GPIOD_BASE)
		static constexpr TIM_PIN PD0 = { GPIOD_BASE, 0, 0, 0, TIM21_BASE };
#endif
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE5 = { GPIOE_BASE, 5, 0, 0, TIM21_BASE };
#endif
	};

	struct CH2 {
		static constexpr TIM_PIN PA3 = { GPIOA_BASE, 3, 0, 1, TIM21_BASE };
		static constexpr TIM_PIN PA9 = { GPIOA_BASE, 9, 5, 1, TIM21_BASE };
		static constexpr TIM_PIN PA11 = { GPIOA_BASE, 11, 5, 1, TIM21_BASE };
#if defined(STM32L010x6) || defined(STM32L031xx) || defined(STM32L041xx)
		static constexpr TIM_PIN PB14 = { GPIOB_BASE, 14, 5, 1, TIM21_BASE };
#else
		static constexpr TIM_PIN PB14 = { GPIOB_BASE, 14, 6, 1, TIM21_BASE };
#endif
#if defined(GPIOD_BASE)
		static constexpr TIM_PIN PD7 = { GPIOD_BASE, 7, 1, 1, TIM21_BASE };
#endif
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE6 = { GPIOE_BASE, 6, 0, 1, TIM21_BASE };
#endif
	};
};
#endif

#if defined(TIM22_BASE)
struct _22 {
	static constexpr Instance instance = TIM_INFO(22, APB2, TIM22_IRQn, TIM22_IRQn, false, 2, UINT16_MAX);

	struct CH1 {
		static constexpr TIM_PIN PA6 = { GPIOA_BASE, 6, 5, 0, TIM22_BASE };
		static constexpr TIM_PIN PA9 = { GPIOA_BASE, 9, 5, 0, TIM22_BASE };
		static constexpr TIM_PIN PB4 = { GPIOB_BASE, 4, 4, 0, TIM22_BASE };
		static constexpr TIM_PIN PC6 = { GPIOC_BASE, 6, 0, 0, TIM22_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE3 = { GPIOE_BASE, 3, 0, 0, TIM22_BASE };
#endif
	};

	struct CH2 {
		static constexpr TIM_PIN PA7 = { GPIOA_BASE, 7, 5, 1, TIM22_BASE };
		static constexpr TIM_PIN PA10 = { GPIOA_BASE, 10, 5, 1, TIM22_BASE };
		static constexpr TIM_PIN PB5 = { GPIOB_BASE, 5, 4, 1, TIM22_BASE };
		static constexpr TIM_PIN PC7 = { GPIOC_BASE, 7, 0, 1, TIM22_BASE };
#if defined(GPIOE_BASE)
		static constexpr TIM_PIN PE4 = { GPIOE_BASE, 4, 0, 1, TIM22_BASE };
#endif
	};
};
#endif

#undef TIM_INFO
#endif
