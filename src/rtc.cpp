#include "rtc.hpp"

const RTC_cl::AlarmConfig RTC_cl::kNoAlarm{};
RTC_cl* RTC_cl::_owner = nullptr;

namespace {
constexpr uint32_t timeout_ms = 1000;
constexpr uint32_t all_irqs = RTC_CR_ALRAIE | RTC_CR_ALRBIE | RTC_CR_WUTIE | RTC_CR_TSIE;
// RTC v2 events are shifted down to the RTC v3 SR/MISR/SCR bit positions.
constexpr uint32_t alarm_a_flag = 1u << 0, alarm_b_flag = 1u << 1;
constexpr uint32_t wake_flag = 1u << 2, timestamp_flag = 1u << 3, overflow_flag = 1u << 4;
constexpr uint32_t alarm_flags = alarm_a_flag | alarm_b_flag;
constexpr uint32_t event_mask = alarm_flags | wake_flag | timestamp_flag;

#if defined(STM32L0)
#define RTC_BACKUP_CONTROL RCC->CSR
constexpr uint32_t rtc_select = RCC_CSR_RTCSEL, rtc_enable = RCC_CSR_RTCEN, rtc_reset = RCC_CSR_RTCRST;
constexpr uint32_t lse_on = RCC_CSR_LSEON, lse_ready = RCC_CSR_LSERDY;
constexpr uint32_t lse_settings = RCC_CSR_LSEBYP | RCC_CSR_LSEDRV;
#else
#define RTC_BACKUP_CONTROL RCC->BDCR
constexpr uint32_t rtc_select = RCC_BDCR_RTCSEL, rtc_enable = RCC_BDCR_RTCEN, rtc_reset = RCC_BDCR_BDRST;
constexpr uint32_t lse_on = RCC_BDCR_LSEON, lse_ready = RCC_BDCR_LSERDY;
constexpr uint32_t lse_settings = RCC_BDCR_LSEBYP
#ifdef RCC_BDCR_LSEDRV
	| RCC_BDCR_LSEDRV
#endif
	;
#endif

#if defined(STM32G0) || defined(STM32G4)
#define RTC_STATE RTC->ICSR
constexpr uint32_t init_bit = RTC_ICSR_INIT, init_ready = RTC_ICSR_INITF;
constexpr uint32_t synced = RTC_ICSR_RSF, initialized = RTC_ICSR_INITS;
constexpr uint32_t alarm_a_ready = RTC_ICSR_ALRAWF, alarm_b_ready = RTC_ICSR_ALRBWF;
constexpr uint32_t wake_ready = RTC_ICSR_WUTWF, recal_pending = RTC_ICSR_RECALPF;
// ICSR has no event flags: those use SR/SCR instead.
constexpr uint32_t state_w0c = RTC_ICSR_RSF;
#else
#define RTC_STATE RTC->ISR
constexpr uint32_t init_bit = RTC_ISR_INIT, init_ready = RTC_ISR_INITF;
constexpr uint32_t synced = RTC_ISR_RSF, initialized = RTC_ISR_INITS;
constexpr uint32_t alarm_a_ready = RTC_ISR_ALRAWF, alarm_b_ready = RTC_ISR_ALRBWF;
constexpr uint32_t wake_ready = RTC_ISR_WUTWF, recal_pending = RTC_ISR_RECALPF;
// Write ones to other rc_w0 flags, including TAMP flags, to preserve events
// arriving after the status read. Only INIT is an ordinary control bit here.
constexpr uint32_t state_w0c = RTC_ISR_RSF | RTC_ISR_ALRAF | RTC_ISR_ALRBF
	| RTC_ISR_WUTF | RTC_ISR_TSF | RTC_ISR_TSOVF
#ifdef RTC_ISR_TAMP1F
	| RTC_ISR_TAMP1F
#endif
#ifdef RTC_ISR_TAMP2F
	| RTC_ISR_TAMP2F
#endif
#ifdef RTC_ISR_TAMP3F
	| RTC_ISR_TAMP3F
#endif
#ifdef RTC_ISR_ITSF
	| RTC_ISR_ITSF
#endif
	;
#endif

#if defined(STM32G0)
constexpr IRQn_Type vectors[] = {RTC_TAMP_IRQn};
#else
#if defined(STM32G4)
#define RTC_EXTI_MASK EXTI->IMR1
#define RTC_EXTI_RISING EXTI->RTSR1
#define RTC_EXTI_FALLING EXTI->FTSR1
#define RTC_EXTI_PENDING EXTI->PR1
constexpr IRQn_Type vectors[] = {RTC_Alarm_IRQn, RTC_WKUP_IRQn, RTC_TAMP_LSECSS_IRQn};
#else
#define RTC_EXTI_MASK EXTI->IMR
#define RTC_EXTI_RISING EXTI->RTSR
#define RTC_EXTI_FALLING EXTI->FTSR
#define RTC_EXTI_PENDING EXTI->PR
#if defined(STM32L0)
constexpr IRQn_Type vectors[] = {RTC_IRQn};
#else
constexpr IRQn_Type vectors[] = {RTC_Alarm_IRQn, RTC_WKUP_IRQn, TAMP_STAMP_IRQn};
#endif
#endif
// Indexed by the Alarm, Wakeup and Timestamp routes in IRQ_en().
constexpr uint32_t rtc_lines[] = {
#if defined(STM32L0) || defined(STM32G4)
	1u << 17, 1u << 20, 1u << 19
#else
	1u << 17, 1u << 22, 1u << 21
#endif
};
#endif

uint32_t event_flags()
{
#if defined(STM32G0) || defined(STM32G4)
	return RTC->SR;
#else
	return (RTC->ISR >> RTC_ISR_ALRAF_Pos) & (event_mask | overflow_flag);
#endif
}

uint8_t from_bcd(uint8_t value)
{
	if ((value & 15u) > 9 || (value >> 4) > 9) return 0xFF;
	return (value >> 4) * 10u + (value & 15u);
}

bool valid_alarm_field(const RTC_cl::AlarmField& field, uint8_t min, uint8_t max)
{
	return field.mask == RTC_cl::Alarm_Masks::Ignore
		|| (field.mask == RTC_cl::Alarm_Masks::Care && field.val >= min && field.val <= max);
}

uint32_t alarm_field(const RTC_cl::AlarmField& field, uint32_t mask, uint32_t pos)
{
	return field.mask == RTC_cl::Alarm_Masks::Ignore ? mask
		: static_cast<uint32_t>(RTC_cl::to_bcd(field.val)) << pos;
}
}

