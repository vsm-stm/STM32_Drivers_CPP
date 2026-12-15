// Device definitions included inside USART. See the device datasheet for package pinout.

#if defined(LPUART1_BASE) || defined(LPUART2_BASE)
#define UART_G0_BAUD , UsartBaudRegister
#else
#define UART_G0_BAUD
#endif

// Some G0 devices combine USART2/LPUART2 and USART3..6/LPUART1.
#if defined(LPUART2_BASE)
static constexpr IRQn_Type uart2_irq = USART2_LPUART2_IRQn;
static constexpr IRQn_Type uart_shared_irq = USART3_4_5_6_LPUART1_IRQn;
#elif defined(USART5_BASE)
static constexpr IRQn_Type uart2_irq = USART2_IRQn;
static constexpr IRQn_Type uart_shared_irq = USART3_4_5_6_IRQn;
#elif defined(USART3_BASE)
static constexpr IRQn_Type uart2_irq = USART2_IRQn;
#if defined(LPUART1_BASE)
static constexpr IRQn_Type uart_shared_irq = USART3_4_LPUART1_IRQn;
#else
static constexpr IRQn_Type uart_shared_irq = USART3_4_IRQn;
#endif
#else
static constexpr IRQn_Type uart2_irq = USART2_IRQn;
#endif

struct _1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 50U, USART1_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 51U, USART1_BASE, DMA_Sx::DIR::To_Per };

	};
	static constexpr Instance instance = { USART1_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR2)), RCC_APBENR2_USART1EN, &System::APB1BusClock, USART1_IRQn, RCC_CCIPR_USART1SEL,
		DMA::TX.ch, DMA::RX.ch, RCC_CCIPR_USART1SEL_Pos UART_G0_BAUD
	};

	struct TX {
		static constexpr PIN PA9  = { GPIOA_BASE,  9, 1, USART1_BASE };
		static constexpr PIN PB6  = { GPIOB_BASE,  6, 0, USART1_BASE };
#if defined(STM32G070xx) || defined(STM32G071xx) || defined(STM32G081xx) || defined(STM32G0B0xx) || \
	defined(STM32G0B1xx) || defined(STM32G0C1xx)
		static constexpr PIN PC4  = { GPIOC_BASE,  4,  1, USART1_BASE };
#endif
	};
	struct RX {
		static constexpr PIN PA10 = { GPIOA_BASE, 10, 1, USART1_BASE };
		static constexpr PIN PB7  = { GPIOB_BASE,  7, 0, USART1_BASE };
#if defined(STM32G070xx) || defined(STM32G071xx) || defined(STM32G081xx) || defined(STM32G0B0xx) || \
	defined(STM32G0B1xx) || defined(STM32G0C1xx)
		static constexpr PIN PC5  = { GPIOC_BASE,  5,  1, USART1_BASE };
#endif
	};
};

struct _2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 52U, USART2_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 53U, USART2_BASE, DMA_Sx::DIR::To_Per };

	};
#ifdef RCC_CCIPR_USART2SEL
	static constexpr Instance instance = { USART2_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_USART2EN, &System::APB1BusClock, uart2_irq, RCC_CCIPR_USART2SEL,
		DMA::TX.ch, DMA::RX.ch, RCC_CCIPR_USART2SEL_Pos UART_G0_BAUD
	};
#else
	static constexpr Instance instance = { USART2_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_USART2EN, &System::APB1BusClock, uart2_irq, 0,
		DMA::TX.ch, DMA::RX.ch, 0U UART_G0_BAUD
	};
#endif

	struct TX {
		static constexpr PIN PA2  = { GPIOA_BASE,  2, 1, USART2_BASE };
		static constexpr PIN PA14 = { GPIOA_BASE, 14, 1, USART2_BASE };
#if defined(STM32G070xx) || defined(STM32G071xx) || defined(STM32G081xx) || defined(STM32G0B0xx) || \
	defined(STM32G0B1xx) || defined(STM32G0C1xx)
		static constexpr PIN PD5  = { GPIOD_BASE,  5,  0, USART2_BASE };
#endif
	};
	struct RX {
		static constexpr PIN PA3  = { GPIOA_BASE,  3, 1, USART2_BASE };
		static constexpr PIN PA15 = { GPIOA_BASE, 15, 1, USART2_BASE };
#if defined(STM32G070xx) || defined(STM32G071xx) || defined(STM32G081xx) || defined(STM32G0B0xx) || \
	defined(STM32G0B1xx) || defined(STM32G0C1xx)
		static constexpr PIN PD6  = { GPIOD_BASE,  6,  0, USART2_BASE };
#endif
	};
};

#ifdef USART3_BASE
struct _3 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 54U, USART3_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 55U, USART3_BASE, DMA_Sx::DIR::To_Per };

	};
