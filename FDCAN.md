# FDCAN — Classic CAN and CAN FD

*[English](#english) · [Русский](#русский)*

## English

1. [Connection and clock](#1-connection-and-clock)
2. [Bit timing and frames](#2-bit-timing-and-frames)
3. [Filters, polling and IRQ](#3-filters-polling-and-irq)
4. [Examples](#4-examples)
5. [Related modules](#5-related-modules)

## 1. Connection and clock

Select `"drivers": ["FDCAN"]` in `project.json` and include `<fdcan.hpp>`. The available named instances `FDCAN::_1`, `_2`, and `_3` follow the selected CMSIS device. The module supports G0B1/G0C1 and the supported STM32G4 devices with FDCAN. Check whether the package exposes the selected pins. Declare the instance with `constinit`. For an external bus, connect TX and RX through a transceiver rated for the selected bitrate and configure termination.

Use the same RCC configuration in `ClockSystem::Init<clocks>()` and `FDCAN::CalcClock<clocks>()`. The latter computes the FDCAN clock at compilation and defaults to PCLK1 with no division. It also accepts `ClockSource::HSE` or `ClockSource::PLLQ` and a divider of 1 or an even value from 2 to 30. The post-divider clock must be an integral number of Hz at most equal to PCLK1.

The first `SetUp()` applies the shared source and divider. Pass the same `clock` constant to subsequent instances. The setting is retained through `DeInit()`. For direct HSE, supply its nominal frequency in `clocks.HSE_Clk` and have the oscillator running before setup. For PLLQ, first start the PLL through RCC. FDCAN enables the already configured Q output and leaves it enabled for other users. A clock mismatch or an unavailable source returns `InitError`.

## 2. Bit timing and frames

- `can.SetUp<clock, 500000>()` configures Classic CAN at 500 kbit/s.
- `can.SetUp<clock, 500000, 2000000>()` enables CAN FD with optional BRS. Nominal bitrate is 500 kbit/s and a frame with BRS switches to 2 Mbit/s for the data phase.
- Manual setup accepts `SetUp<clock, nominal, data>()` with `Timing{prescaler, bs1, bs2, sjw}`. Omit `data` for Classic CAN. The bitrate is `clock.fdcan_hz / (prescaler * (1 + bs1 + bs2))`. The automatic calculation selects exact bitrates with target sample points of 87.5% nominal and 80% data. With the same sample point error it prefers more quanta. `CalcTiming()` accepts a custom target in per mille for a manual setup.
- For TDC, pass TDCO as the fourth template argument to `SetUp`. The default 0 disables TDC. Use 1–127 minimum time quanta after the measured transceiver delay. A data prescaler of 1 or 2 is required, and automatic timing uses that limit when TDCO is set. Choose TDCO for the transceiver and board.

`Frame::format` selects `Classic`, `FD` (no rate switch), or `FD_BRS` per frame. Classic CAN accepts 0–8 bytes and supports remote requests. CAN FD supports lengths 0–8, 12, 16, 20, 24, 32, 48, and 64 bytes. Other lengths, remote FD frames, and FD frames sent from a Classic-only setup return `Error`. Set `extended = true` for a 29-bit ID. Only the first `length` bytes of a data frame are meaningful.

## 3. Filters, polling and IRQ

Each instance has 28 standard and eight extended mask filters and two RX FIFOs of three frames each. A filter matches the specified format of ID. A set bit in the mask requires that bit of the ID to match. For example, `{0x123, 0x7ff}` matches standard ID 0x123 and routes to FIFO0. With no filters, incoming frames are discarded. The filter list only needs to live through `SetUp()`.

| API | Behaviour |
| --- | --- |
| `Send(frame)` | `OK` when queued in the three-element TX FIFO, `Busy` when full, `Error` on invalid frame or `NotInit` before setup |
| `Receive(frame, fifo)` | `OK` after reading one frame, `Busy` when empty, `Error` on invalid FIFO or `NotInit` before setup |
| `DeInit()` | Stops the instance, discards pending frames, and releases its IRQ registrations. `Error` if entering INIT times out |

With `IRQ::None`, use polling. Add `IRQ::Rx0` or `IRQ::Rx1` for `OnReceive(fifo, frame)` and `OnReceiveOverflow(fifo)`. Add `IRQ::Tx` for `OnTransmit(id, extended)` on hardware transmission events. TX event overflow reports `FDCAN_IR_TEFL` through `OnError(flags)`. Add `IRQ::Error` to also receive bus and controller error flags. The handlers process only the FIFO fill level seen on entry. RX uses IT0 and transmit/error events use IT1. On G0 those vectors are shared with TIM16 and TIM17 respectively.

Choose one reader per RX FIFO. Copy a callback frame before returning if it is needed later. Serialize access to `Send()` if both main and IRQ code send frames. Call `SetUp()` and `DeInit()` from main with SysTick working. Repeated setup requires deinitialization first. Keep other CAN peers at compatible bitrates and modes. In normal mode a second active node is needed to acknowledge a frame.

## 4. Examples

### Classic CAN loopback on G0B1/G0C1

`StartLoopback()` initializes both clocks and CAN, then queues one frame. In the main loop, call `ReadLoopback()` until `OK`. The received frame should have ID 0x123 and data 0x12, 0x34.

```cpp
#include <fdcan.hpp>

constexpr ClockSystem::Config clocks{};
constexpr auto fdClock = FDCAN::CalcClock<clocks>();
using Can1 = FDCAN::_1;
constinit FDCAN bus(Can1::instance, Can1::TX::PC5, Can1::RX::PC4);

SysStatus StartLoopback()
{
	if (System::Init() != SysInitStatus::InitOK ||
		ClockSystem::Init<clocks>() != SysInitStatus::InitOK) return SysStatus::Error;
	constexpr FDCAN::Filter filters[] = {{0x123, 0x7ff}};
	if (bus.SetUp<fdClock, 500000>(filters, FDCAN::Mode::SilentLoopback) != SysInitStatus::InitOK)
		return SysStatus::Error;
	return bus.Send({.id = 0x123, .length = 2, .data = {0x12, 0x34}});
}

SysStatus ReadLoopback(FDCAN::Frame& frame)
{
	return bus.Receive(frame);
}
```

### CAN FD with BRS and callbacks on G474

Connect both controllers to the same terminated bus through separate transceivers. The example uses an 8 MHz HSE and a 40 MHz FDCAN clock from PLLQ divided by two. CAN1 receives a 12-byte extended frame in FIFO1 and CAN3 reports its transmission. Call `StartCanFD()` once at startup.

```cpp
#include <fdcan.hpp>

constexpr auto clocks = ClockSystem::CalcPLL(80000000, ClockSystem::PLL_ClockSource::HSE, 8000000);
constexpr auto fdClock = FDCAN::CalcClock<clocks>(FDCAN::ClockSource::PLLQ, 2);
constexpr FDCAN::Timing nominal{5, 13, 2, 1}; // 500 kbit/s
constexpr FDCAN::Timing data{1, 15, 4, 1};    // 2 Mbit/s

class CanNode final : public FDCAN {
public:
	using FDCAN::FDCAN;
	volatile uint32_t received = 0, transmitted = 0;
protected:
	void OnReceive(Fifo, const Frame&) override { received = received + 1; }
	void OnTransmit(uint32_t, bool) override { transmitted = transmitted + 1; }
};

using Can1 = FDCAN::_1;
using Can3 = FDCAN::_3;
constinit CanNode receiver(Can1::instance, Can1::TX::PA12, Can1::RX::PA11);
constinit CanNode sender(Can3::instance, Can3::TX::PB4, Can3::RX::PB3);

SysStatus StartCanFD()
{
	if (System::Init() != SysInitStatus::InitOK ||
		ClockSystem::Init<clocks>() != SysInitStatus::InitOK) return SysStatus::Error;
	constexpr FDCAN::Filter filters[] = {{0x18ff0123, 0x1fffffff, FDCAN::Fifo::FIFO1, true}};
	if (receiver.SetUp<fdClock, nominal, data>(filters, FDCAN::Mode::Normal, FDCAN::IRQ::Rx1)
		!= SysInitStatus::InitOK) return SysStatus::Error;
	if (sender.SetUp<fdClock, nominal, data, 16>({}, FDCAN::Mode::Normal, FDCAN::IRQ::Tx)
		!= SysInitStatus::InitOK) return SysStatus::Error;
	return sender.Send({.id = 0x18ff0123, .length = 12, .format = FDCAN::Format::FD_BRS,
		.extended = true, .data = {0x42}});
}
```

## 5. Related modules

FDCAN in Classic mode interoperates with bxCAN at the same bitrate. A network using CAN FD frames requires nodes that can tolerate them. See [BXCAN.md](BXCAN.md), [RCC.md](RCC.md), [IRQ_Registry.md](IRQ_Registry.md), [ST RM0444 (G0)](https://www.st.com/resource/en/reference_manual/rm0444-stm32g0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf) and [ST RM0440 (G4)](https://www.st.com/resource/en/reference_manual/dm00355726-stm32g4-series-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf).

---

## Русский

1. [Подключение и тактирование](#1-подключение-и-тактирование)
2. [Битовые тайминги и кадры](#2-битовые-тайминги-и-кадры)
3. [Фильтры, опрос и IRQ](#3-фильтры-опрос-и-irq)
4. [Примеры применения](#4-примеры-применения)
5. [Связанные модули](#5-связанные-модули)

## 1. Подключение и тактирование

Укажите `"drivers": ["FDCAN"]` в `project.json` и подключите `<fdcan.hpp>`. Экземпляры `FDCAN::_1`, `_2` и `_3` доступны в зависимости от МК. Модуль поддерживает G0B1/G0C1 и поддерживаемые G4 с FDCAN. Проверьте выводы своего корпуса и объявите объект с `constinit`. Для подключения к шине нужен трансивер, рассчитанный на выбранную скорость, и терминация.

Передайте одну конфигурацию RCC в `ClockSystem::Init<clocks>()` и `FDCAN::CalcClock<clocks>()`. По умолчанию используется PCLK1 /1. Можно явно выбрать `ClockSource::HSE` или `ClockSource::PLLQ` и делитель 1 или чётное число от 2 до 30. Частота после делителя должна быть целой в Гц и не выше PCLK1.

Первый `SetUp()` применяет общие источник и делитель. Остальным экземплярам передавайте ту же константу `clock`. Настройка сохраняется после `DeInit()`. Для прямого HSE задайте его частоту в `clocks.HSE_Clk` и обеспечьте готовность генератора. Для PLLQ сначала настройте PLL через RCC. Драйвер включает выход Q и сохраняет его включённым для других потребителей. Несовпадение тактирования или неготовый источник дают `InitError`.

## 2. Битовые тайминги и кадры

- `SetUp<clock, 500000>()` включает Classic CAN на 500 кбит/с.
- `SetUp<clock, 500000, 2000000>()` включает CAN FD с возможностью BRS. Номинальная скорость — 500 кбит/с, при BRS фаза данных идёт на 2 Мбит/с.
- Для ручного режима передайте `SetUp<clock, nominal, data>()`, где `nominal` и `data` имеют вид `Timing{prescaler, bs1, bs2, sjw}`. Без `data` работает Classic CAN. Скорость равна `clock.fdcan_hz / (prescaler * (1 + bs1 + bs2))`. Автоматический расчёт требует точные скорости. Целевые точки выборки — 87,5% для номинальной фазы и 80% для данных. При равном отклонении выбирается больше квантов. Через `CalcTiming()` можно задать другую точку в промилле.
- Четвёртый аргумент шаблона `SetUp` задаёт TDCO для TDC. Ноль по умолчанию выключает компенсацию. Значения 1–127 задают смещение в минимальных квантах после измеренной задержки трансивера. Требуется делитель фазы данных 1 или 2. Автоматический расчёт учитывает это ограничение. TDCO подбирается для конкретной схемы.

Формат каждого кадра задаётся через `Frame::format`. Доступны `Classic`, `FD` без переключения скорости и `FD_BRS`. Classic CAN принимает длины 0–8 и поддерживает удалённые запросы. Для CAN FD допустимы длины 0–8, 12, 16, 20, 24, 32, 48 и 64. Неподдерживаемая длина, удалённый FD-кадр или FD-кадр при настройке только Classic CAN дают `Error`. Для 29-битного ID укажите `extended = true`. В кадре данных значимы первые `length` байт.

## 3. Фильтры, опрос и IRQ

У каждого контроллера 28 стандартных и 8 расширенных масочных фильтров, а также две RX FIFO по три кадра. Фильтр сравнивает формат ID и биты, указанные в маске. Например, `{0x123, 0x7ff}` передаёт стандартный ID 0x123 в FIFO0. Если фильтров нет, входящие кадры отбрасываются. Список фильтров используется только в `SetUp()`.

| Метод | Поведение |
| --- | --- |
| `Send(frame)` | `OK` после постановки в аппаратную TX FIFO на три кадра, `Busy` если она заполнена, `Error` при неверном кадре, `NotInit` до настройки |
| `Receive(frame, fifo)` | `OK` после чтения кадра, `Busy` при пустой FIFO, `Error` при неверной FIFO, `NotInit` до настройки |
| `DeInit()` | Останавливает экземпляр, очищает ожидающие кадры и удаляет регистрации IRQ. При таймауте входа в INIT возвращает `Error` |

При `IRQ::None` доступен опрос. `IRQ::Rx0` и `IRQ::Rx1` включают `OnReceive(fifo, frame)` и `OnReceiveOverflow(fifo)`. `IRQ::Tx` включает `OnTransmit(id, extended)` по аппаратному событию передачи. Переполнение FIFO событий TX передаётся как `FDCAN_IR_TEFL` в `OnError(flags)`. `IRQ::Error` дополнительно включает ошибки шины и контроллера. За один вход обрабатывается только количество кадров или событий, зафиксированное в начале обработки FIFO. Приём использует IT0, передача и ошибки используют IT1. У G0 эти векторы общие с TIM16 и TIM17 соответственно.

Для каждой RX FIFO используйте один способ чтения. Если кадр нужен после возврата из callback, скопируйте его. При вызовах `Send()` и из main, и из IRQ обеспечьте последовательный доступ. Вызывайте `SetUp()` и `DeInit()` из main с рабочим SysTick. Для повторной настройки сначала вызовите `DeInit()`. В обычном режиме для подтверждения передачи нужен второй активный узел.

## 4. Примеры применения

- [Classic CAN и опрос на G0B1/G0C1](#classic-can-loopback-on-g0b1g0c1). `StartLoopback()` отправляет кадр в тихом loopback. `ReadLoopback()` получает ID 0x123 и два байта 0x12, 0x34. Внешняя шина для этого теста не требуется.
- [CAN FD с BRS и обработчиками на G474](#can-fd-with-brs-and-callbacks-on-g474). Два контроллера используют PLLQ /2, номинальную скорость 500 кбит/с и скорость данных 2 Мбит/с. FDCAN3 отправляет 12 байт с расширенным ID. FDCAN1 получает их через FIFO1 и IRQ. Для передатчика отдельно задан TDCO.

## 5. Связанные модули

FDCAN в режиме Classic CAN обменивается кадрами с bxCAN на той же скорости. Для передачи FD-кадров все узлы на шине должны их поддерживать или допускать их присутствие. См. [BXCAN.md](BXCAN.md), [RCC.md](RCC.md), [IRQ_Registry.md](IRQ_Registry.md), [RM0444 (G0)](https://www.st.com/resource/en/reference_manual/rm0444-stm32g0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf) и [RM0440 (G4)](https://www.st.com/resource/en/reference_manual/dm00355726-stm32g4-series-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf).