SysInitStatus RTC_cl::SetUp(CLK_Source source, uint32_t prediv_a, uint32_t prediv_s)
{
	if (_owner || prediv_a > 127 || prediv_s > 32767
		|| (source != CLK_Source::LSE && source != CLK_Source::LSI && source != CLK_Source::HSE))
		return SysInitStatus::InitError;
	// The caller starts HSE and selects RTCPRE where the divider is programmable.
	if (source == CLK_Source::HSE) {
		if (!(RCC->CR & RCC_CR_HSERDY)) return SysInitStatus::InitError;
#if defined(STM32F4) || defined(STM32F7)
		if (((RCC->CFGR & RCC_CFGR_RTCPRE) >> RCC_CFGR_RTCPRE_Pos) < 2)
			return SysInitStatus::InitError;
#endif
	}
#if defined(STM32G0)
	RCC->APBENR1 |= RCC_APBENR1_PWREN | RCC_APBENR1_RTCAPBEN;
	(void)RCC->APBENR1;
#elif defined(STM32G4)
	RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN | RCC_APB1ENR1_RTCAPBEN;
	(void)RCC->APB1ENR1;
#else
	RCC->APB1ENR |= RCC_APB1ENR_PWREN;
	(void)RCC->APB1ENR;
#endif
#if defined(STM32F4) || defined(STM32L0)
	auto& power_control = PWR->CR;
	constexpr uint32_t dbp = PWR_CR_DBP;
#else
	auto& power_control = PWR->CR1;
	constexpr uint32_t dbp = PWR_CR1_DBP;
#endif
	power_control |= dbp;
	if (!System::WaitBits(power_control, dbp, dbp, timeout_ms)) return SysInitStatus::InitError;

	const uint32_t selection = static_cast<uint32_t>(source);
	auto& backup_control = RTC_BACKUP_CONTROL;
	const uint32_t previous = backup_control & rtc_select;
	if (previous && previous != selection) {
		// Explicit policy: a changed source discards retained calendar/backup data.
		// Retain board-selected LSE electrical settings if LSE will be restarted.
		const uint32_t lse_config = backup_control & lse_settings;
		backup_control |= rtc_reset;
		backup_control &= ~rtc_reset;
		if (source == CLK_Source::LSE) backup_control |= lse_config;
	}
	if (source == CLK_Source::LSE) {
		backup_control |= lse_on;
		if (!System::WaitBits(backup_control, lse_ready, lse_ready,
				LSE_STARTUP_TIMEOUT)) return SysInitStatus::InitError;
	} else if (source == CLK_Source::LSI) {
		RCC->CSR |= RCC_CSR_LSION;
		if (!System::WaitBits(RCC->CSR, RCC_CSR_LSIRDY, RCC_CSR_LSIRDY, timeout_ms))
			return SysInitStatus::InitError;
	}
	const bool retained = (backup_control & rtc_enable) && (RTC_STATE & initialized);
	// The API reads 24-hour shadow registers. Reject an incompatible retained
	// configuration before disabling any of its event sources.
	if (retained && (RTC->CR & (RTC_CR_FMT | RTC_CR_BYPSHAD)))
		return SysInitStatus::InitError;
	backup_control = (backup_control & ~rtc_select) | selection | rtc_enable;
	// Mask retained event sources before any wait; their previous owner is gone.
	WriteProtection(DISABLE);
	RTC->CR &= ~(all_irqs | RTC_CR_ALRAE | RTC_CR_ALRBE | RTC_CR_WUTE | RTC_CR_TSE);
	WriteProtection(ENABLE);
	if (!retained) {
		if (!EnterInit()) return SysInitStatus::InitError;
		RTC->CR &= ~(RTC_CR_FMT | RTC_CR_BYPSHAD);
		// Program the synchronous field first, then the asynchronous field.
		RTC->PRER = prediv_s;
		RTC->PRER = (prediv_a << RTC_PRER_PREDIV_A_Pos) | prediv_s;
		if (!ExitInit()) return SysInitStatus::InitError;
	} else {
		WriteProtection(DISABLE);
		const bool ready = Sync();
		WriteProtection(ENABLE);
		if (!ready) return SysInitStatus::InitError;
	}
	WriteProtection(DISABLE);
	ClearFlags(event_mask | overflow_flag);
	WriteProtection(ENABLE);
	_owner = this;
	return SysInitStatus::InitOK;
}

