#ifndef BXCAN_HPP
#define BXCAN_HPP

#include "gpio.hpp"
#include "irq_registry.hpp"
#include "rcc.hpp"
#include <span>

#if !defined(CAN1_BASE) || (!defined(STM32F4) && !defined(STM32F7))
#error "BXCAN requires an STM32F4/F7 device with a bxCAN controller"
#else

/** Classic CAN transport using bxCAN mailboxes and receive FIFOs. See BXCAN.md. */
class BXCAN
{
public:
	struct Instance {
		uintptr_t base;
		uint32_t clock_enable;
		uint32_t reset;
		IRQn_Type rx0_irq, rx1_irq, tx_irq, error_irq;
		uint8_t number;
	};

#include "bxcan_defs.hpp"

	enum class Fifo : uint8_t { FIFO0, FIFO1 };
	enum class Mode : uint32_t {
		Normal = 0,
		Loopback = CAN_BTR_LBKM,
		ListenOnly = CAN_BTR_SILM,
		SilentLoopback = CAN_BTR_SILM | CAN_BTR_LBKM
	};
	enum class IRQ : uint32_t {
		None = 0,
		Rx0 = CAN_IER_FMPIE0 | CAN_IER_FOVIE0,
		Rx1 = CAN_IER_FMPIE1 | CAN_IER_FOVIE1,
		Tx = CAN_IER_TMEIE,
		Error = CAN_IER_ERRIE | CAN_IER_EWGIE | CAN_IER_EPVIE | CAN_IER_BOFIE | CAN_IER_LECIE
	};
	friend constexpr IRQ operator|(IRQ a, IRQ b)
	{
		return static_cast<IRQ>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
	}

	struct Frame {
		uint32_t id = 0;
		uint8_t length = 0;
		bool extended = false;
		bool remote = false;
		uint8_t data[8]{};
	};

	/// One 32-bit mask filter. The identifier type is always matched.
	struct Filter {
		uint32_t id;
		uint32_t mask;
		Fifo fifo = Fifo::FIFO0;
		bool extended = false;
	};

	/// Unencoded values. One bit takes 1 + bs1 + bs2 time quanta.
	struct Timing {
		uint16_t prescaler = 0;
		uint8_t bs1 = 0;
		uint8_t bs2 = 0;
		uint8_t sjw = 1;
	};

	enum class TxResult : uint8_t { Sent, ArbitrationLost, Error, Aborted };

	constexpr BXCAN(const Instance& instance, PIN tx, PIN rx)
		: _instance(instance), _tx(tx), _rx(rx),
		  _rx0_irq(*this), _rx1_irq(*this), _tx_irq(*this), _error_irq(*this)
	{
		if (!tx.IsValid() || !rx.IsValid()) STM32_CONFIG_ERROR("bxCAN: TX and RX pins are required");
		if (tx.periph_base && tx.periph_base != instance.base)
			STM32_CONFIG_ERROR("bxCAN: TX pin belongs to another peripheral");
		if (rx.periph_base && rx.periph_base != instance.base)
			STM32_CONFIG_ERROR("bxCAN: RX pin belongs to another peripheral");
	}

	BXCAN(const BXCAN&) = delete;
	BXCAN& operator=(const BXCAN&) = delete;

#if defined(CAN2_BASE)
	/// Select the first CAN2 bank once, before setting up CAN1 or CAN2. Range 0..28.
	static SysInitStatus SetFilterSplit(uint8_t first_can2_bank);
#endif

	/// Exact bitrate and closest sample point (per mille). Zero prescaler means no solution.
	static consteval Timing CalcTiming(uint32_t pclk, uint32_t bitrate, uint32_t sample_point = 875)
	{
		Timing best;
		if (!bitrate || bitrate > 1000000u || pclk % bitrate || !sample_point || sample_point >= 1000)
			return best;
		const uint32_t clocks_per_bit = pclk / bitrate;
		uint32_t best_error = 0, best_tq = 0;
		for (uint32_t bs1 = 1; bs1 <= 16; ++bs1) {
			for (uint32_t bs2 = 1; bs2 <= 8; ++bs2) {
				const uint32_t tq = 1 + bs1 + bs2;
				const uint32_t prescaler = clocks_per_bit / tq;
				if (!prescaler || prescaler > 1024 || prescaler * tq != clocks_per_bit) continue;
				const uint32_t actual = (1 + bs1) * 1000;
				const uint32_t target = sample_point * tq;
				const uint32_t error = actual > target ? actual - target : target - actual;
				if (best_tq && (error * best_tq > best_error * tq
					|| (error * best_tq == best_error * tq && tq <= best_tq))) continue;
				best = {static_cast<uint16_t>(prescaler), static_cast<uint8_t>(bs1),
					static_cast<uint8_t>(bs2), 1};
				best_error = error;
				best_tq = tq;
			}
		}
		return best;
	}

