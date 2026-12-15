/**
 * @file rcc.cpp
 * @brief Hardware application of the constant clock plan from rcc.hpp.
 *
 * System::WaitBits uses the running SysTick; it is not an instruction-count delay.
 * One attempt is allowed per reset. Failures return InitError without pretending
 * to restore a complete clock tree. No peripheral setup or dynamic retuning here.
 */
#include "rcc.hpp"

uint32_t ClockSystem::HSESrcClk{0U};

namespace {
using namespace RCCDefs;
bool init_started = false;

// Replace the complete latency field in one write, then confirm readback.
// Apply calls this before an increase of HCLK and after a decrease.
bool SetLatency(uint32_t latency)
{
	const uint32_t value = latency << FLASH_ACR_LATENCY_Pos;
	FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY_Msk) | value;
	return System::WaitBits(FLASH->ACR, FLASH_ACR_LATENCY_Msk, value, FLASH_TIMEOUT_MS);
}

// F4/F7 VOS is programmed with PLL off and acknowledged after PLL starts.
// On G0/L0/G4 VOS readiness is independent of PLL.
void SetPowerScale(uint32_t vos)
{
#if defined(STM32G0)
	RCC->APBENR1 |= RCC_APBENR1_PWREN;
	(void)RCC->APBENR1;
	PWR->CR1 = (PWR->CR1 & ~PWR_CR1_VOS_Msk) | vos;
#elif defined(STM32G4)
	RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
	(void)RCC->APB1ENR1;
	PWR->CR1 = (PWR->CR1 & ~PWR_CR1_VOS_Msk) | vos;
#elif defined(STM32F7)
	RCC->APB1ENR |= RCC_APB1ENR_PWREN;
	(void)RCC->APB1ENR;
	PWR->CR1 = (PWR->CR1 & ~PWR_CR1_VOS_Msk) | vos;
#else
	RCC->APB1ENR |= RCC_APB1ENR_PWREN;
	(void)RCC->APB1ENR;
	// F4 uses one/two VOS bits; L0 uses its explicitly selected voltage range.
	PWR->CR = (PWR->CR & ~PWR_CR_VOS_Msk) | vos;
#endif
}

// Voltage-scale acknowledgement and, when requested, the two overdrive stages.
// F4/F7 call this after PLL enable; G0/L0/G4 check VOSF independently.
bool WaitPower(bool overdrive)
{
#if defined(STM32G0) || defined(STM32G4)
	(void)overdrive;
	return System::WaitBits(PWR->SR2, PWR_SR2_VOSF, 0U, POWER_TIMEOUT_MS);
#elif defined(STM32L0)
	(void)overdrive;
	return System::WaitBits(PWR->CSR, PWR_CSR_VOSF, 0U, POWER_TIMEOUT_MS);
#elif defined(STM32F7)
	if (!System::WaitBits(PWR->CSR1, PWR_CSR1_VOSRDY, PWR_CSR1_VOSRDY, POWER_TIMEOUT_MS)) return false;
	if (overdrive) {
		PWR->CR1 |= PWR_CR1_ODEN;
		if (!System::WaitBits(PWR->CSR1, PWR_CSR1_ODRDY, PWR_CSR1_ODRDY, POWER_TIMEOUT_MS)) return false;
		PWR->CR1 |= PWR_CR1_ODSWEN;
		if (!System::WaitBits(PWR->CSR1, PWR_CSR1_ODSWRDY, PWR_CSR1_ODSWRDY, POWER_TIMEOUT_MS)) return false;
	}
	return true;
#else
	if (!System::WaitBits(PWR->CSR, PWR_CSR_VOSRDY, PWR_CSR_VOSRDY, POWER_TIMEOUT_MS)) return false;
#ifdef PWR_CR_ODEN
	if (overdrive) {
		PWR->CR |= PWR_CR_ODEN;
		if (!System::WaitBits(PWR->CSR, PWR_CSR_ODRDY, PWR_CSR_ODRDY, POWER_TIMEOUT_MS)) return false;
		PWR->CR |= PWR_CR_ODSWEN;
		if (!System::WaitBits(PWR->CSR, PWR_CSR_ODSWRDY, PWR_CSR_ODSWRDY, POWER_TIMEOUT_MS)) return false;
	}
#else
	(void)overdrive;
#endif
	return true;
#endif
}