bool RTC_cl::EnterInit()
{
	WriteProtection(DISABLE);
	RTC_STATE = state_w0c | init_bit;
	if (System::WaitBits(RTC_STATE, init_ready, init_ready, timeout_ms)) return true;
	RTC_STATE = state_w0c;
	WriteProtection(ENABLE);
	return false;
}

bool RTC_cl::Sync()
{
	RTC_STATE = (state_w0c & ~synced) | (RTC_STATE & init_bit);
	return System::WaitBits(RTC_STATE, synced, synced, timeout_ms);
}

bool RTC_cl::ExitInit()
{
	RTC_STATE = state_w0c; // INIT=0, preserve all rc_w0 flags.
	const bool ready = Sync();
	WriteProtection(ENABLE);
	return ready;
}

void RTC_cl::ClearFlags(uint32_t flags)
{
#if defined(STM32G0) || defined(STM32G4)
	RTC->SCR = flags;
#else
	RTC->ISR = (state_w0c & ~(flags << RTC_ISR_ALRAF_Pos)) | (RTC->ISR & RTC_ISR_INIT);
#endif
}

SysStatus RTC_cl::SetTime(const Time& time)
{
	if (_owner != this) return SysStatus::NotInit;
	if (time.hours > 23 || time.minutes > 59 || time.seconds > 59) return SysStatus::Error;
	if (!EnterInit()) return SysStatus::Timeout;
	RTC->TR = (to_bcd(time.hours) << RTC_TR_HU_Pos)
		| (to_bcd(time.minutes) << RTC_TR_MNU_Pos) | (to_bcd(time.seconds) << RTC_TR_SU_Pos);
	return ExitInit() ? SysStatus::OK : SysStatus::Timeout;
}

