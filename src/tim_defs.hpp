/**
 * @file tim_defs.hpp
 * @brief Compile-time TIM instances, pins and DMA routes for the selected family.
 *
 * Use TIM::_N::instance in a constinit object. Verify pin bonding for the
 * selected package. The post-class include exposes the constexpr DMA checks.
 */
#if defined(TIM_DEFS_CPP)
#include "hardware/tim/itr.hpp"
#else
#if defined(TIM_DMA_DEFS)
struct TimDmaRoute { uintptr_t periph; uint8_t channel; DMA_Sx::DMAReq request; };
#endif

#if defined(STM32F4) || defined(STM32F7)
#include "hardware/tim/f4_f7.hpp"
#elif defined(STM32G0)
#include "hardware/tim/g0.hpp"
#elif defined(STM32L0)
#include "hardware/tim/l0.hpp"
#elif defined(STM32G4)
#include "hardware/tim/g4.hpp"
#endif

#if defined(TIM_DMA_DEFS)
#if defined(STM32G0) || defined(STM32G4)
constexpr uint32_t TIM::DmaRequest(uintptr_t timer, uint32_t ch)
{
	for (const auto& route : tim_dma_routes)
		if (route.periph == timer && route.channel == ch) return route.request.ch;
	return 0;
}
#else
constexpr bool TIM::DmaMatches(uintptr_t timer, uint32_t ch, DMAReq req)
{
	if (!req.IsValid() || !DMA_Sx::ValidResource(req.stream)) return false;
	for (const auto& route : tim_dma_routes)
		if (route.periph == timer && route.channel == ch
			&& route.request.stream == req.stream && route.request.ch == req.ch) return true;
	return false;
}
#endif
#endif
#endif

// Previous ITR maps, retained as historical reference only; not compiled.
// // G0 ITR routes remain unsupported pending the HWCounter review.
// const TIM::ITR_Route TIM::itr_table[] = {
// 	{ TIM3, TIM1, 0xFF },
// 	{ TIM1, TIM3, 0xFF },
// };
// #if defined(STM32F4)
// // Existing RM0090 TRGO routes, filtered by actual peripheral availability.
// // F7 routing will be handled in its separate HWCounter review.
// const TIM::ITR_Route TIM::itr_table[] = {
// #if defined(TIM5_BASE) && defined(TIM1_BASE)
// 	{ TIM5, TIM1, 0 },
// #endif
// #if defined(TIM2_BASE) && defined(TIM1_BASE)
// 	{ TIM2, TIM1, 1 },
// #endif
// #if defined(TIM3_BASE) && defined(TIM1_BASE)
// 	{ TIM3, TIM1, 2 },
// #endif
// #if defined(TIM4_BASE) && defined(TIM1_BASE)
// 	{ TIM4, TIM1, 3 },
// #endif
// #if defined(TIM1_BASE) && defined(TIM2_BASE)
// 	{ TIM1, TIM2, 0 },
// #endif
// #if defined(TIM8_BASE) && defined(TIM2_BASE)
// 	{ TIM8, TIM2, 1 },
// #endif
// #if defined(TIM3_BASE) && defined(TIM2_BASE)
// 	{ TIM3, TIM2, 2 },
// #endif
// #if defined(TIM4_BASE) && defined(TIM2_BASE)
// 	{ TIM4, TIM2, 3 },
// #endif
// #if defined(TIM1_BASE) && defined(TIM3_BASE)
// 	{ TIM1, TIM3, 0 },
// #endif
// #if defined(TIM2_BASE) && defined(TIM3_BASE)
// 	{ TIM2, TIM3, 1 },
// #endif
// #if defined(TIM5_BASE) && defined(TIM3_BASE)
// 	{ TIM5, TIM3, 2 },
// #endif
// #if defined(TIM4_BASE) && defined(TIM3_BASE)
// 	{ TIM4, TIM3, 3 },
// #endif
// #if defined(TIM1_BASE) && defined(TIM4_BASE)
// 	{ TIM1, TIM4, 0 },
// #endif
// #if defined(TIM2_BASE) && defined(TIM4_BASE)
// 	{ TIM2, TIM4, 1 },
// #endif
// #if defined(TIM3_BASE) && defined(TIM4_BASE)
// 	{ TIM3, TIM4, 2 },
// #endif
// #if defined(TIM8_BASE) && defined(TIM4_BASE)
// 	{ TIM8, TIM4, 3 },
// #endif
// #if defined(TIM2_BASE) && defined(TIM5_BASE)
// 	{ TIM2, TIM5, 0 },
// #endif
// #if defined(TIM3_BASE) && defined(TIM5_BASE)
// 	{ TIM3, TIM5, 1 },
// #endif
// #if defined(TIM4_BASE) && defined(TIM5_BASE)
// 	{ TIM4, TIM5, 2 },
// #endif
// #if defined(TIM8_BASE) && defined(TIM5_BASE)
// 	{ TIM8, TIM5, 3 },
// #endif
// #if defined(TIM1_BASE) && defined(TIM8_BASE)
// 	{ TIM1, TIM8, 0 },
// #endif
// #if defined(TIM2_BASE) && defined(TIM8_BASE)
// 	{ TIM2, TIM8, 1 },
// #endif
// #if defined(TIM4_BASE) && defined(TIM8_BASE)
// 	{ TIM4, TIM8, 2 },
// #endif
// #if defined(TIM5_BASE) && defined(TIM8_BASE)
// 	{ TIM5, TIM8, 3 },
// #endif
// };
// #endif // STM32F4 ITR routes
