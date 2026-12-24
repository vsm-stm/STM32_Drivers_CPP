/**
 * @file lcd.cpp
 * @brief STM32L0 segment LCD setup and nonblocking display RAM updates.
 */
#include "lcd.hpp"

#if defined(STM32L0) && defined(LCD_BASE)

static constexpr uint32_t timeout_ms = 1000;

SysInitStatus LCD_Controller::PrepareClock(Clock clock)
{
	if (_commons) return SysInitStatus::InitError;

	const uint32_t csr = RCC->CSR;
	const uint32_t selected = csr & RCC_CSR_RTCSEL;
	const uint32_t requested = static_cast<uint32_t>(clock);
	if (clock == Clock::Existing) {
		if (!selected || (selected == RCC_CSR_RTCSEL_LSI && !(csr & RCC_CSR_LSIRDY))
			|| (selected == RCC_CSR_RTCSEL_LSE && !(csr & RCC_CSR_LSERDY))
			|| (selected == RCC_CSR_RTCSEL_HSE && !(RCC->CR & RCC_CR_HSERDY)))
			return SysInitStatus::InitError;
	} else if (selected && selected != requested) {
		return SysInitStatus::InitError; // Changing RTCSEL would reset the backup domain.
	}

	SET_BIT(RCC->APB1ENR, RCC_APB1ENR_PWREN);
	(void)RCC->APB1ENR;
	if (clock != Clock::Existing) {
		const bool lse = clock == Clock::LSE;
		const uint32_t ready = lse ? RCC_CSR_LSERDY : RCC_CSR_LSIRDY;
		const bool locked = !(PWR->CR & PWR_CR_DBP);
		SET_BIT(PWR->CR, PWR_CR_DBP);
		if (!System::WaitBits(PWR->CR, PWR_CR_DBP, PWR_CR_DBP, timeout_ms))
			return SysInitStatus::InitError;
		SET_BIT(RCC->CSR, (lse ? RCC_CSR_LSEON : RCC_CSR_LSION));
		const bool running = System::WaitBits(RCC->CSR, ready, ready, lse ? LSE_STARTUP_TIMEOUT : timeout_ms);
		if (running && !selected) SET_BIT(RCC->CSR, requested);
		if (locked) CLEAR_BIT(PWR->CR, PWR_CR_DBP);
		if (!running || (RCC->CSR & RCC_CSR_RTCSEL) != requested) return SysInitStatus::InitError;
	}

	CLEAR_BIT(PWR->CR, PWR_CR_ULP);
	return SysInitStatus::InitOK;
}

SysInitStatus LCD_Controller::Apply(uint32_t cr, uint32_t fcr, uint8_t commons)
{
	SET_BIT(RCC->APB1ENR, RCC_APB1ENR_LCDEN);
	(void)RCC->APB1ENR;
	SET_BIT(RCC->APB1RSTR, RCC_APB1RSTR_LCDRST);
	CLEAR_BIT(RCC->APB1RSTR, RCC_APB1RSTR_LCDRST);

	LCD->CR = cr;
	LCD->FCR = fcr;
	if (!System::WaitBits(LCD->SR, LCD_SR_FCRSR, LCD_SR_FCRSR, timeout_ms))
		return SysInitStatus::InitError;

	LCD->CR = cr | LCD_CR_LCDEN;
	const uint32_t ready = LCD_SR_ENS | ((cr & LCD_CR_VSEL) ? 0U : LCD_SR_RDY);
	if (!System::WaitBits(LCD->SR, ready, ready, timeout_ms)) {
		LCD->CR = cr;
		return SysInitStatus::InitError;
	}

	// In 1/8 duty, four segment outputs become COM4..7.
#if defined(STM32L053xx) || defined(STM32L063xx)
	_segments = commons == 8 ? 28 : 32;
#else
	_segments = commons == 8 || (cr & LCD_CR_MUX_SEG) ? 48 : 52;
#endif
	_commons = commons;
	return SysInitStatus::InitOK;
}

SysStatus LCD_Controller::WriteGlyph(uint32_t first_seg, const uint8_t* glyph, const uint8_t* masks, uint8_t rows)
{
	if (!_commons) return SysStatus::NotInit;
	if (LCD->SR & LCD_SR_UDR) return SysStatus::Busy;
	if (rows != _commons || first_seg >= _segments) return SysStatus::Error;

	// Check the entire glyph before touching RAM when close to the last SEG.
	const uint32_t available = _segments - first_seg;
	if (available < 8) {
		for (unsigned i = 0; i < rows; ++i)
			if (masks[i] >> available) return SysStatus::Error;
	}

	const unsigned shift = first_seg & 31U;
	for (unsigned i = 0; i < rows; ++i) {
		const uint32_t mask = masks[i];
		if (!mask) continue;
		const uint32_t bits = glyph[i] & mask;
		const unsigned word = 2 * i + (first_seg >> 5);
		MODIFY_REG(LCD->RAM[word], mask << shift, bits << shift);
		// A glyph starting near SEG31 can cross into the second word of this COM.
		if (shift > 24 && (mask >> (32 - shift)))
			MODIFY_REG(LCD->RAM[word + 1], mask >> (32 - shift), bits >> (32 - shift));
	}
	return SysStatus::OK;
}

SysStatus LCD_Controller::Update()
{
	if (!_commons) return SysStatus::NotInit;
	if (LCD->SR & LCD_SR_UDR) return SysStatus::Busy;
	LCD->SR = LCD_SR_UDR;
	return SysStatus::OK;
}

#endif