SysStatus RTC_cl::SetDate(const Date& date, WeekDay weekday)
{
	if (_owner != this) return SysStatus::NotInit;
	if (date.month < 1 || date.month > 12 || date.year > 99
		|| static_cast<uint32_t>(weekday) < 1 || static_cast<uint32_t>(weekday) > 7)
		return SysStatus::Error;
	constexpr uint8_t days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
	const uint8_t max_day = days[date.month - 1] + (date.month == 2 && (date.year & 3u) == 0);
	if (!date.day || date.day > max_day) return SysStatus::Error;
	if (!EnterInit()) return SysStatus::Timeout;
	RTC->DR = (to_bcd(date.day) << RTC_DR_DU_Pos) | (to_bcd(date.month) << RTC_DR_MU_Pos)
		| (to_bcd(date.year) << RTC_DR_YU_Pos) | (static_cast<uint32_t>(weekday) << RTC_DR_WDU_Pos);
	return ExitInit() ? SysStatus::OK : SysStatus::Timeout;
}

SysStatus RTC_cl::SetTime_hex(const Time& time)
{
	return SetTime({from_bcd(time.hours), from_bcd(time.minutes), from_bcd(time.seconds)});
}

SysStatus RTC_cl::SetDate_hex(const Date& date, WeekDay weekday)
{
	return SetDate({from_bcd(date.day), from_bcd(date.month), from_bcd(date.year)}, weekday);
}

RTC_cl::RtcTime RTC_cl::DecodeTime(uint32_t tr)
{
	return {uint8_t((tr & RTC_TR_SU) >> RTC_TR_SU_Pos), uint8_t((tr & RTC_TR_ST) >> RTC_TR_ST_Pos),
		uint8_t((tr & RTC_TR_MNU) >> RTC_TR_MNU_Pos), uint8_t((tr & RTC_TR_MNT) >> RTC_TR_MNT_Pos),
		uint8_t((tr & RTC_TR_HU) >> RTC_TR_HU_Pos), uint8_t((tr & RTC_TR_HT) >> RTC_TR_HT_Pos), {}};
}

RTC_cl::RtcDate RTC_cl::DecodeDate(uint32_t dr)
{
	return {uint8_t((dr & RTC_DR_DU) >> RTC_DR_DU_Pos), uint8_t((dr & RTC_DR_DT) >> RTC_DR_DT_Pos),
		uint8_t((dr & RTC_DR_MU) >> RTC_DR_MU_Pos), uint8_t((dr & RTC_DR_MT) >> RTC_DR_MT_Pos),
		uint8_t((dr & RTC_DR_YU) >> RTC_DR_YU_Pos), uint8_t((dr & RTC_DR_YT) >> RTC_DR_YT_Pos),
		uint8_t((dr & RTC_DR_WDU) >> RTC_DR_WDU_Pos), 0};
}

void RTC_cl::GetDateTime(RtcTime& time, RtcDate& date) const
{
	const uint32_t tr = RTC->TR;
	const uint32_t dr = RTC->DR; // Always release the shadow lock before returning.
	time = DecodeTime(tr);
	date = DecodeDate(dr);
}

RTC_cl::RtcTime RTC_cl::GetTime() const
{
	const uint32_t tr = RTC->TR;
	(void)RTC->DR;
	return DecodeTime(tr);
}

RTC_cl::RtcDate RTC_cl::GetDate() const { return DecodeDate(RTC->DR); }

SysStatus RTC_cl::EnableWakeUpTimer(uint32_t counter, uint8_t clock_div, Callback callback)
{
	if (_owner != this) return SysStatus::NotInit;
	if (counter > 65535 || (clock_div > 4 && clock_div != 6) || (counter == 0 && clock_div == 0b011))
		return SysStatus::Error;
	WriteProtection(DISABLE);
	RTC->CR &= ~(RTC_CR_WUTE | RTC_CR_WUTIE);
	_wakeup_callback = nullptr;
	const bool ready = System::WaitBits(RTC_STATE, wake_ready, wake_ready, timeout_ms);
	if (ready) {
		RTC->WUTR = counter;
		RTC->CR = (RTC->CR & ~RTC_CR_WUCKSEL) | (uint32_t(clock_div) << RTC_CR_WUCKSEL_Pos);
		ClearFlags(wake_flag);
	}
	WriteProtection(ENABLE);
	if (!ready) return SysStatus::Timeout;
	if (IRQ_en(IRQ_s::WUT, ENABLE) != SysInitStatus::InitOK) return SysStatus::Error;
	_wakeup_callback = callback;
	__DMB();
	WriteProtection(DISABLE);
	RTC->CR |= RTC_CR_WUTE;
	WriteProtection(ENABLE);
	return SysStatus::OK;
}

