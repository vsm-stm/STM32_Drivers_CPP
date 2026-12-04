#ifndef FDCAN_HPP
#define FDCAN_HPP

#include "gpio.hpp"
#include "irq_registry.hpp"
#include "rcc.hpp"
#include <span>

#if !defined(FDCAN1_BASE) || (!defined(STM32G0) && !defined(STM32G4))
#error "FDCAN requires an STM32G0/G4 device with an FDCAN controller"
#else

/** Classic CAN and CAN FD on STM32G0/G4. See FDCAN.md. */
class FDCAN
{
public:
	struct Instance {
		uintptr_t base;
		IRQn_Type irq0, irq1;
		uint8_t index;
	};

#include "fdcan_defs.hpp"

	enum class Fifo : uint8_t { FIFO0, FIFO1 };
	enum class Format : uint8_t { Classic, FD, FD_BRS };
	enum class Mode : uint8_t { Normal, ListenOnly, Loopback, SilentLoopback };
	enum class IRQ : uint32_t {
		None = 0,
		Rx0 = FDCAN_IE_RF0NE | FDCAN_IE_RF0LE,
		Rx1 = FDCAN_IE_RF1NE | FDCAN_IE_RF1LE,
		Tx = FDCAN_IE_TEFNE | FDCAN_IE_TEFLE,
		Error = FDCAN_IE_MRAFE | FDCAN_IE_ELOE | FDCAN_IE_EPE | FDCAN_IE_EWE
			| FDCAN_IE_BOE | FDCAN_IE_WDIE | FDCAN_IE_PEAE | FDCAN_IE_PEDE
	};
	friend constexpr IRQ operator|(IRQ a, IRQ b)
	{
		return static_cast<IRQ>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
	}

	struct Frame {
		uint32_t id = 0;
		uint8_t length = 0;
		Format format = Format::Classic;
		bool extended = false;
		bool remote = false;  ///< Classic CAN only. length is the requested size.
		alignas(uint32_t) uint8_t data[64]; ///< Only the first length bytes of a data frame are used.
	};

	/// One hardware mask filter, with ordinary CAN IDs and an explicit destination FIFO.
	struct Filter {
		uint32_t id;
		uint32_t mask;
		Fifo fifo = Fifo::FIFO0;
		bool extended = false;
	};

	/// Unencoded prescaler and segment lengths. Bit time is 1 + bs1 + bs2 quanta.
	struct Timing {
		uint16_t prescaler = 0;
		uint16_t bs1 = 0;
		uint8_t bs2 = 0;
		uint8_t sjw = 1;
	};

	enum class ClockSource : uint8_t { PCLK1, HSE, PLLQ };
	struct Clock {
		uint32_t pclk_hz, fdcan_hz, hse_hz, pll_config;
		ClockSource source;
		uint8_t divider_code;
		constexpr bool operator==(const Clock&) const = default;
	};

	/// Prepare the clock shared by all instances. Divider is 1 or an even number from 2 to 30.
	template<ClockSystem::Config clocks>
	static consteval Clock CalcClock(ClockSource source = ClockSource::PCLK1, uint8_t divider = 1)
	{
		constexpr uint32_t pclk = ClockSystem::GetAPB1Clock<clocks>();
		if (!divider || divider > 30 || (divider != 1 && divider % 2))
			STM32_CONFIG_ERROR("FDCAN: invalid clock divider");

		Clock result{pclk, 0, 0, 0, source, static_cast<uint8_t>(divider / 2)};
		uint64_t numerator = 0;
		uint32_t denominator = divider;
		if (source == ClockSource::HSE) {
			if (!RCCDefs::ValidateHSE(clocks.HSE_Clk))
				STM32_CONFIG_ERROR("FDCAN: set the HSE frequency in the RCC configuration");
			numerator = result.hse_hz = clocks.HSE_Clk;
		} else {
			uint64_t input = 0;
			RCCDefs::Prepared prepared{};
			RCCDefs::PrepareSource(clocks, prepared, input);
			numerator = input;
			result.hse_hz = prepared.hse;
			if (prepared.pll) {
				numerator *= clocks.PLLCfgr.PLL_N;
				denominator *= clocks.PLLCfgr.PLL_M;
			}
			if (source == ClockSource::PLLQ && prepared.pll) {
				denominator *= clocks.PLLCfgr.PLL_Q;
				result.pll_config = RCCDefs::EncodePLL(clocks.PLLCfgr) & PLLQMask;
			} else if (source == ClockSource::PCLK1) {
				if (prepared.pll) denominator *= clocks.PLLCfgr.PLL_R;
				denominator *= RCCDefs::AHBDivisor(clocks.BusDiv.AHB_div)
					* RCCDefs::APBDivisor(clocks.BusDiv.APB1_div);
			} else {
				STM32_CONFIG_ERROR("FDCAN: PLLQ requires the RCC PLL configuration");
			}
		}
		if (!numerator || !denominator || numerator % denominator || numerator / denominator > pclk)
			STM32_CONFIG_ERROR("FDCAN: clock after division must be integral and at most PCLK1");
		result.fdcan_hz = static_cast<uint32_t>(numerator / denominator);
		return result;
	}