#ifdef RCC_CCIPR_USART3SEL
	static constexpr Instance instance = { USART3_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_USART3EN, &System::APB1BusClock, uart_shared_irq, RCC_CCIPR_USART3SEL,
		DMA::TX.ch, DMA::RX.ch, RCC_CCIPR_USART3SEL_Pos UART_G0_BAUD
	};
#else
	static constexpr Instance instance = { USART3_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_USART3EN, &System::APB1BusClock, uart_shared_irq, 0,
		DMA::TX.ch, DMA::RX.ch, 0U UART_G0_BAUD
	};
#endif

	struct TX {
		static constexpr PIN PB8  = { GPIOB_BASE,  8, 4, USART3_BASE };
		static constexpr PIN PC4  = { GPIOC_BASE,  4, 0, USART3_BASE };
		static constexpr PIN PC10 = { GPIOC_BASE, 10, 0, USART3_BASE };
		static constexpr PIN PA5  = { GPIOA_BASE,  5,  4, USART3_BASE };
		static constexpr PIN PB10 = { GPIOB_BASE, 10,  4, USART3_BASE };
		static constexpr PIN PB2  = { GPIOB_BASE,  2,  4, USART3_BASE };
		static constexpr PIN PD8  = { GPIOD_BASE,  8,  0, USART3_BASE };
	};
	struct RX {
		static constexpr PIN PB9  = { GPIOB_BASE,  9, 4, USART3_BASE };
		static constexpr PIN PC5  = { GPIOC_BASE,  5, 0, USART3_BASE };
		static constexpr PIN PC11 = { GPIOC_BASE, 11, 0, USART3_BASE };
		static constexpr PIN PB0  = { GPIOB_BASE,  0,  4, USART3_BASE };
		static constexpr PIN PB11 = { GPIOB_BASE, 11,  4, USART3_BASE };
		static constexpr PIN PD9  = { GPIOD_BASE,  9,  0, USART3_BASE };
	};
};
#endif

#ifdef USART4_BASE
struct _4 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 56U, USART4_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 57U, USART4_BASE, DMA_Sx::DIR::To_Per };

	};
	static constexpr Instance instance = { USART4_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_USART4EN, &System::APB1BusClock, uart_shared_irq, 0,
		DMA::TX.ch, DMA::RX.ch, 0U UART_G0_BAUD
	};

	struct TX {
		static constexpr PIN PA0  = { GPIOA_BASE,  0, 4, USART4_BASE };
		static constexpr PIN PC10 = { GPIOC_BASE, 10, 1, USART4_BASE };
#ifdef GPIOE_BASE
		static constexpr PIN PE8  = { GPIOE_BASE,  8,  0, USART4_BASE };
#endif
	};
	struct RX {
		static constexpr PIN PA1  = { GPIOA_BASE,  1, 4, USART4_BASE };
		static constexpr PIN PC11 = { GPIOC_BASE, 11, 1, USART4_BASE };
#ifdef GPIOE_BASE
		static constexpr PIN PE9  = { GPIOE_BASE,  9,  0, USART4_BASE };
#endif
	};
};
#endif

#ifdef USART5_BASE
struct _5 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 74U, USART5_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 75U, USART5_BASE, DMA_Sx::DIR::To_Per };

	};
	static constexpr Instance instance = { USART5_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_USART5EN, &System::APB1BusClock, uart_shared_irq, 0,
		DMA::TX.ch, DMA::RX.ch, 0U UART_G0_BAUD
	};

	struct TX {
		static constexpr PIN PC12 = { GPIOC_BASE, 12, 3, USART5_BASE };
		static constexpr PIN PB0  = { GPIOB_BASE,  0,  8, USART5_BASE };
		static constexpr PIN PB3  = { GPIOB_BASE,  3,  3, USART5_BASE };
		static constexpr PIN PD3  = { GPIOD_BASE,  3,  3, USART5_BASE };
		static constexpr PIN PE10 = { GPIOE_BASE, 10,  3, USART5_BASE };
	};
	struct RX {
#ifdef GPIOD_BASE
		static constexpr PIN PD2 = { GPIOD_BASE, 2, 3, USART5_BASE };
#endif
		static constexpr PIN PB1  = { GPIOB_BASE,  1,  8, USART5_BASE };
		static constexpr PIN PB4  = { GPIOB_BASE,  4,  3, USART5_BASE };
		static constexpr PIN PE11 = { GPIOE_BASE, 11,  3, USART5_BASE };
	};
};
#endif
#ifdef USART6_BASE
struct _6 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 76U, USART6_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 77U, USART6_BASE, DMA_Sx::DIR::To_Per };

	};
	static constexpr Instance instance = { USART6_BASE, (RCC_BASE + offsetof(RCC_TypeDef, APBENR1)), RCC_APBENR1_USART6EN, &System::APB1BusClock, uart_shared_irq, 0,
		DMA::TX.ch, DMA::RX.ch, 0U UART_G0_BAUD
	};

	struct TX {
		static constexpr PIN PC0 = { GPIOC_BASE, 0, 4, USART6_BASE };
		static constexpr PIN PA4  = { GPIOA_BASE,  4,  3, USART6_BASE };
		static constexpr PIN PB8  = { GPIOB_BASE,  8,  8, USART6_BASE };
		static constexpr PIN PF9  = { GPIOF_BASE,  9,  3, USART6_BASE };
	};
	struct RX {
		static constexpr PIN PC1 = { GPIOC_BASE, 1, 4, USART6_BASE };
		static constexpr PIN PA5  = { GPIOA_BASE,  5,  3, USART6_BASE };
		static constexpr PIN PB9  = { GPIOB_BASE,  9,  8, USART6_BASE };
		static constexpr PIN PF10 = { GPIOF_BASE, 10,  3, USART6_BASE };
	};
};
#endif