SysStatus RTC_cl::DisableWakeUpTimer()
{
	if (_owner != this) return SysStatus::NotInit;
	WriteProtection(DISABLE);
	RTC->CR &= ~(RTC_CR_WUTE | RTC_CR_WUTIE);
	_wakeup_callback = nullptr;
	ClearFlags(wake_flag);
	WriteProtection(ENABLE);
	return SysStatus::OK;
}

SysStatus RTC_cl::Alarm(bool alarm_b, FunctionalState enable, const AlarmConfig& config, Callback callback)
{
	if (_owner != this) return SysStatus::NotInit;
	if (enable && (!valid_alarm_field(config.day, 1, 31)
		|| !valid_alarm_field(config.hour, 0, 23) || !valid_alarm_field(config.min, 0, 59)
		|| !valid_alarm_field(config.sec, 0, 59) || config.sub_sec_msk > 15 || config.sub_sec > 32767))
		return SysStatus::Error;
	const uint32_t arm = alarm_b ? RTC_CR_ALRBE : RTC_CR_ALRAE;
	const uint32_t irq = alarm_b ? RTC_CR_ALRBIE : RTC_CR_ALRAIE;
	const uint32_t flag = alarm_b ? alarm_b_flag : alarm_a_flag;
	Callback& alarm_callback = alarm_b ? _alarm_b_callback : _alarm_a_callback;
	WriteProtection(DISABLE);
	RTC->CR &= ~(arm | irq);
	alarm_callback = nullptr;
	const uint32_t writable = alarm_b ? alarm_b_ready : alarm_a_ready;
	if (enable && !System::WaitBits(RTC_STATE, writable, writable, timeout_ms)) {
		WriteProtection(ENABLE);
		return SysStatus::Timeout;
	}
	ClearFlags(flag);
	if (enable) {
		const uint32_t value = alarm_field(config.day, RTC_ALRMAR_MSK4, RTC_ALRMAR_DU_Pos)
			| alarm_field(config.hour, RTC_ALRMAR_MSK3, RTC_ALRMAR_HU_Pos)
			| alarm_field(config.min, RTC_ALRMAR_MSK2, RTC_ALRMAR_MNU_Pos)
			| alarm_field(config.sec, RTC_ALRMAR_MSK1, RTC_ALRMAR_SU_Pos);
		const uint32_t subseconds = (config.sub_sec_msk << RTC_ALRMASSR_MASKSS_Pos) | config.sub_sec;
		if (alarm_b) { RTC->ALRMBR = value; RTC->ALRMBSSR = subseconds; }
		else { RTC->ALRMAR = value; RTC->ALRMASSR = subseconds; }
	}
	WriteProtection(ENABLE);
	if (!enable) return SysStatus::OK;
	if (IRQ_en(alarm_b ? IRQ_s::ALR_B : IRQ_s::ALR_A, ENABLE) != SysInitStatus::InitOK)
		return SysStatus::Error;
	alarm_callback = callback;
	__DMB();
	WriteProtection(DISABLE);
	RTC->CR |= arm;
	WriteProtection(ENABLE);
	return SysStatus::OK;
}

SysStatus RTC_cl::EnableAlarm_A(FunctionalState enable, const AlarmConfig& config, Callback callback)
{
	return Alarm(false, enable, config, callback);
}

SysStatus RTC_cl::EnableAlarm_B(FunctionalState enable, const AlarmConfig& config, Callback callback)
{
	return Alarm(true, enable, config, callback);
}

