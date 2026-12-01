// Included inside BXCAN. Pin assignments follow the STM32CubeMX device data.
#define BXCAN_INSTANCE(n) { CAN##n##_BASE, RCC_APB1ENR_CAN##n##EN, RCC_APB1RSTR_CAN##n##RST, \
	CAN##n##_RX0_IRQn, CAN##n##_RX1_IRQn, CAN##n##_TX_IRQn, CAN##n##_SCE_IRQn, n }

#if defined(STM32F412Zx) || defined(STM32F413xx) || defined(STM32F423xx)
#define BXCAN_HAS_PORT_G_PINS
#endif
#if defined(STM32F7) || defined(STM32F407xx) || defined(STM32F417xx) || \
	defined(STM32F427xx) || defined(STM32F429xx) || defined(STM32F437xx) || \
	defined(STM32F439xx) || defined(STM32F469xx) || defined(STM32F479xx)
#define BXCAN_HAS_CAN1_PH13_PI9
#endif

struct _1 {
private:
#if defined(STM32F412Cx) || defined(STM32F412Rx) || defined(STM32F412Vx) || defined(STM32F412Zx) || \
	defined(STM32F413xx) || defined(STM32F423xx)
	static constexpr uint8_t pb_af = 8;
#else
	static constexpr uint8_t pb_af = 9;
#endif

public:
	static constexpr Instance instance = BXCAN_INSTANCE(1);
	struct TX {
		static constexpr PIN PA12 = { GPIOA_BASE, 12, 9, CAN1_BASE };
		static constexpr PIN PB9 = { GPIOB_BASE, 9, pb_af, CAN1_BASE };
#if !defined(STM32F412Cx) && !defined(STM32F412Rx)
		static constexpr PIN PD1 = { GPIOD_BASE, 1, 9, CAN1_BASE };
#endif
#ifdef BXCAN_HAS_PORT_G_PINS
		static constexpr PIN PG1 = { GPIOG_BASE, 1, 9, CAN1_BASE };
#endif
#ifdef BXCAN_HAS_CAN1_PH13_PI9
		static constexpr PIN PH13 = { GPIOH_BASE, 13, 9, CAN1_BASE };
#endif
	};
	struct RX {
		static constexpr PIN PA11 = { GPIOA_BASE, 11, 9, CAN1_BASE };
		static constexpr PIN PB8 = { GPIOB_BASE, 8, pb_af, CAN1_BASE };
#if !defined(STM32F412Cx) && !defined(STM32F412Rx)
		static constexpr PIN PD0 = { GPIOD_BASE, 0, 9, CAN1_BASE };
#endif
#ifdef BXCAN_HAS_PORT_G_PINS
		static constexpr PIN PG0 = { GPIOG_BASE, 0, 9, CAN1_BASE };
#endif
#if defined(STM32F7) && !defined(STM32F745xx) && !defined(STM32F746xx) && \
	!defined(STM32F750xx) && !defined(STM32F756xx)
		static constexpr PIN PH14 = { GPIOH_BASE, 14, 9, CAN1_BASE };
#endif
#ifdef BXCAN_HAS_CAN1_PH13_PI9
		static constexpr PIN PI9 = { GPIOI_BASE, 9, 9, CAN1_BASE };
#endif
	};
};

#if defined(CAN2_BASE)
struct _2 {
	static constexpr Instance instance = BXCAN_INSTANCE(2);
	struct TX {
		static constexpr PIN PB6 = { GPIOB_BASE, 6, 9, CAN2_BASE };
		static constexpr PIN PB13 = { GPIOB_BASE, 13, 9, CAN2_BASE };
#ifdef BXCAN_HAS_PORT_G_PINS
		static constexpr PIN PG12 = { GPIOG_BASE, 12, 9, CAN2_BASE };
#endif
	};
	struct RX {
		static constexpr PIN PB5 = { GPIOB_BASE, 5, 9, CAN2_BASE };
		static constexpr PIN PB12 = { GPIOB_BASE, 12, 9, CAN2_BASE };
#ifdef BXCAN_HAS_PORT_G_PINS
		static constexpr PIN PG11 = { GPIOG_BASE, 11, 9, CAN2_BASE };
#endif
	};
};
#endif

#if defined(CAN3_BASE)
struct _3 {
	static constexpr Instance instance = BXCAN_INSTANCE(3);
	struct TX {
		static constexpr PIN PA15 = { GPIOA_BASE, 15, 11, CAN3_BASE };
		static constexpr PIN PB4 = { GPIOB_BASE, 4, 11, CAN3_BASE };
	};
	struct RX {
		static constexpr PIN PA8 = { GPIOA_BASE, 8, 11, CAN3_BASE };
		static constexpr PIN PB3 = { GPIOB_BASE, 3, 11, CAN3_BASE };
	};
};
#endif

#undef BXCAN_HAS_CAN1_PH13_PI9
#undef BXCAN_HAS_PORT_G_PINS
#undef BXCAN_INSTANCE