	/// Exact nominal or data bitrate. Sample point is in per mille. Zero prescaler means no solution.
	static consteval Timing CalcTiming(uint32_t hz, uint32_t bitrate, bool data = false,
		uint32_t sample_point = 0, bool tdc = false)
	{
		const uint32_t max1 = data ? 32u : 256u;
		const uint32_t max2 = data ? 16u : 128u;
		const uint32_t max_prescaler = data ? (tdc ? 2u : 32u) : 512u;
		if (!sample_point) sample_point = data ? 800u : 875u;
		Timing best;
		if (!bitrate || bitrate > (data ? 8000000u : 1000000u) || hz % bitrate || sample_point >= 1000)
			return best;
		const uint32_t cycles = hz / bitrate;
		uint32_t best_error = 0, best_quanta = 0;
		for (uint32_t quanta = 3; quanta <= 1 + max1 + max2; ++quanta) {
			const uint32_t prescaler = cycles / quanta;
			if (!prescaler || prescaler > max_prescaler || prescaler * quanta != cycles) continue;
			const uint32_t lower = quanta > 2 + max2 ? quanta - 1 - max2 : 1;
			const uint32_t upper = quanta - 2 < max1 ? quanta - 2 : max1;
			const uint32_t target = sample_point * quanta;
			uint32_t bs1 = (target + 500u) / 1000u;
			if (bs1) --bs1;
			if (bs1 < lower) bs1 = lower;
			if (bs1 > upper) bs1 = upper;
			const uint32_t actual = (1 + bs1) * 1000u;
			const uint32_t error = actual > target ? actual - target : target - actual;
			if (best_quanta && error * best_quanta > best_error * quanta) continue;
			best = {static_cast<uint16_t>(prescaler), static_cast<uint16_t>(bs1),
				static_cast<uint8_t>(quanta - 1 - bs1), 1};
			best_quanta = quanta;
			best_error = error;
		}
		return best;
	}

	/// A nonzero data bitrate enables CAN FD with optional BRS. tdco is in minimum time quanta.
	template<Clock clock, uint32_t bitrate, uint32_t data_bitrate = 0, uint8_t tdco = 0>
	SysInitStatus SetUp(std::span<const Filter> filters = {}, Mode mode = Mode::Normal, IRQ irq = IRQ::None)
	{
		constexpr Timing nominal = CalcTiming(clock.fdcan_hz, bitrate);
		constexpr Timing data = CalcTiming(clock.fdcan_hz, data_bitrate, true, 0, tdco != 0);
		static_assert(nominal.prescaler, "FDCAN: no exact nominal bitrate; supply manual timings");
		static_assert(!data_bitrate || data.prescaler, "FDCAN: no exact data bitrate; supply manual timings");
		return SetUp<clock, nominal, data, tdco>(filters, mode, irq);
	}

	/// Omit the data timing for Classic CAN. Supply both timings for FD and BRS.
	template<Clock clock, Timing nominal, Timing data = {}, uint8_t tdco = 0>
	SysInitStatus SetUp(std::span<const Filter> filters = {}, Mode mode = Mode::Normal, IRQ irq = IRQ::None)
	{
		static_assert(ValidTiming(nominal, false), "FDCAN: invalid nominal prescaler or segments");
		constexpr bool fd = data.prescaler != 0;
		static_assert(fd ? ValidTiming(data, true) : (!data.bs1 && !data.bs2),
			"FDCAN: invalid data prescaler or segments");
		static_assert(clock.fdcan_hz != 0 && clock.fdcan_hz <= clock.pclk_hz
			&& clock.fdcan_hz <= uint64_t(BitClocks(nominal)) * 1000000u,
			"FDCAN: invalid clock or nominal bitrate greater than 1 Mbit/s");
		static_assert(!fd || (clock.fdcan_hz <= uint64_t(BitClocks(data)) * 8000000u
			&& BitClocks(data) <= BitClocks(nominal)), "FDCAN: invalid data bitrate");
		static_assert(tdco <= 127 && (!tdco || (fd && data.prescaler <= 2)),
			"FDCAN: TDC requires FD, data prescaler 1 or 2, and TDCO in 1..127");
		constexpr uint32_t nbtp = ((nominal.prescaler - 1u) << FDCAN_NBTP_NBRP_Pos)
			| ((nominal.bs1 - 1u) << FDCAN_NBTP_NTSEG1_Pos)
			| ((nominal.bs2 - 1u) << FDCAN_NBTP_NTSEG2_Pos)
			| ((nominal.sjw - 1u) << FDCAN_NBTP_NSJW_Pos);
		constexpr uint32_t dbtp = fd ? ((data.prescaler - 1u) << FDCAN_DBTP_DBRP_Pos)
			| ((data.bs1 - 1u) << FDCAN_DBTP_DTSEG1_Pos)
			| ((data.bs2 - 1u) << FDCAN_DBTP_DTSEG2_Pos)
			| ((data.sjw - 1u) << FDCAN_DBTP_DSJW_Pos)
			| (tdco ? FDCAN_DBTP_TDC : 0u) : 0u;
		return Apply(clock, nbtp, dbtp, fd, tdco, filters, mode, irq);
	}