SysStatus RTC_cl::EnableTimestamp(FunctionalState enable, TimestampEdge edge, TimestampCallback callback)
{
	if (_owner != this) return SysStatus::NotInit;
	if (edge != TimestampEdge::Rising && edge != TimestampEdge::Falling) return SysStatus::Error;
	WriteProtection(DISABLE);
	RTC->CR &= ~(RTC_CR_TSE | RTC_CR_TSIE);
	_timestamp_callback = nullptr;
	ClearFlags(timestamp_flag | overflow_flag);
	RTC->CR = (RTC->CR & ~RTC_CR_TSEDGE) | static_cast<uint32_t>(edge);
	WriteProtection(ENABLE);
	if (!enable) return SysStatus::OK;
	if (IRQ_en(IRQ_s::TS, ENABLE) != SysInitStatus::InitOK) return SysStatus::Error;
	_timestamp_callback = callback;
	__DMB();
	WriteProtection(DISABLE);
	RTC->CR |= RTC_CR_TSE;
	WriteProtection(ENABLE);
	return SysStatus::OK;
}

RTC_cl::Timestamp RTC_cl::ConsumeTimestamp()
{
	const uint32_t tr = RTC->TSTR;
	const uint32_t dr = RTC->TSDR;
	const uint32_t ss = RTC->TSSSR;
	// Clearing TSF releases the capture. Check TSOVF afterwards so an edge
	// that arrived while reading the snapshot is included in this report.
	ClearFlags(timestamp_flag);
	const bool overflow = (event_flags() & overflow_flag) != 0;
	if (overflow) ClearFlags(overflow_flag);
	return {DecodeTime(tr), DecodeDate(dr), ss, overflow};
}

SysStatus RTC_cl::GetTimestamp(Timestamp& stamp)
{
	if (_owner != this) return SysStatus::NotInit;
	if (!(event_flags() & timestamp_flag)) return SysStatus::Busy;
	stamp = ConsumeTimestamp();
	return SysStatus::OK;
}

SysInitStatus RTC_cl::IRQ_en(IRQ_s source, FunctionalState enable)
{
	if (_owner != this) return SysInitStatus::InitError;
	const uint32_t bit = static_cast<uint32_t>(source);
	if (bit != RTC_CR_ALRAIE && bit != RTC_CR_ALRBIE && bit != RTC_CR_WUTIE && bit != RTC_CR_TSIE)
		return SysInitStatus::InitError;
#if defined(STM32G0)
	constexpr uint32_t index = 0;
#else
	const uint32_t index = bit == RTC_CR_WUTIE ? 1u : (bit == RTC_CR_TSIE ? 2u : 0u);
#endif
	if (enable && !(_registered & (1u << index))) {
#if defined(STM32L0)
		// Three EXTI lines share the same RTC vector on L0.
		constexpr IRQn_Type vector = vectors[0];
		const bool register_handler = _registered == 0;
#else
		const IRQn_Type vector = vectors[index];
		constexpr bool register_handler = true;
#endif
		const bool was_enabled = NVIC_GetEnableIRQ(vector) != 0;
		NVIC_DisableIRQ(vector);
		if (register_handler) {
			const SysInitStatus result = IRQ_Registry::Register(vector, this);
			if (result != SysInitStatus::InitOK) {
				if (was_enabled) NVIC_EnableIRQ(vector);
				return result;
			}
		}
		_registered |= 1u << index;
#if defined(STM32G0)
		EXTI->IMR1 |= EXTI_IMR1_IM19;
#else
		const uint32_t line = rtc_lines[index];
		// An already enabled Timestamp route may have a pending TAMP/CSS event.
		if (line != rtc_lines[2] || !(RTC_EXTI_MASK & line)) {
			RTC_EXTI_PENDING = line;
			RTC_EXTI_FALLING &= ~line;
		}
		RTC_EXTI_RISING |= line;
		RTC_EXTI_MASK |= line;
#endif
		if (register_handler || was_enabled) NVIC_EnableIRQ(vector);
	}
	WriteProtection(DISABLE);
	if (enable) RTC->CR |= bit;
	else RTC->CR &= ~bit;
	WriteProtection(ENABLE);
	return SysInitStatus::InitOK;
}

