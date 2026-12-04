// Included inside FDCAN. Pin definitions follow STM32CubeMX device data.
#if defined(STM32G0)
#define FDCAN_INSTANCE(n) { FDCAN##n##_BASE, TIM16_FDCAN_IT0_IRQn, TIM17_FDCAN_IT1_IRQn, n - 1 }
#else
#define FDCAN_INSTANCE(n) { FDCAN##n##_BASE, FDCAN##n##_IT0_IRQn, FDCAN##n##_IT1_IRQn, n - 1 }
#endif

#if defined(STM32G0)
static constexpr uint8_t Fdcan12AF = 3;
#else
static constexpr uint8_t Fdcan12AF = 9;
#endif

struct _1 {
	static constexpr Instance instance = FDCAN_INSTANCE(1);
	struct TX {
		static constexpr PIN PA12 = { GPIOA_BASE, 12, Fdcan12AF, FDCAN1_BASE };
		static constexpr PIN PB9 = { GPIOB_BASE, 9, Fdcan12AF, FDCAN1_BASE };
#ifdef GPIOD_BASE
		static constexpr PIN PD1 = { GPIOD_BASE, 1, Fdcan12AF, FDCAN1_BASE };
#endif
#if defined(STM32G0)
		static constexpr PIN PC5 = { GPIOC_BASE, 5, Fdcan12AF, FDCAN1_BASE };
		static constexpr PIN PD13 = { GPIOD_BASE, 13, Fdcan12AF, FDCAN1_BASE };
#endif
	};
	struct RX {
		static constexpr PIN PA11 = { GPIOA_BASE, 11, Fdcan12AF, FDCAN1_BASE };
		static constexpr PIN PB8 = { GPIOB_BASE, 8, Fdcan12AF, FDCAN1_BASE };
#ifdef GPIOD_BASE
		static constexpr PIN PD0 = { GPIOD_BASE, 0, Fdcan12AF, FDCAN1_BASE };
#endif
#if defined(STM32G0)
		static constexpr PIN PC4 = { GPIOC_BASE, 4, Fdcan12AF, FDCAN1_BASE };
		static constexpr PIN PD12 = { GPIOD_BASE, 12, Fdcan12AF, FDCAN1_BASE };
#endif
	};
};

#if defined(FDCAN2_BASE)
struct _2 {
	static constexpr Instance instance = FDCAN_INSTANCE(2);
	struct TX {
		static constexpr PIN PB6 = { GPIOB_BASE, 6, Fdcan12AF, FDCAN2_BASE };
		static constexpr PIN PB13 = { GPIOB_BASE, 13, Fdcan12AF, FDCAN2_BASE };
#if defined(STM32G0)
		static constexpr PIN PB1 = { GPIOB_BASE, 1, Fdcan12AF, FDCAN2_BASE };
		static constexpr PIN PC3 = { GPIOC_BASE, 3, Fdcan12AF, FDCAN2_BASE };
		static constexpr PIN PD15 = { GPIOD_BASE, 15, Fdcan12AF, FDCAN2_BASE };
#endif
	};
	struct RX {
		static constexpr PIN PB5 = { GPIOB_BASE, 5, Fdcan12AF, FDCAN2_BASE };
		static constexpr PIN PB12 = { GPIOB_BASE, 12, Fdcan12AF, FDCAN2_BASE };
#if defined(STM32G0)
		static constexpr PIN PB0 = { GPIOB_BASE, 0, Fdcan12AF, FDCAN2_BASE };
		static constexpr PIN PC2 = { GPIOC_BASE, 2, Fdcan12AF, FDCAN2_BASE };
		static constexpr PIN PD14 = { GPIOD_BASE, 14, Fdcan12AF, FDCAN2_BASE };
#endif
	};
};
#endif

#if defined(FDCAN3_BASE)
struct _3 {
	static constexpr Instance instance = FDCAN_INSTANCE(3);
	struct TX {
		static constexpr PIN PA15 = { GPIOA_BASE, 15, 11, FDCAN3_BASE };
		static constexpr PIN PB4 = { GPIOB_BASE, 4, 11, FDCAN3_BASE };
	};
	struct RX {
		static constexpr PIN PA8 = { GPIOA_BASE, 8, 11, FDCAN3_BASE };
		static constexpr PIN PB3 = { GPIOB_BASE, 3, 11, FDCAN3_BASE };
	};
};
#endif

#undef FDCAN_INSTANCE
