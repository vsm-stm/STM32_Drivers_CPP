/**
 * @file lcd.hpp
 * @brief Segment LCD on STM32L053, L063, L073 and L083.
 *
 * A glyph is specific to the glass. Keep the table in the application.
 * Example with four COM lines and two adjacent SEG lines per digit.
 * Each row below contains the SEG bits for COM0, COM1, COM2 and COM3.
 * The low bit on COM3 is reserved for an independent symbol.
 *
 * @code
 *   // STM32L073RB, COM0..3 and SEG0..3
 *   inline constinit PIN lcd_pins[] = {
 *       PIN(GPIOA_BASE, 8), PIN(GPIOA_BASE, 9), PIN(GPIOA_BASE, 10), PIN(GPIOB_BASE, 9),
 *       PIN(GPIOA_BASE, 1), PIN(GPIOA_BASE, 2), PIN(GPIOA_BASE, 3), PIN(GPIOA_BASE, 6)
 *   };
 *   using Display = LCD_Module<lcd_pins>;
 *   constexpr Display::Config lcd_config{
 *       .clock = Display::Clock::LSI, .duty = Display::Duty::Quarter,
 *       .bias = Display::Bias::Third, .ps = 3, .div = 2, .cc = 2, .dead = 3, .pon = 7
 *   };
 *   constexpr uint8_t LCD_Digits[10][4] = {
 *       // RAM0 RAM2 RAM4 RAM6
 *       {0x03, 0x01, 0x03, 0x02}, // 0
 *       {0x02, 0x00, 0x02, 0x00}, // 1
 *       {0x03, 0x02, 0x01, 0x02}, // 2
 *       {0x03, 0x02, 0x02, 0x02}, // 3
 *       {0x02, 0x03, 0x02, 0x00}, // 4
 *       {0x01, 0x03, 0x02, 0x02}, // 5
 *       {0x01, 0x03, 0x03, 0x02}, // 6
 *       {0x03, 0x00, 0x02, 0x00}, // 7
 *       {0x03, 0x03, 0x03, 0x02}, // 8
 *       {0x03, 0x03, 0x02, 0x02}  // 9
 *   };
 *   constexpr uint8_t masks[] = {3, 3, 3, 2};
 *   // In main after System::Init(), configure the pins and publish both digits.
 *   if (Display::SetUp<lcd_config>() == SysInitStatus::InitOK &&
 *       Display::SetDigits(0, LCD_Digits[1], masks) == SysStatus::OK &&
 *       Display::SetDigits(2, LCD_Digits[2], masks) == SysStatus::OK)
 *       Display::Update();
 * @endcode
 *
 * See LCD.md for PS, DIV, bias, contrast, drive strength and blink timing.
 */
#ifndef LCD_HPP_
#define LCD_HPP_

#include "system.hpp"
#include "gpio.hpp"

#if !defined(STM32L0) || !defined(LCD_BASE)
#error "LCD_Module requires an STM32L0 with a segment LCD controller"
#else

/// All pin lists refer to the same hardware controller and display RAM.
class LCD_Controller
{
public:
	LCD_Controller() = delete;
	enum class Clock : uint32_t { Existing = 0, LSE = RCC_CSR_RTCSEL_LSE, LSI = RCC_CSR_RTCSEL_LSI };
	/// DUTY selects how many common lines are active. BIAS follows the glass specification.
	enum class Duty : uint8_t { Static, Half, Third, Quarter, Eighth };
	enum class Bias : uint8_t { Quarter, Half, Third };
	enum class Blink : uint8_t { Off, Seg0Com0, Seg0, All };

	/// Field codes, not physical divisors. See LCD.md for calculations and tuning.
	struct Config {
		Clock clock = Clock::Existing;
		Duty duty;
		Bias bias;
		bool external_vlcd = false;  ///< Use the voltage on VLCD instead of the internal converter.
		bool mux_seg = false;        ///< Segment remapping on category 5 devices.
		uint8_t ps = 0;              ///< 0..15 selects LCDCLK / 2^PS.
		uint8_t div = 0;             ///< 0..15 selects ck_ps / (16 + DIV).
		uint8_t cc = 0;              ///< Internal VLCD level 0..7.
		uint8_t dead = 0;            ///< 0..7 phase periods at VSS.
		uint8_t pon = 0;             ///< High-drive duration, 0..7 ck_ps ticks.
		bool hd = false;             ///< Permanent high drive, requires PON = 1.
		Blink blink = Blink::Off;
		uint8_t blinkf = 0;          ///< 0..7 selects ck_div / 2^(BLINKF + 3).
		bool sofie = false;          ///< Start of frame interrupt.
		bool uddie = false;          ///< Display update done interrupt.
	};

