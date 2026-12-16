/**
 * @file lcd.cpp
 * @brief Nonblocking STM32L0 segment LCD RAM writes and frame updates.
 */
#include "lcd.hpp"

#if defined(STM32L0) && defined(LCD_BASE)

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

	auto* ram = &LCD->RAM[first_seg >> 5];
	const unsigned shift = first_seg & 31U;
	for (unsigned i = 0; i < rows; ++i) {
		const uint32_t mask = masks[i];
		if (!mask) continue;
		const uint32_t bits = glyph[i] & mask;
		MODIFY_REG(ram[2 * i], mask << shift, bits << shift);
#if defined(STM32L073xx) || defined(STM32L083xx)
		// A glyph starting near SEG31 can cross into the second word of this COM.
		if (shift > 24 && (mask >> (32 - shift)))
			MODIFY_REG(ram[2 * i + 1], mask >> (32 - shift), bits >> (32 - shift));
#endif
	}
	return SysStatus::OK;
}

SysStatus LCD_Controller::SetSegment(uint32_t com, uint32_t seg, bool on)
{
	if (!_commons) return SysStatus::NotInit;
	if (LCD->SR & LCD_SR_UDR) return SysStatus::Busy;
	if (com >= _commons || seg >= _segments) return SysStatus::Error;

	const uint32_t mask = 1U << (seg & 31U);
	MODIFY_REG(LCD->RAM[2 * com + (seg >> 5)], mask, (on ? mask : 0U));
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