	constexpr FDCAN(const Instance& instance, PIN tx, PIN rx)
		: _instance(instance), _tx(tx), _rx(rx), _rx_irq(*this), _status_irq(*this)
	{
		if (!tx.IsValid() || !rx.IsValid()) STM32_CONFIG_ERROR("FDCAN: TX and RX pins are required");
		if (tx.periph_base && tx.periph_base != instance.base)
			STM32_CONFIG_ERROR("FDCAN: TX pin belongs to another peripheral");
		if (rx.periph_base && rx.periph_base != instance.base)
			STM32_CONFIG_ERROR("FDCAN: RX pin belongs to another peripheral");
	}

	FDCAN(const FDCAN&) = delete;
	FDCAN& operator=(const FDCAN&) = delete;

	/// Main only. Release this controller without resetting or stopping active peers.
	SysStatus DeInit();
	/// OK when queued, Busy if the hardware TX FIFO is full, Error for an invalid frame.
	SysStatus Send(const Frame& frame);
	/// Consume one hardware frame. Use polling with the selected RX IRQ disabled.
	SysStatus Receive(Frame& frame, Fifo fifo = Fifo::FIFO0);

protected:
	/// Callbacks run in IRQ context. Copy a received frame to retain it.
	virtual void OnReceive(Fifo, const Frame&) {}
	virtual void OnReceiveOverflow(Fifo) {}
	virtual void OnTransmit(uint32_t, bool) {}
	/// Snapshot of the enabled error flags from IR. Includes TEFL if TX events were lost.
	virtual void OnError(uint32_t) {}

private:
	static constexpr uint32_t PLLQMask = RCC_PLLCFGR_PLLSRC_Msk | RCC_PLLCFGR_PLLM_Msk
		| RCC_PLLCFGR_PLLN_Msk | RCC_PLLCFGR_PLLQ_Msk;

	static constexpr bool ValidTiming(Timing timing, bool data)
	{
		return timing.prescaler >= 1 && timing.prescaler <= (data ? 32 : 512)
			&& timing.bs1 >= 1 && timing.bs1 <= (data ? 32 : 256)
			&& timing.bs2 >= 1 && timing.bs2 <= (data ? 16 : 128)
			&& timing.sjw >= 1 && timing.sjw <= timing.bs2;
	}

	static constexpr uint32_t BitClocks(Timing timing)
	{
		return timing.prescaler * (1u + timing.bs1 + timing.bs2);
	}

	const Instance& _instance;
	PIN _tx, _rx;
	FDCAN_GlobalTypeDef* _can = nullptr;

	SysInitStatus Apply(Clock clock, uint32_t nbtp, uint32_t dbtp, bool fd, uint8_t tdco,
		std::span<const Filter> filters, Mode mode, IRQ irq);
	static bool ConfigureClock(Clock clock);
	void WriteFilters(std::span<const Filter> filters);
	void ReadFrame(Frame& frame, uint32_t fifo, uint32_t index);
	void HandleRx();
	void HandleStatus();

	template<void (FDCAN::*Handle)()>
	class IRQHandler final : public IIRQHandler {
	public:
		constexpr explicit IRQHandler(FDCAN& owner) : _owner(owner) {}
		void HandleIRQ() override { (_owner.*Handle)(); }
	private:
		FDCAN& _owner;
	};

	IRQHandler<&FDCAN::HandleRx> _rx_irq;
	IRQHandler<&FDCAN::HandleStatus> _status_irq;
};

#endif
#endif // FDCAN_HPP
