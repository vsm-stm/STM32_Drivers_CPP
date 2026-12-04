// Normal TRGO connections. OC-only slots and peripheral remaps are
// deliberately null: a source TIM* denotes TRGO, not its OC1 wire.
// F4: RM0090/0368/0383/0390/0401; F7: RM0385/0410/0431;
// G0: RM0444 tables 119/123/130 and RM0454 tables 69/73/80.
#if defined(STM32G4)

int TIM::FindITR(TIM_TypeDef* source, TIM_TypeDef* slave)
{
	// RM0440 tables 267/291/307: all supported slave TIMs use the same
	// positions for timer TRGO inputs. Each one's own position is reserved.
	if (source == slave || !IS_TIM_SLAVE_INSTANCE(slave)) return -1;
	switch (reinterpret_cast<uintptr_t>(source)) {
		case TIM1_BASE: return 0;
		case TIM2_BASE: return TIM_SMCR_TS_0;
		case TIM3_BASE: return TIM_SMCR_TS_1;
		case TIM4_BASE: return TIM_SMCR_TS_0 | TIM_SMCR_TS_1;
#if defined(TIM5_BASE)
		case TIM5_BASE: return TIM_SMCR_TS_3;
#endif
#if defined(TIM8_BASE)
		case TIM8_BASE: return TIM_SMCR_TS_3 | TIM_SMCR_TS_0;
#endif
		case TIM15_BASE: return TIM_SMCR_TS_3 | TIM_SMCR_TS_1;
#if defined(TIM20_BASE)
		case TIM20_BASE: return TIM_SMCR_TS_3 | TIM_SMCR_TS_1 | TIM_SMCR_TS_0;
#endif
		default: return -1;
	}
}

#else
#ifdef TIM2_BASE
#define TIM_ITR_2 TIM2
#else
#define TIM_ITR_2 nullptr
#endif
#ifdef TIM3_BASE
#define TIM_ITR_3 TIM3
#else
#define TIM_ITR_3 nullptr
#endif
#ifdef TIM4_BASE
#define TIM_ITR_4 TIM4
#else
#define TIM_ITR_4 nullptr
#endif
#ifdef TIM5_BASE
#define TIM_ITR_5 TIM5
#else
#define TIM_ITR_5 nullptr
#endif
#ifdef TIM8_BASE
#define TIM_ITR_8 TIM8
#else
#define TIM_ITR_8 nullptr
#endif
#ifdef TIM15_BASE
#define TIM_ITR_15 TIM15
#else
#define TIM_ITR_15 nullptr
#endif
#ifdef TIM21_BASE
#define TIM_ITR_21 TIM21
#else
#define TIM_ITR_21 nullptr
#endif
#ifdef TIM22_BASE
#define TIM_ITR_22 TIM22
#else
#define TIM_ITR_22 nullptr
#endif
static const struct { TIM_TypeDef* slave; TIM_TypeDef* source[4]; } itr_table[] = {
#if defined(STM32G0)
#ifdef TIM1_BASE
	{ TIM1, {TIM_ITR_15, TIM_ITR_2, TIM_ITR_3, nullptr} },
#endif
#ifdef TIM2_BASE
	{ TIM2, {TIM1, TIM_ITR_15, TIM_ITR_3, nullptr} },
#endif
#ifdef TIM3_BASE
	{ TIM3, {TIM1, TIM_ITR_2, TIM_ITR_15, nullptr} },
#endif
#ifdef TIM4_BASE
	{ TIM4, {TIM1, TIM_ITR_2, TIM_ITR_15, nullptr} },
#endif
#ifdef TIM15_BASE
	{ TIM15, {TIM_ITR_2, TIM_ITR_3, nullptr, nullptr} },
#endif
#elif defined(STM32L0)
// RM0376 TIM2/3 and TIM21/22 internal trigger connections.
#ifdef TIM2_BASE
	{ TIM2, {TIM_ITR_21, TIM_ITR_22, TIM_ITR_3, nullptr} },
#endif
#ifdef TIM3_BASE
	{ TIM3, {TIM_ITR_2, TIM_ITR_22, TIM_ITR_21, nullptr} },
#endif
#ifdef TIM21_BASE
	{ TIM21, {TIM_ITR_2, TIM_ITR_22, nullptr, nullptr} },
#endif
#ifdef TIM22_BASE
	{ TIM22, {TIM_ITR_21, TIM_ITR_2, nullptr, nullptr} },
#endif
#else
#ifdef TIM1_BASE
	{ TIM1, {TIM_ITR_5, TIM_ITR_2, TIM_ITR_3, TIM_ITR_4} },
#endif
#ifdef TIM8_BASE
	{ TIM8, {TIM1, TIM_ITR_2, TIM_ITR_4, TIM_ITR_5} },
#endif
#ifdef TIM2_BASE
	{ TIM2, {TIM1, TIM_ITR_8, TIM_ITR_3, TIM_ITR_4} },
#endif
#ifdef TIM3_BASE
	{ TIM3, {TIM1, TIM_ITR_2, TIM_ITR_5, TIM_ITR_4} },
#endif
#ifdef TIM4_BASE
	{ TIM4, {TIM1, TIM_ITR_2, TIM_ITR_3, TIM_ITR_8} },
#endif
#ifdef TIM5_BASE
	{ TIM5, {TIM_ITR_2, TIM_ITR_3, TIM_ITR_4, TIM_ITR_8} },
#endif
#ifdef TIM9_BASE
	{ TIM9, {TIM_ITR_2, TIM_ITR_3, nullptr, nullptr} },
#endif
#ifdef TIM12_BASE
	{ TIM12, {TIM_ITR_4, TIM_ITR_5, nullptr, nullptr} },
#endif
#endif
};

int TIM::FindITR(TIM_TypeDef* source, TIM_TypeDef* slave)
{
	for (const auto& route : itr_table)
		if (route.slave == slave)
			for (int i = 0; source && i < 4; ++i)
				if (route.source[i] == source) return i << TIM_SMCR_TS_Pos;
	return -1;
}
#undef TIM_ITR_2
#undef TIM_ITR_3
#undef TIM_ITR_4
#undef TIM_ITR_5
#undef TIM_ITR_8
#undef TIM_ITR_15
#undef TIM_ITR_21
#undef TIM_ITR_22
#endif