// Enable only the oscillator required by the prepared source. LSE temporarily
// unlocks backup-domain writes and restores the previous DBP permission.
bool EnableSource(const Prepared& config, ClockSystem::HSEMode hse_mode)
{
	if (config.hse != 0U) {
		const uint32_t bypass = hse_mode == ClockSystem::HSEMode::Bypass ? RCC_CR_HSEBYP : 0U;
		// HSEBYP is writable only while HSE is off. Keep a matching bootloader clock running.
		if ((RCC->CR & RCC_CR_HSEBYP) != bypass) {
			if (RCC->CR & (RCC_CR_HSEON | RCC_CR_HSERDY)) return false;
			RCC->CR = (RCC->CR & ~RCC_CR_HSEBYP) | bypass;
		}
		RCC->CR |= RCC_CR_HSEON;
		return System::WaitBits(RCC->CR, RCC_CR_HSERDY, RCC_CR_HSERDY, HSE_TIMEOUT_MS);
	}
#if defined(STM32L0)
	if (config.source == ClockSystem::SystemClockSource::MSI) {
		RCC->CR |= RCC_CR_MSION;
		return System::WaitBits(RCC->CR, RCC_CR_MSIRDY, RCC_CR_MSIRDY, MSI_TIMEOUT_MS);
	}
#endif
#if defined(STM32G0)
	if (config.source == ClockSystem::SystemClockSource::LSI) {
		RCC->CSR |= RCC_CSR_LSION;
		return System::WaitBits(RCC->CSR, RCC_CSR_LSIRDY, RCC_CSR_LSIRDY, LSI_TIMEOUT_MS);
	}
	if (config.source == ClockSystem::SystemClockSource::LSE) {
		RCC->APBENR1 |= RCC_APBENR1_PWREN;
		(void)RCC->APBENR1;
		const bool was_unlocked = (PWR->CR1 & PWR_CR1_DBP) != 0U;
		PWR->CR1 |= PWR_CR1_DBP;
		if (!System::WaitBits(PWR->CR1, PWR_CR1_DBP, PWR_CR1_DBP, POWER_TIMEOUT_MS)) {
			if (!was_unlocked) PWR->CR1 &= ~PWR_CR1_DBP;
			return false;
		}
		RCC->BDCR |= RCC_BDCR_LSEON;
		const bool ready = System::WaitBits(RCC->BDCR, RCC_BDCR_LSERDY, RCC_BDCR_LSERDY, LSE_TIMEOUT_MS);
		if (!was_unlocked) PWR->CR1 &= ~PWR_CR1_DBP;
		return ready;
	}
#endif
#if defined(STM32L0)
	// L0 starts from MSI. Enable HSI for direct SYSCLK or the PLL input.
	RCC->CR |= RCC_CR_HSION;
	if (!System::WaitBits(RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY, HSI_TIMEOUT_MS)) return false;
	RCC->CR &= ~RCC_CR_HSIDIVEN;
	return System::WaitBits(RCC->CR, RCC_CR_HSIDIVF, 0U, HSI_TIMEOUT_MS);
#else
	// System::Init() starts on HSI16.
	return true;
#endif
}
}

/**
 * @brief Apply a compile-time validated plan, retaining unrelated RCC fields.
 * Switch only the SW field, confirm SWS, then immediately restart SysTick with
 * the final HCLK before any later timed wait. TIMPRE is forced to the x1/x2
 * rule used by Prepare(), so the published timer clocks match hardware.
 */
