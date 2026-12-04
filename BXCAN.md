# bxCAN — Classic CAN

*[English](#english) · [Русский](#русский)*

## English

## Table of Contents

1. [Connection](#1-connection)
2. [Clock and bit timing](#2-clock-and-bit-timing)
3. [Frames and filters](#3-frames-and-filters)
4. [Polling and callbacks](#4-polling-and-callbacks)
5. [Examples](#5-examples)
6. [Limits and related modules](#6-limits-and-related-modules)

## 1. Connection

Select the `BXCAN` module in `project.json`.

```json
"drivers": ["BXCAN"]
```

Include `<bxcan.hpp>`. Declare the driver as `constinit` with a named instance and its TX/RX pins. `BXCAN::_1`, `_2` and `_3` describe the controllers available in the selected CMSIS device header on STM32F4/F7. Check the pinout of the board's package. Connect normal-mode TX/RX to an external CAN transceiver with its enable and bus termination configured for the board.

## 2. Clock and bit timing

Call `System::Init()`, then `ClockSystem::Init<clocks>()`, then `can.SetUp<clocks, bitrate>()`, using the same constexpr `clocks`. `SetUp()` returns `InitError` if the running APB1 frequency differs from the configured frequency, the controller is occupied, the filter/IRQ configuration cannot be applied, or an initialization flag fails to change within 100 ms.

The automatic calculation requires an exact nominal bitrate up to 1 Mbit/s. It selects the closest sample point to 875 per mille (87.5%) by default. Pass a third template argument for a different target, e.g. `SetUp<clocks, 500000, 800>()`. If several candidates have the same error, it prefers more time quanta. SJW is 1 time quantum.

For manual timing use `SetUp<clocks, BXCAN::Timing{prescaler, bs1, bs2, sjw}>()`. Values are in hardware units before encoding. The bitrate is `PCLK1 / (prescaler * (1 + bs1 + bs2))`. For example, `Timing{2, 13, 2, 1}` gives 500 kbit/s at 16 MHz. Invalid manual timing and an unavailable exact automatic bitrate are compilation errors.

## 3. Frames and filters

`Frame` holds an 11-bit standard ID or a 29-bit extended ID (`extended = true`), a payload of 0–8 bytes and an optional remote request (`remote = true`). For a data frame, `length` gives the number of valid bytes. For a remote request, `length` gives the requested payload size.

Each `Filter` uses one 32-bit mask bank. `id` and `mask` use ordinary CAN identifiers. A set mask bit requires equality, and the identifier format must match `extended`. `{0x123, 0x7ff}` accepts standard ID 0x123 into FIFO0. To accept any ID from both formats, use two filters with zero masks and different `extended` settings. An empty list leaves reception disabled. The filter span is consumed during `SetUp()` and can refer to a local array.

CAN1 and CAN2 share 28 banks where CAN2 exists. Call `BXCAN::SetFilterSplit(n)` once before configuring either of those controllers. CAN1 owns `[0, n)`, CAN2 owns `[n, 28)`. A single CAN1 or an independent CAN3 has its own 14 banks. The driver preserves the shared filter clock while CAN2 is in use. Setting up or deinitializing a CAN1/CAN2 controller can briefly pause filtering for both while the shared configuration is updated.

## 4. Polling and callbacks

| Call | Result |
| --- | --- |
| `Send(frame)` | `OK` after queuing a hardware mailbox, `Busy` when no mailbox is available, `Error` for an invalid ID or length, `NotInit` before setup |
| `Receive(frame, fifo)` | `OK` after consuming one frame, `Busy` if the FIFO is empty, `Error` for an invalid FIFO, `NotInit` before setup |
| `GetErrorStatus()` | Current hardware ESR value, or zero before setup |
| `DeInit()` | Stops the instance and releases its filter banks and registered handlers |

Default `IRQ::None` selects polling. Enable any combination of `IRQ::Rx0`, `IRQ::Rx1`, `IRQ::Tx` and `IRQ::Error` at setup to receive callbacks in a derived class. Rx IRQ delivers at most one received frame per invocation. Copy the frame if it must outlive `OnReceive()`. Process longer work in the main loop. Use one consumer per FIFO and serialize `Send()` if both main and IRQ code can submit frames. Call `SetUp()` and `DeInit()` from main.

With `IRQ::Tx` enabled, a completed mailbox becomes available again after the TX handler reads and acknowledges its result. Retry later if `Send()` returns `Busy`.

| Callback | Event |
| --- | --- |
| `OnReceive(fifo, frame)` | A frame was removed from the selected FIFO |
| `OnReceiveOverflow(fifo)` | Hardware detected a FIFO overrun |
| `OnTransmit(mailbox, result)` | A TX request completed. The mailbox number is 0–2 |
| `OnError(esr)` | CAN error interrupt. `esr` is the ESR snapshot before acknowledgement |

## 5. Examples

**Polling self-test on CAN1 (F4/F7).** Silent loopback keeps the controller off the external bus. `InitCanLoopback()` runs once at startup. In the main loop wait for `ReadCanLoopback()` to return `OK`.

```cpp
#include <bxcan.hpp>

constexpr ClockSystem::Config clocks{}; // HSI 16 MHz, PCLK1 /1
using Can1 = BXCAN::_1;
constinit BXCAN bus(Can1::instance, Can1::TX::PA12, Can1::RX::PA11);

SysStatus InitCanLoopback()
{
	if (System::Init() != SysInitStatus::InitOK ||
		ClockSystem::Init<clocks>() != SysInitStatus::InitOK) return SysStatus::Error;
#ifdef CAN2_BASE
	if (BXCAN::SetFilterSplit(14) != SysInitStatus::InitOK) return SysStatus::Error;
#endif
	constexpr BXCAN::Filter filters[] = {{0x123, 0x7ff}};
	if (bus.SetUp<clocks, 500000>(filters, BXCAN::Mode::SilentLoopback) != SysInitStatus::InitOK)
		return SysStatus::Error;
	return bus.Send({.id = 0x123, .length = 2, .data = {0x12, 0x34}});
}

SysStatus ReadCanLoopback(BXCAN::Frame& frame)
{
	return bus.Receive(frame);
}
```

**CAN1 reception via IRQ and CAN2 transmission.** Use in a separate application on a device with both controllers and external transceivers. The example sends an extended frame from CAN2 and accepts that ID in CAN1 FIFO1. Call `StartCan()` once after System and RCC initialization. `can1.received` counts frames accepted by the callback.

```cpp
#include <bxcan.hpp>

constexpr ClockSystem::Config clocks{};
constexpr BXCAN::Timing timing{2, 13, 2, 1}; // 500 kbit/s at PCLK1 = 16 MHz
using Can1 = BXCAN::_1;
using Can2 = BXCAN::_2;

class Receiver final : public BXCAN {
public:
	using BXCAN::BXCAN;
	volatile uint32_t received = 0;
protected:
	void OnReceive(Fifo, const Frame&) override { received = received + 1; }
};

constinit Receiver can1(Can1::instance, Can1::TX::PA12, Can1::RX::PA11);
constinit BXCAN can2(Can2::instance, Can2::TX::PB13, Can2::RX::PB12);

SysStatus StartCan()
{
	if (BXCAN::SetFilterSplit(20) != SysInitStatus::InitOK) return SysStatus::Error;
	constexpr BXCAN::Filter filters[] = {{0x18ff0123, 0x1fffffff, BXCAN::Fifo::FIFO1, true}};
	if (can1.SetUp<clocks, timing>(filters, BXCAN::Mode::Normal, BXCAN::IRQ::Rx1) != SysInitStatus::InitOK)
		return SysStatus::Error;
	if (can2.SetUp<clocks, timing>() != SysInitStatus::InitOK) {
		can1.DeInit();
		return SysStatus::Error;
	}
	return can2.Send({.id = 0x18ff0123, .length = 1, .extended = true, .data = {0x42}});
}
```

## 6. Limits and related modules

- In normal mode another active node must acknowledge transmission. `Send() == OK` means the frame is queued. Use `OnTransmit()` with `IRQ::Tx` to observe actual completion.
- Reconfiguration requires `DeInit()` first. The shared CAN1/CAN2 bank split is retained until an MCU reset.
- `Mode::ListenOnly` listens silently. `Mode::Loopback` and `Mode::SilentLoopback` are available for controller tests.
- See [RCC](RCC.md), [GPIO](GPIO.md), [IRQ registry](IRQ_Registry.md) and the [STM32F4 reference manual](https://www.st.com/resource/en/reference_manual/dm00031020-stm32f405415xx-stm32f407417xx-stm32f427437xx-and-stm32f429439xx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf).

---

## Русский

## Оглавление

1. [Подключение](#1-подключение)
2. [Тактирование и битовые тайминги](#2-тактирование-и-битовые-тайминги)
3. [Кадры и фильтры](#3-кадры-и-фильтры)
4. [Опрос и callbacks](#4-опрос-и-callbacks)
5. [Примеры применения](#5-примеры-применения)
6. [Ограничения и связанные модули](#6-ограничения-и-связанные-модули)

## 1. Подключение

Укажите `"drivers": ["BXCAN"]` в `project.json` и подключите `<bxcan.hpp>`. Объявите объект с `constinit`, передав экземпляр периферии и его пины TX/RX. У `BXCAN::_1`, `_2` и `_3` описаны контроллеры из выбранного заголовка CMSIS для STM32F4/F7. Доступность пинов проверяйте по корпусу МК. В обычном режиме TX/RX подключаются к внешнему CAN-трансиверу. Его разрешение и терминация шины задаются схемой.

## 2. Тактирование и битовые тайминги

Вызовите `System::Init()`, затем `ClockSystem::Init<clocks>()` и `can.SetUp<clocks, bitrate>()` с той же константой `clocks`. `SetUp()` возвращает `InitError`, если фактическая частота APB1 отличается от расчётной, контроллер занят, настройки фильтров или IRQ недопустимы либо аппаратный флаг не переключился за 100 мс.

Автоматический расчёт выполняется при сборке и выбирает точную номинальную скорость до 1 Мбит/с. По умолчанию целевая точка выборки равна 87,5%. Третий аргумент шаблона задаёт её в промилле, например `SetUp<clocks, 500000, 800>()` для 80%. При одинаковом отклонении выбирается вариант с большим числом квантов. SJW равен одному кванту.

Для ручного режима используется `SetUp<clocks, BXCAN::Timing{prescaler, bs1, bs2, sjw}>()`. Аргументы задаются до кодирования в регистр. Скорость равна `PCLK1 / (prescaler * (1 + bs1 + bs2))`. Например, `Timing{2, 13, 2, 1}` при 16 МГц даёт 500 кбит/с. Недопустимые ручные сегменты и отсутствие точной скорости при автоматическом расчёте приводят к ошибке сборки.

## 3. Кадры и фильтры

`Frame` содержит стандартный 11-битный или расширенный 29-битный ID (`extended = true`), до 8 байт данных и признак удалённого запроса (`remote = true`). В кадре данных `length` задаёт число действительных байт. В удалённом запросе `length` задаёт запрошенную длину.

Один `Filter` занимает один 32-битный банк. `id` и `mask` задаются в битах CAN-идентификатора. Единицы в маске требуют совпадения соответствующих битов. Формат идентификатора всегда сравнивается с `extended`. Фильтр `{0x123, 0x7ff}` принимает стандартный ID 0x123 в FIFO0. Для приёма всех ID обоих форматов задайте два фильтра с нулевыми масками и разными значениями `extended`. Пустой список оставляет приём выключенным. Массив фильтров может быть локальным, так как драйвер использует его только в `SetUp()`.

На МК с CAN2 контроллеры CAN1 и CAN2 делят 28 банков. Один раз до настройки любого из них вызовите `BXCAN::SetFilterSplit(n)`. CAN1 получит банки `[0, n)`, CAN2 — `[n, 28)`. Одиночный CAN1 и независимый CAN3 имеют по 14 своих банков. Пока используется CAN2, драйвер сохраняет тактирование общего блока. При `SetUp()` или `DeInit()` одного из этих контроллеров приём у обоих может ненадолго прерваться при настройке общих фильтров.

## 4. Опрос и callbacks

| Вызов | Результат |
| --- | --- |
| `Send(frame)` | `OK` после постановки кадра в аппаратный mailbox, `Busy` при отсутствии доступного mailbox, `Error` при неверном ID или длине, `NotInit` до настройки |
| `Receive(frame, fifo)` | `OK` после чтения одного кадра, `Busy` при пустой FIFO, `Error` при неверной FIFO, `NotInit` до настройки |
| `GetErrorStatus()` | Текущее значение ESR или ноль до настройки |
| `DeInit()` | Останавливает контроллер, освобождает его фильтры и регистрации IRQ |

По умолчанию `IRQ::None` оставляет режим опроса. В `SetUp()` можно объединить `IRQ::Rx0`, `IRQ::Rx1`, `IRQ::Tx` и `IRQ::Error`. Переопределяйте нужные callbacks в наследнике. За один вход в RX IRQ извлекается максимум один кадр. Скопируйте кадр, если он нужен после возврата из `OnReceive()`. Длительную обработку выполняйте в основном цикле. Для каждой FIFO используйте один способ чтения, а при передаче из main и IRQ обеспечьте последовательный доступ к `Send()`. `SetUp()` и `DeInit()` вызываются из main.

При включённом `IRQ::Tx` mailbox снова становится доступен после того, как обработчик прочитает и сбросит результат завершения. При `Busy` повторите отправку позже.

| Callback | Событие |
| --- | --- |
| `OnReceive(fifo, frame)` | Кадр извлечён из указанной FIFO |
| `OnReceiveOverflow(fifo)` | Аппаратура обнаружила переполнение FIFO |
| `OnTransmit(mailbox, result)` | Запрос передачи завершён. Номер mailbox от 0 до 2 |
| `OnError(esr)` | Прерывание по ошибке CAN. `esr` содержит снимок ESR до сброса флага |

## 5. Примеры применения

- [Проверка CAN1 в SilentLoopback](#5-examples). Вызовите `InitCanLoopback()` один раз, затем в основном цикле вызывайте `ReadCanLoopback()` до `OK`. Ожидаемый кадр имеет ID `0x123` и данные `0x12, 0x34`. Для подключения к шине выберите `Mode::Normal`.
- [CAN1 + CAN2 с IRQ и ручными сегментами](#5-examples). Настройте System и RCC, затем вызовите `StartCan()`. При прохождении расширенного кадра счётчик `can1.received` увеличится из FIFO1 IRQ. У CAN2 нет фильтров, поэтому он используется только для передачи.

## 6. Ограничения и связанные модули

- Для передачи в обычном режиме на шине нужен второй активный узел, подтверждающий кадр. `Send() == OK` означает постановку в очередь. За завершением передачи следите через `OnTransmit()` при включённом `IRQ::Tx`.
- Для повторной настройки сначала вызовите `DeInit()`. Граница банков CAN1/CAN2 сохраняется до сброса МК.
- `Mode::ListenOnly` позволяет слушать шину в пассивном режиме. Для проверки контроллера доступны `Mode::Loopback` и `Mode::SilentLoopback`.
- См. [RCC](RCC.md), [GPIO](GPIO.md), [реестр IRQ](IRQ_Registry.md) и [Reference Manual для STM32F4](https://www.st.com/resource/en/reference_manual/dm00031020-stm32f405415xx-stm32f407417xx-stm32f427437xx-and-stm32f429439xx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf).
