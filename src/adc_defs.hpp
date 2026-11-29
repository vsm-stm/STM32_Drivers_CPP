/**
 * @file adc_defs.hpp
 * @brief Compile-time ADC instances, pin bindings and register encodings.
 *
 * Included inside ADC_N. A pin must also be bonded out in the selected package.
 * Use ADC_N::_1::instance (or another available instance) in a constinit object.
 * The INn suffix is the hardware ADC input number.
 */

/// Internal ADC sources. Availability depends on the family and ADC instance.
enum class INTERNAL : uint8_t {
	VREFINT,
	TEMP,
	VBAT,
};

#if defined(STM32F4) || defined(STM32F7)
#include "hardware/adc/f4_f7.hpp"
#elif defined(STM32G0)
#include "hardware/adc/g0.hpp"
#elif defined(STM32L0)
#include "hardware/adc/l0.hpp"
#elif defined(STM32G4)
#include "hardware/adc/g4.hpp"
#endif