	/**
	 * @brief Write one glyph at first_seg, leaving other elements untouched.
	 * Row i is COMi. Bit b in masks[i] selects SEG(first_seg + b).
	 * The two arrays have one byte per active COM. Zero masks skip a COM.
	 * @return NotInit, Busy while UDR is set, Error for invalid geometry, or OK.
	 * Call Update() once after writing all digits. Serialize all writes in main.
	 */
	template<size_t N>
	static SysStatus SetDigits(uint32_t first_seg, const uint8_t (&glyph)[N], const uint8_t (&masks)[N])
	{
		static_assert(N == 1 || N == 2 || N == 3 || N == 4 || N == 8, "LCD: invalid COM count");
		return WriteGlyph(first_seg, glyph, masks, N);
	}

	/// Request a frame transfer. OK means accepted. UDR protects RAM until completion.
	static SysStatus Update();

protected:
	static SysInitStatus PrepareClock(Clock clock);
	static SysInitStatus Apply(uint32_t cr, uint32_t fcr, uint8_t commons);

private:
	static SysStatus WriteGlyph(uint32_t first_seg, const uint8_t* glyph, const uint8_t* masks, uint8_t rows);
	static inline uint8_t _commons = 0;
	static inline uint8_t _segments = 0;
};

/// Bind the application's COM/SEG array by reference. No display object is required.
template<auto& Pins>
class LCD_Module final : public LCD_Controller
{
public:
	/**
	 * @brief Configure all COM/SEG pins as AF1 push-pull at low speed and enable LCD.
	 * @pre Call from main after System::Init() with a running SysTick.
	 * @return InitError on repeated setup, pin error, missing clock, RTC conflict or timeout.
	 * The RTC/LCD source is never reset. Existing requires a ready selected clock.
	 */
	template<Config cfg>
	static SysInitStatus SetUp()
	{
		static_assert(cfg.clock == Clock::Existing || cfg.clock == Clock::LSI || cfg.clock == Clock::LSE,
			"LCD: invalid clock source");
		static_assert(static_cast<unsigned>(cfg.duty) <= 4, "LCD: invalid DUTY");
		static_assert(static_cast<unsigned>(cfg.bias) <= 2, "LCD: invalid BIAS");
#if defined(STM32L053xx) || defined(STM32L063xx)
		static_assert(!cfg.mux_seg, "LCD: MUX_SEG requires a category 5 device");
#endif
		static_assert(cfg.ps <= 15, "LCD: PS must be 0..15");
		static_assert(cfg.div <= 15, "LCD: DIV must be 0..15");
		static_assert(cfg.cc <= 7, "LCD: CC must be 0..7");
		static_assert(cfg.dead <= 7, "LCD: DEAD must be 0..7");
		static_assert(cfg.pon <= 7, "LCD: PON must be 0..7");
		static_assert(!cfg.hd || cfg.pon == 1, "LCD: HD requires PON = 1");
		static_assert(static_cast<unsigned>(cfg.blink) <= 3, "LCD: invalid BLINK");
		static_assert(cfg.blinkf <= 7, "LCD: BLINKF must be 0..7");

		constexpr uint32_t cr = (static_cast<uint32_t>(cfg.duty) << LCD_CR_DUTY_Pos)
			| (static_cast<uint32_t>(cfg.bias) << LCD_CR_BIAS_Pos)
			| (cfg.external_vlcd ? LCD_CR_VSEL : 0U)
			| (cfg.mux_seg ? LCD_CR_MUX_SEG : 0U);
		constexpr uint32_t fcr = (cfg.ps << LCD_FCR_PS_Pos) | (cfg.div << LCD_FCR_DIV_Pos)
			| (cfg.cc << LCD_FCR_CC_Pos) | (cfg.dead << LCD_FCR_DEAD_Pos)
			| (cfg.pon << LCD_FCR_PON_Pos) | (cfg.hd ? LCD_FCR_HD : 0U)
			| (static_cast<uint32_t>(cfg.blink) << LCD_FCR_BLINK_Pos)
			| (cfg.blinkf << LCD_FCR_BLINKF_Pos)
			| (cfg.sofie ? LCD_FCR_SOFIE : 0U) | (cfg.uddie ? LCD_FCR_UDDIE : 0U);

		constexpr uint8_t commons[] = {1, 2, 3, 4, 8};
		if (PrepareClock(cfg.clock) != SysInitStatus::InitOK) return SysInitStatus::InitError;
		for (auto& pin : Pins)
			if (pin.SetUp(PIN::TYPE::AF_PushPull, PIN::OUTPUT_SPEED::Low, 1) != SysInitStatus::InitOK)
				return SysInitStatus::InitError;
		return Apply(cr, fcr, commons[static_cast<unsigned>(cfg.duty)]);
	}
};

#endif
#endif // LCD_HPP_