#ifdef LPUART1_BASE
#if defined(USART3_BASE)
static constexpr IRQn_Type lpuart1_irq = uart_shared_irq;
#else
static constexpr IRQn_Type lpuart1_irq = LPUART1_IRQn;
#endif

struct _LP1 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 14U, LPUART1_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 15U, LPUART1_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { LPUART1_BASE, RCC_BASE + offsetof(RCC_TypeDef, APBENR1),
		RCC_APBENR1_LPUART1EN, &System::APB1BusClock, lpuart1_irq, RCC_CCIPR_LPUART1SEL,
		DMA::TX.ch, DMA::RX.ch, RCC_CCIPR_LPUART1SEL_Pos, LpuartBaudRegister };

	struct TX {
		static constexpr PIN PA2 = { GPIOA_BASE,  2,  6, LPUART1_BASE };
		static constexpr PIN PB11 = { GPIOB_BASE, 11,  1, LPUART1_BASE };
#if defined(USART3_BASE) && defined(GPIOC_BASE)
		static constexpr PIN PC1 = { GPIOC_BASE,  1,  1, LPUART1_BASE };
#endif
#if defined(LPUART2_BASE) && defined(GPIOF_BASE)
		static constexpr PIN PF4 = { GPIOF_BASE,  4,  1, LPUART1_BASE };
#endif
	};
	struct RX {
		static constexpr PIN PA3 = { GPIOA_BASE,  3,  6, LPUART1_BASE };
		static constexpr PIN PB10 = { GPIOB_BASE, 10,  1, LPUART1_BASE };
#if defined(USART3_BASE) && defined(GPIOC_BASE)
		static constexpr PIN PC0 = { GPIOC_BASE,  0,  1, LPUART1_BASE };
#endif
#if defined(LPUART2_BASE) && defined(GPIOF_BASE)
		static constexpr PIN PF5 = { GPIOF_BASE,  5,  1, LPUART1_BASE };
#endif
	};
};
#endif

#ifdef LPUART2_BASE
struct _LP2 {
	struct DMA {
		static constexpr DMA_Sx::DMAReq RX = { 64U, LPUART2_BASE, DMA_Sx::DIR::From_Per };
		static constexpr DMA_Sx::DMAReq TX = { 65U, LPUART2_BASE, DMA_Sx::DIR::To_Per };
	};
	static constexpr Instance instance = { LPUART2_BASE, RCC_BASE + offsetof(RCC_TypeDef, APBENR1),
		RCC_APBENR1_LPUART2EN, &System::APB1BusClock, USART2_LPUART2_IRQn, RCC_CCIPR_LPUART2SEL,
		DMA::TX.ch, DMA::RX.ch, RCC_CCIPR_LPUART2SEL_Pos, LpuartBaudRegister };

	struct TX {
		static constexpr PIN PB6 = { GPIOB_BASE,  6, 10, LPUART2_BASE };
#if defined(GPIOC_BASE)
		static constexpr PIN PC0 = { GPIOC_BASE,  0,  3, LPUART2_BASE };
		static constexpr PIN PC6 = { GPIOC_BASE,  6,  3, LPUART2_BASE };
#endif
		static constexpr PIN PA14 = { GPIOA_BASE, 14, 10, LPUART2_BASE };
		static constexpr PIN PF2  = { GPIOF_BASE,  2,  1, LPUART2_BASE };
	};
	struct RX {
		static constexpr PIN PA13 = { GPIOA_BASE, 13, 10, LPUART2_BASE };
		static constexpr PIN PB7 = { GPIOB_BASE,  7, 10, LPUART2_BASE };
#if defined(GPIOC_BASE)
		static constexpr PIN PC1 = { GPIOC_BASE,  1,  3, LPUART2_BASE };
		static constexpr PIN PC7 = { GPIOC_BASE,  7,  3, LPUART2_BASE };
#endif
#if defined(GPIOF_BASE)
		static constexpr PIN PF3 = { GPIOF_BASE,  3,  1, LPUART2_BASE };
#endif
	};
};
#endif

#undef UART_G0_BAUD