void RTC_cl::HandleIRQ()
{
#if defined(STM32G0) || defined(STM32G4)
	const uint32_t pending = RTC->MISR & event_mask;
#else
	const uint32_t pending = event_flags() & (RTC->CR >> RTC_CR_ALRAIE_Pos) & event_mask;
#endif
	if (!pending) return; // Shared TAMP vector: no enabled RTC source is pending.
#if !defined(STM32G0)
	// Clear only EXTI routes for sources handled in this pass. RTC flags below
	// remain the authority, including when timestamp shares a vector with TAMP.
	uint32_t lines = 0;
	if (pending & alarm_flags) lines |= rtc_lines[0];
	if (pending & wake_flag) lines |= rtc_lines[1];
	if (pending & timestamp_flag) lines |= rtc_lines[2];
	RTC_EXTI_PENDING = lines;
#endif
	if (pending & timestamp_flag) {
		const Timestamp stamp = ConsumeTimestamp();
		if (_timestamp_callback) _timestamp_callback(stamp);
		else OnTimestamp(stamp);
	}
	const uint32_t other_events = pending & (alarm_flags | wake_flag);
	if (other_events) ClearFlags(other_events);
	if (pending & alarm_a_flag) {
		if (_alarm_a_callback) _alarm_a_callback();
		else OnAlarmA();
	}
	if (pending & alarm_b_flag) {
		if (_alarm_b_callback) _alarm_b_callback();
		else OnAlarmB();
	}
	if (pending & wake_flag) {
		if (_wakeup_callback) _wakeup_callback();
		else OnWakeup();
	}
}

SysStatus RTC_cl::SetCalibration(uint16_t calm, bool calp)
{
	if (_owner != this) return SysStatus::NotInit;
	if (calm > 511) return SysStatus::Error;
	if (RTC_STATE & recal_pending) return SysStatus::Busy;
	WriteProtection(DISABLE);
	RTC->CALR = (calp ? RTC_CALR_CALP : 0u) | calm;
	WriteProtection(ENABLE);
	return SysStatus::OK;
}

SysStatus RTC_cl::EnableCOE(bool enable, CalOut output)
{
	if (_owner != this) return SysStatus::NotInit;
	if (output != CalOut::Out_512 && output != CalOut::Out_1Hz) return SysStatus::Error;
	WriteProtection(DISABLE);
	RTC->CR = (RTC->CR & ~(RTC_CR_COE | RTC_CR_COSEL))
		| (enable ? RTC_CR_COE | static_cast<uint32_t>(output) : 0u);
	WriteProtection(ENABLE);
	return SysStatus::OK;
}

void RTC_cl::DeInit()
{
	if (_owner != this) return;
	WriteProtection(DISABLE);
	RTC->CR &= ~(all_irqs | RTC_CR_ALRAE | RTC_CR_ALRBE | RTC_CR_WUTE | RTC_CR_TSE | RTC_CR_COE);
	ClearFlags(event_mask | overflow_flag);
	WriteProtection(ENABLE);
	for (uint32_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); ++i) {
#if defined(STM32L0)
		if (!_registered) break;
#else
		if (!(_registered & (1u << i))) continue;
#endif
		const IRQn_Type vector = vectors[i];
		const bool enabled = NVIC_GetEnableIRQ(vector) != 0;
		NVIC_DisableIRQ(vector);
		IRQ_Registry::Unregister(vector, this);
		const bool has_handlers = IRQ_Registry::HasHandlers(vector);
#if defined(STM32G0)
		EXTI->IMR1 &= ~EXTI_IMR1_IM19; // TAMP uses its own internal line 21.
#else
#if defined(STM32L0)
		uint32_t lines = 0;
		for (uint32_t route = 0; route < sizeof(rtc_lines) / sizeof(rtc_lines[0]); ++route)
			if (_registered & (1u << route)) lines |= rtc_lines[route];
#else
		uint32_t lines = rtc_lines[i];
#endif
		// Leave the Timestamp route enabled for remaining TAMP/CSS handlers.
		if (has_handlers) lines &= ~rtc_lines[2];
		if (lines) {
			RTC_EXTI_MASK &= ~lines;
			RTC_EXTI_PENDING = lines;
		}
#endif
		if (enabled && has_handlers) NVIC_EnableIRQ(vector);
	}
	_registered = 0;
	_wakeup_callback = nullptr;
	_alarm_a_callback = nullptr;
	_alarm_b_callback = nullptr;
	_timestamp_callback = nullptr;
	_owner = nullptr;
}