	/** Configure the controller once, from main, after RCC and SysTick setup.
	 * Empty filters leave reception disabled. IRQ::None selects polling.
	 */
	template<ClockSystem::Config clocks, uint32_t bitrate, uint32_t sample_point = 875>
	SysInitStatus SetUp(std::span<const Filter> filters = {}, Mode mode = Mode::Normal,
		IRQ irq = IRQ::None)
	{
		constexpr auto timing = CalcTiming(ClockSystem::GetAPB1Clock<clocks>(), bitrate, sample_point);
		static_assert(timing.prescaler, "bxCAN: no exact bitrate; supply manual timings");
		return SetUp<clocks, timing>(filters, mode, irq);
	}

	template<ClockSystem::Config clocks, Timing timing>
	SysInitStatus SetUp(std::span<const Filter> filters = {}, Mode mode = Mode::Normal,
		IRQ irq = IRQ::None)
	{
		constexpr uint32_t pclk = ClockSystem::GetAPB1Clock<clocks>();
		static_assert(timing.prescaler >= 1 && timing.prescaler <= 1024
			&& timing.bs1 >= 1 && timing.bs1 <= 16
			&& timing.bs2 >= 1 && timing.bs2 <= 8
			&& timing.sjw >= 1 && timing.sjw <= 4 && timing.sjw <= timing.bs2,
			"bxCAN: invalid BRP/BS1/BS2/SJW");
		static_assert(pclk && pclk <= 1000000u * uint64_t(timing.prescaler) * (1 + timing.bs1 + timing.bs2),
			"bxCAN: invalid clock or bitrate greater than 1 Mbit/s");
		constexpr uint32_t btr = (uint32_t(timing.prescaler - 1) << CAN_BTR_BRP_Pos)
			| (uint32_t(timing.bs1 - 1) << CAN_BTR_TS1_Pos)
			| (uint32_t(timing.bs2 - 1) << CAN_BTR_TS2_Pos)
			| (uint32_t(timing.sjw - 1) << CAN_BTR_SJW_Pos);
		return Apply(pclk, btr, filters, mode, irq);
	}

	/// Release registrations, the instance's filters and its clock when unused. Main only.
	void DeInit();
	/// OK when queued; Busy if no mailbox is available; Error for an invalid frame.
	SysStatus Send(const Frame& frame);
	/// OK after removing one frame; Busy on an empty FIFO. Poll a FIFO with its RX IRQ off.
	SysStatus Receive(Frame& frame, Fifo fifo = Fifo::FIFO0);
	/// Read the hardware error status register (ESR), or zero before setup.
	uint32_t GetErrorStatus() const { return _can ? _can->ESR : 0; }

protected:
	/// Callbacks run in IRQ context. The received frame lives until OnReceive returns.
	virtual void OnReceive(Fifo, const Frame&) {}
	virtual void OnReceiveOverflow(Fifo) {}
	virtual void OnTransmit(uint8_t, TxResult) {}
	virtual void OnError(uint32_t) {}

private:
	const Instance& _instance;
	PIN _tx, _rx;
	CAN_TypeDef* _can = nullptr;
	uint32_t _irq_mask = 0;
	uint32_t _filter_mask = 0;

	SysInitStatus Apply(uint32_t pclk, uint32_t btr, std::span<const Filter> filters,
		Mode mode, IRQ irq);
	bool RegisterIRQ(IRQn_Type line, IRQ source, IIRQHandler& handler);
	void UnregisterIRQ(IRQn_Type line, IRQ source, IIRQHandler& handler);
	void WriteFilters(uint8_t first, std::span<const Filter> filters);
	void ReadFrame(Frame& frame, uint32_t index, volatile uint32_t& status);
	void HandleRx0() { HandleRx(Fifo::FIFO0); }
	void HandleRx1() { HandleRx(Fifo::FIFO1); }
	void HandleRx(Fifo fifo);
	void HandleTx();
	void HandleError();

	template<void (BXCAN::*Handle)()>
	class IRQHandler final : public IIRQHandler {
	public:
		constexpr explicit IRQHandler(BXCAN& owner) : _owner(owner) {}
		void HandleIRQ() override { (_owner.*Handle)(); }
	private:
		BXCAN& _owner;
	};

	IRQHandler<&BXCAN::HandleRx0> _rx0_irq;
	IRQHandler<&BXCAN::HandleRx1> _rx1_irq;
	IRQHandler<&BXCAN::HandleTx> _tx_irq;
	IRQHandler<&BXCAN::HandleError> _error_irq;
};

#endif
#endif // BXCAN_HPP
