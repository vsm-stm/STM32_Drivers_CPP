/**
 * @file dac.hpp
 * @brief Direct 12-bit DAC output for STM32F4/F7/G0/L0/G4.
 *
 * One object binds one DAC channel for its lifetime. SetUp() configures its
 * analog pin, selects direct buffered output, writes zero and enables the
 * channel. DAC1 uses PA4 and, where available, PA5. On G4 with DAC2, DAC2 CH1
 * uses PA6. Initialize System/RCC first and verify the pin is bonded in the
 * selected package.
 *
 * SetValue() writes a 12-bit right-aligned value: NotInit before SetUp()/after
 * DeInit(), Error for values above 4095 without changing the output, otherwise OK.
 * OK confirms the register write. Analog settling time depends on the device
 * and load.
 *
 * Keep one live object per hardware channel. Copy/move are forbidden. Call
 * DeInit() explicitly before destruction; the destructor does not change hardware.
 * Serialize calls affecting the same channel and shared configuration registers.
 *
 * @code
 *   #include "dac.hpp"
 *
 *   constinit DAC_Module output(DAC_Module::_1::instance, DAC_Module::CHANNEL::CH1); // PA4
 *   // After System/RCC initialization:
 *   if (output.SetUp() == SysInitStatus::InitOK) {
 *       SysStatus written = output.SetValue(2048);
 *       // Check written == SysStatus::OK; allow the analog output to settle.
 *   }
 *   // Later, when the channel is no longer needed:
 *   output.DeInit();
 * @endcode
 */
#ifndef DAC_HPP_
#define DAC_HPP_

#include "system.hpp"
#include "gpio.hpp"

// Change here and rebuild this driver and its consumers.
#ifndef DAC_USE_ATOMIC
#define DAC_USE_ATOMIC 0
#endif

#if DAC_USE_ATOMIC
#define DAC_SET_BIT ATOMIC_SET_BIT
#define DAC_CLEAR_BIT ATOMIC_CLEAR_BIT
#define DAC_MODIFY_REG ATOMIC_MODIFY_REG
#else
#define DAC_SET_BIT SET_BIT
#define DAC_CLEAR_BIT CLEAR_BIT
#define DAC_MODIFY_REG MODIFY_REG
#endif

#if !defined(STM32F4) && !defined(STM32F7) && !defined(STM32G0) && !defined(STM32L0) && !defined(STM32G4)
#error "DAC_Module supports STM32F4/F7/G0/L0/G4 only."
#elif !defined(DAC1)
#error "DAC_Module: the selected STM32 device has no DAC."
#else

class DAC_Module
{
public:
	/// CH2 is rejected during constinit initialization on CH1-only devices.
	enum class CHANNEL
	{
		CH1 = 0,
		CH2
	};

	struct Instance {
		uintptr_t periph, clk_reg;
		uint32_t clk_bit;
		bool has_ch2;
		uint8_t ch1_pin = 4, ch2_pin = 5; ///< Pin numbers on GPIOA. CH2 requires has_ch2.
	};
	struct _1 {
		static constexpr Instance instance {
#ifdef DAC1_BASE
			DAC1_BASE,
#else
			DAC_BASE,
#endif
#if defined(STM32G0)
			RCC_BASE + offsetof(RCC_TypeDef, APBENR1), RCC_APBENR1_DAC1EN,
#elif defined(STM32G4)
			RCC_BASE + offsetof(RCC_TypeDef, AHB2ENR), RCC_AHB2ENR_DAC1EN,
#else
			RCC_BASE + offsetof(RCC_TypeDef, APB1ENR), RCC_APB1ENR_DACEN,
#endif
#if (defined(STM32F4) || defined(STM32L0)) && !defined(DAC_CHANNEL2_SUPPORT)
			false,
#else
			true,
#endif
			4, 5
		};
	};
#if defined(STM32G4) && defined(DAC2)
	struct _2 {
		static constexpr Instance instance {
			DAC2_BASE, RCC_BASE + offsetof(RCC_TypeDef, AHB2ENR), RCC_AHB2ENR_DAC2EN,
			false, 6, 0
		};
	};
#endif

	/**
	 * @brief Bind an instance/channel without accessing hardware.
	 * @param instance DAC_Module::_1::instance or _2::instance on G4 with DAC2.
	 * @param channel CH1 or CH2 as supported by the instance.
	 * Use constinit: the channel is checked during constant initialization.
	 */
	constexpr explicit DAC_Module(const Instance& instance, CHANNEL channel)
		: _instance(instance), ch(channel)
	{
		if (channel != CHANNEL::CH1 && channel != CHANNEL::CH2)
			STM32_CONFIG_ERROR("DAC: invalid channel");
		if (channel == CHANNEL::CH2 && !instance.has_ch2)
			STM32_CONFIG_ERROR("DAC: channel 2 is not available on this device");
	}
	DAC_Module() = delete;
	DAC_Module(const DAC_Module&) = delete;
	DAC_Module(DAC_Module&&) = delete;
	DAC_Module& operator=(const DAC_Module&) = delete;
	DAC_Module& operator=(DAC_Module&&) = delete;
	~DAC_Module() = default;

	/**
	 * @brief Configure buffered, direct 12-bit output, initially zero.
	 * @return InitOK after setup, or InitError for repeated setup or G4 readiness timeout.
	 * G4 uses HCLK to configure the interface and waits up to 2 ms for DACxRDY.
	 * Call from main with SysTick running. A timeout disables the selected channel.
	 * The other channel keeps its settings. The caller allows for analog settling.
	 * Reconfiguration after successful setup requires DeInit().
	 */
	SysInitStatus SetUp();

	/**
	 * @brief Write one 12-bit right-aligned output code.
	 * @return NotInit without successful setup; Error for data > 4095; OK on write.
	 * Error leaves the previous output code unchanged. No clamping is performed.
	 */
	SysStatus SetValue(uint32_t data)
	{
		if (!data_out) return SysStatus::NotInit;
		if (data > 0xFFFU) return SysStatus::Error;
		*data_out = data;
		return SysStatus::OK;
	}

	/**
	 * @brief Disable only this channel and invalidate the data register pointer.
	 * Repeated calls are harmless. Keeps the other channel, DAC/GPIO clocks and
	 * GPIO configuration; the pin remains analog. The disabled output voltage
	 * must not be assumed to retain its previous value.
	 */
	void DeInit();

private:
	volatile uint32_t* data_out = nullptr; ///< Non-null only after successful setup.

protected:
	const Instance& _instance;
	const CHANNEL ch;
};

#endif // Supported family with DAC.
#endif // DAC_HPP_