SysInitStatus ClockSystem::Apply(const Prepared& config, HSEMode hse_mode)
{
	using namespace RCCDefs;
	// One attempt per reset, shared by every Init<config>() specialization.
	if (init_started) return SysInitStatus::InitError;
	init_started = true;

	if (!EnableSource(config, hse_mode)) return SysInitStatus::InitError;
#if defined(STM32L0)
	// Also stop an unused inherited PLL before lowering its allowed VCO voltage range.
	{
#else
	if (config.pll) {
#endif
		// System::Init() selected the reset source; an old, unused PLL may be on.
		RCC->CR &= ~RCC_CR_PLLON;
		if (!System::WaitBits(RCC->CR, RCC_CR_PLLRDY, 0U, PLL_TIMEOUT_MS)) return SysInitStatus::InitError;
	}
#if defined(STM32L0)
	SetPowerScale(config.vos);
	if (!WaitPower(false)) return SysInitStatus::InitError;
#elif defined(STM32G0) || defined(STM32G4)
	SetPowerScale(VOS_VALUE);
	if (!WaitPower(false)) return SysInitStatus::InitError;
#if defined(STM32G4)
	if (config.boost) PWR->CR5 &= ~PWR_CR5_R1MODE;
	else PWR->CR5 |= PWR_CR5_R1MODE;
#endif
#else
	if (config.pll) SetPowerScale(VOS_VALUE);
#endif
	if (config.pll) {
		// Preserve reserved bits and fields not present on this device.
#if defined(STM32L0)
		RCC->CFGR = (RCC->CFGR & ~PLL_MASK) | config.pll_word;
#else
		RCC->PLLCFGR = (RCC->PLLCFGR & ~PLL_MASK) | config.pll_word;
#endif
		RCC->CR |= RCC_CR_PLLON;
		if (!System::WaitBits(RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY, PLL_TIMEOUT_MS)) return SysInitStatus::InitError;
#if defined(STM32F4) || defined(STM32F7)
		if (!WaitPower(config.overdrive)) return SysInitStatus::InitError;
#endif
	}

	const uint32_t old_latency = (FLASH->ACR & FLASH_ACR_LATENCY_Msk) >> FLASH_ACR_LATENCY_Pos;
	if (config.latency > old_latency && !SetLatency(config.latency)) return SysInitStatus::InitError;

	// Apply dividers on the reset source: MSI range 5 on L0, HSI16 elsewhere.
#if defined(STM32G4)
	RCC->CFGR = (RCC->CFGR & ~BUS_MASK) | config.switch_bus_word;
#else
	RCC->CFGR = (RCC->CFGR & ~BUS_MASK) | config.bus_word;
#endif
	if (System::SystemCoreClock != config.boot_hclk) {
		System::SystemCoreClock = config.boot_hclk;
		if (System::InitTicks(config.boot_ticks) != SysInitStatus::InitOK) return SysInitStatus::InitError;
	}

#if defined(STM32L0)
	if (config.source == SystemClockSource::MSI) {
		// MSI is already SYSCLK: changing its range changes HCLK immediately.
		RCC->ICSCR = (RCC->ICSCR & ~RCC_ICSCR_MSIRANGE_Msk) | config.msi_range;
		System::SystemCoreClock = config.hclk;
		if (System::InitTicks(config.ticks) != SysInitStatus::InitOK) return SysInitStatus::InitError;
	}
#endif
	// Enforce the APB timer x1/x2 rule used by the compile-time calculations.
#if defined(RCC_DCKCFGR1_TIMPRE)
	RCC->DCKCFGR1 &= ~RCC_DCKCFGR1_TIMPRE;
#elif defined(RCC_DCKCFGR_TIMPRE)
	RCC->DCKCFGR &= ~RCC_DCKCFGR_TIMPRE;
#endif
	const uint32_t sw = static_cast<uint32_t>(config.source);
	const uint32_t sws = (sw >> RCC_CFGR_SW_Pos) << RCC_CFGR_SWS_Pos;
	RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_Msk) | sw;
	if (!System::WaitBits(RCC->CFGR, RCC_CFGR_SWS_Msk, sws, SWITCH_TIMEOUT_MS)) return SysInitStatus::InitError;

#if defined(STM32G4)
	if (config.switch_bus_word != config.bus_word) {
		// PLL first supplies HCLK /2; keep ticks correct before returning to /1.
		System::SystemCoreClock = config.switch_hclk;
		if (System::InitTicks(config.switch_ticks) != SysInitStatus::InitOK) return SysInitStatus::InitError;
		RCC->CFGR = (RCC->CFGR & ~BUS_MASK) | config.bus_word;
	}
#endif
	// Restart SysTick immediately after the actual source switch, before late waits.
	System::SystemCoreClock = config.hclk;
	if (System::InitTicks(config.ticks) != SysInitStatus::InitOK) return SysInitStatus::InitError;
	System::APB1BusClock = config.apb1;
	System::APB2BusClock = config.apb2;
	System::TIMxAPB1Clock = config.tim1;
	System::TIMxAPB2Clock = config.tim2;
	HSESrcClk = config.hse;

	if (config.latency < old_latency && !SetLatency(config.latency)) return SysInitStatus::InitError;
	return SysInitStatus::InitOK;
}
