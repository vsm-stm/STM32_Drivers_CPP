# DAC / DAC_Module — Detailed Description

*[English](#english) · [Русский](#русский)*

---

## English

## Table of Contents

1. [Why This Is Needed](#1-why-this-is-needed)
2. [Constant Initialization and Constructor Diagnostics](#2-constant-initialization-and-constructor-diagnostics)
3. [Configuration and API](#3-configuration-and-api)
4. [Setup and writes](#4-setup-and-writes)
5. [Devices and channel lifetime](#5-devices-and-channel-lifetime)
6. [Usage Examples](#6-usage-examples)
7. [Edge Cases](#7-edge-cases)
8. [See Also](#see-also)

---

## 1. Why This Is Needed

`DAC_Module` drives one DAC output channel: you write a number 0…4095, the pin outputs the matching voltage.

- One object drives one external DAC output.
- Values are 12-bit, right-aligned.
- The second channel can be driven by another object, independently.

---

## 2. Constant Initialization and Constructor Diagnostics

Declare fixed peripheral objects at file scope with `constinit` (or as `static constinit` inside a function). `DAC_Module` takes an instance and a channel. Use `_1::instance` for DAC1, or `_2::instance` on G4 devices with DAC2.

What happens with a wrong argument (for example CH2 on F410, which has only CH1):

| Declaration | Result |
| --- | --- |
| `constinit` object | **Compilation error** with the reason text in the message. |
| Object without `constinit` | Compiles; at start-up the constructor stops in `System::DebugTrap(reason)`. |

How it works: every check calls `STM32_CONFIG_ERROR("reason")`. During compile-time evaluation it calls a deliberately non-`constexpr` function whose template argument is the reason text, so GCC prints that text. At run time it calls `System::DebugTrap(text)` directly.

`constinit` requires the constructor checks to pass at compile time. `SetUp()` detects repeated initialization and checks channel readiness on G4. [Initialization](Initialization.md)

---

## 3. Configuration and API

Enable the module in `project.json`:

```json
"drivers": ["DAC"]
```

Dependencies: only the core (System, GPIO). No DMA and no IRQ registration.

| Method | Result |
| --- | --- |
| `SetUp()` | `SysInitStatus::InitOK` or `InitError` |
| `SetValue(uint32_t)` | `SysStatus::OK`, `Error` or `NotInit` |
| `DeInit()` | Disables this channel; returns `void` |

**Constructor:**

- DAC1 binds `CHANNEL::CH1` (PA4) or `CHANNEL::CH2` (PA5 where available). On G4, DAC2 binds CH1 (PA6) where available.
- Does not touch hardware.
- The instance and channel are fixed; copy and move are disabled.

```cpp
#include "dac.hpp"

constinit DAC_Module output(DAC_Module::_1::instance, DAC_Module::CHANNEL::CH1); // PA4

// After System/RCC initialization:
if (output.SetUp() == SysInitStatus::InitOK) {
    SysStatus result = output.SetValue(2048);   // about half of Vref
    // Check result == SysStatus::OK.
}
// When finished:
output.DeInit();
```

**`DAC_USE_ATOMIC`** (in `dac.hpp`, default `0`):

- `0` — ordinary read-modify-write of control registers.
- `1` — ST `ATOMIC_*` macros for CR/MCR and the clock-enable bit.

Data writes and write-1-to-clear flag clearing are always direct. Atomic single operations do not make the whole channel setup atomic. Rebuild DAC and its users after changing the setting.

---

## 4. Setup and writes

**`SetUp()`** returns `InitError` if the object is already configured. Call `DeInit()` before setting it up again.

Then it:

1. enables the DAC clock;
2. puts only the selected pin into analog mode;
3. clears this channel's old trigger, waveform, DMA and IRQ settings;
4. selects direct buffered output (through MCR on G0 and G4);
5. writes zero and enables the channel.

**G4.** `SetUp()` selects unsigned data and sets the block's shared `HFSEL`
field from HCLK. It uses mode 0 below 80 MHz, mode 1 from 80 MHz, and mode 2
from 160 MHz. Call it after RCC initialization with SysTick running.
The method waits up to 2 ms for the selected channel's `DACxRDY`. On timeout it
disables that channel and returns `InitError`. The object can then be set up
again. Preserve the HCLK used at setup while the DAC is active, and space
successive writes by at least the update interval for that `HFSEL`.
[ST RM0440, DAC channel enable and conversion](https://www.st.com/resource/en/reference_manual/rm0440-stm32g4-series-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

**`SetValue(value)`** checks initialization first:

| Situation | Result |
| --- | --- |
| Before a successful `SetUp()` or after `DeInit()` | `NotInit`, nothing is written |
| `value > 4095` | `Error`, the previous code stays on the output |
| `0 ≤ value ≤ 4095` | one volatile register write, then `OK` |

An `Error` does not undo a successful setup.

The cached data-register pointer marks a configured object and supplies the
address for `SetValue()`. Pin numbers are stored in the shared instance.

With `TEN = 0`, a write to DHR updates DOR automatically. `SetValue()` returns
after the register write. Allow for analog startup and settling according to
the device datasheet and load. [ST RM0401, DAC conversion](https://www.st.com/resource/en/reference_manual/rm0401-stm32f410-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

---

## 5. Devices and channel lifetime

**Supported devices:** F4/F7/G0/L0/G4 whose CMSIS header defines DAC1. Selecting the module on a device without a DAC is a compile-time error.

| Device | Channels |
| --- | --- |
| F410 | CH1 only; CH2 is rejected at `constinit` construction ([ST RM0401](https://www.st.com/resource/en/reference_manual/rm0401-stm32f410-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)) |
| Other F4 / L0 with DAC | CH2 availability follows CMSIS `DAC_CHANNEL2_SUPPORT` |
| F7 / G0 with DAC | CH1 and CH2 |
| G4 | DAC1 CH1/CH2 on PA4/PA5. DAC2 CH1 on PA6 where DAC2 is present. |

Check that the pin is actually bonded in your package. On G4, DAC3 and DAC4
are internal outputs. This API covers external outputs.

**Ownership rules:**

- One object per hardware channel. CH1 and CH2 may belong to different objects; there is no ownership registry.
- Serialize setup, teardown and writes that could overlap on the same channel.
- Do not change the DAC configuration of an owned channel from other code.

**`DeInit()`:**

- disables only the selected channel and clears the register pointer;
- is harmless to call repeatedly;
- keeps the DAC/GPIO clocks and the pin's analog mode;
- does **not** promise to hold the previous voltage.

The destructor does nothing to the hardware — call `DeInit()` before destroying an active object.

---

## 6. Usage Examples

- [Two independent outputs and rejected values](#two-independent-outputs-and-rejected-values)
- [G4 DAC2 output on PA6](#g4-dac2-output-on-pa6)

A complete example. Check that the DAC and pin exist on your device/package and check every returned status.

```cpp
#include "dac.hpp"

constinit DAC_Module output(DAC_Module::_1::instance, DAC_Module::CHANNEL::CH1);

int main()
{
    // ... successful System/RCC initialization ...
    if (output.SetUp() != SysInitStatus::InitOK || output.SetValue(2048) != SysStatus::OK)
        System::DebugTrap("DAC output");
}
```

---

### Two independent outputs and rejected values

For devices exposing both DAC channels. CH1 uses PA4, CH2 uses PA5. Values are raw 12-bit codes: convert volts using the actual analog reference in the application. Out-of-range writes return Error and leave the previous code intact. DeInit of CH1 does not tear down CH2. This class does not implement trigger selection, DMA, waveform generation or inherited IRQ callbacks; those cannot be enabled by choosing a different example. On devices without DAC or CH2 choose only the capabilities present in the device.

```cpp
#include "dac.hpp"
constinit DAC_Module first(DAC_Module::_1::instance, DAC_Module::CHANNEL::CH1);
constinit DAC_Module second(DAC_Module::_1::instance, DAC_Module::CHANNEL::CH2);
void Setup() {
    if (first.SetUp() != SysInitStatus::InitOK || second.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("DAC");
    if (first.SetValue(2048) != SysStatus::OK || second.SetValue(4095) != SysStatus::OK)
        System::DebugTrap("DAC value");
}
bool CheckRejectedCode() {
    return first.SetValue(4096) == SysStatus::Error;
}
void ReleaseFirst() { first.DeInit(); }
```

### G4 DAC2 output on PA6

For devices with DAC2, such as STM32G474. Call from main after System/RCC
initialization. Pass a raw 12-bit code and check the returned status.

```cpp
#include "dac.hpp"
constinit DAC_Module output(DAC_Module::_2::instance, DAC_Module::CHANNEL::CH1);

void Setup() {
    if (output.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("DAC2 setup");
}

SysStatus WritePA6(uint32_t code) { return output.SetValue(code); }
```

---

## 7. Edge Cases

| Situation | Behaviour |
| --- | --- |
| Value above 4095 | `Error`; the output keeps the previous code. |
| `SetUp()` called twice | `InitError`; call `DeInit()` first. |
| Setup from an interrupt | Not intended — configure from `main`. |
| Both channels in use | Shared GPIO/DAC clocks must stay enabled; `DeInit()` of one channel keeps them. |

---

## See Also

- [Initialization.md](Initialization.md)
- [GPIO.md](GPIO.md)
- [System.md](System.md)

---

## Русский

## Содержание

1. [Зачем это нужно](#1-зачем-это-нужно)
2. [Постоянная инициализация и диагностика конструктора](#2-постоянная-инициализация-и-диагностика-конструктора)
3. [Атомарные операции](#3-атомарные-операции)
4. [Подключение и API](#4-подключение-и-api)
5. [Настройка и запись](#5-настройка-и-запись)
6. [Поддержка МК и время жизни](#6-поддержка-мк-и-время-жизни)
7. [Примеры использования](#7-примеры-использования)
8. [Угловые случаи](#8-угловые-случаи)
9. [См. также](#см-также)

---

## 1. Зачем это нужно

`DAC_Module` управляет одним выходным каналом ЦАП: вы записываете число 0…4095, на выводе появляется соответствующее напряжение.

- Один объект управляет одним внешним выходом DAC.
- Значения 12-битные, с правым выравниванием.
- Второй канал может независимо обслуживаться другим объектом.

---

## 2. Постоянная инициализация и диагностика конструктора

Объявляйте постоянные объекты периферии глобально с `constinit` (или как `static constinit` внутри функции). `DAC_Module` принимает экземпляр и канал. Для DAC1 используется `_1::instance`, на G4 с DAC2 доступен также `_2::instance`.

Что происходит при неверном аргументе (например, CH2 на F410, где есть только CH1):

| Объявление | Результат |
| --- | --- |
| Объект с `constinit` | **Ошибка компиляции**, текст причины — в сообщении. |
| Объект без `constinit` | Собирается; при старте конструктор останавливается в `System::DebugTrap(причина)`. |

Как это устроено: каждая проверка вызывает `STM32_CONFIG_ERROR("причина")`. При вычислении на этапе компиляции макрос вызывает намеренно не-`constexpr` функцию, у которой текст причины — параметр шаблона, поэтому GCC печатает этот текст. Во время выполнения напрямую вызывается `System::DebugTrap(text)`.

`constinit` обязателен по правилам использования, но конструктор его наличие не проверяет. `SetUp()` по-прежнему проверяет состояние аппаратуры и повторную инициализацию. Варианты конструкторов и миграция: [Initialization.md](Initialization.md).

---

## 3. Атомарные операции

**`DAC_USE_ATOMIC`** (в `dac.hpp`, по умолчанию `0`):

- `0` — обычное «прочитать-изменить-записать» управляющих регистров.
- `1` — макросы ST `ATOMIC_*` для CR/MCR и бита включения тактирования.

Запись данных и сброс флагов записью единицы (write-1-to-clear) всегда прямые. Атомарность отдельных операций не делает атомарной всю настройку канала. После изменения пересоберите DAC и приложение.

---

## 4. Подключение и API

Включите модуль в `project.json`:

```json
"drivers": ["DAC"]
```

Зависимости: только ядро (System, GPIO). DMA и регистрация IRQ не нужны.

| Метод | Результат |
| --- | --- |
| `SetUp()` | `SysInitStatus::InitOK` или `InitError` |
| `SetValue(uint32_t)` | `SysStatus::OK`, `Error` или `NotInit` |
| `DeInit()` | Отключает этот канал; возвращает `void` |

**Конструктор:**

- Для DAC1 закрепляет `CHANNEL::CH1` (PA4) или `CHANNEL::CH2` (PA5 при наличии). На G4 с DAC2 закрепляет CH1 (PA6).
- Не обращается к аппаратуре.
- Экземпляр и канал неизменяемы; копирование и перемещение запрещены.

```cpp
#include "dac.hpp"

constinit DAC_Module output(DAC_Module::_1::instance, DAC_Module::CHANNEL::CH1); // PA4

// После настройки System/RCC:
if (output.SetUp() == SysInitStatus::InitOK) {
    SysStatus result = output.SetValue(2048);   // примерно половина Vref
    // Проверить result == SysStatus::OK.
}
// После окончания использования:
output.DeInit();
```

---

## 5. Настройка и запись

**`SetUp()`** возвращает `InitError`, если объект уже настроен. Для повторной настройки сначала вызовите `DeInit()`.

Затем метод:

1. включает тактирование DAC;
2. переводит в аналоговый режим только выбранный вывод;
3. сбрасывает у этого канала прежние настройки триггера, генерации сигналов, DMA и IRQ;
4. включает прямой вывод с выходным буфером (на G0 и G4 через MCR);
5. записывает ноль и разрешает канал.

**G4.** `SetUp()` включает беззнаковый формат и выбирает общий для блока
`HFSEL` по частоте HCLK. Ниже 80 МГц используется режим 0, с 80 МГц —
режим 1, со 160 МГц — режим 2. Вызывайте метод после настройки RCC с
работающим SysTick. Метод ждёт `DACxRDY` выбранного канала до 2 мс.
При таймауте он выключает этот канал и возвращает `InitError`. После этого
вызов можно повторить. Во время работы DAC сохраняйте частоту HCLK, с
которой его настроили, и выдерживайте интервал записи для выбранного
`HFSEL`. [ST RM0440, включение канала и преобразование](https://www.st.com/resource/en/reference_manual/rm0440-stm32g4-series-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

**`SetValue(value)`** сначала проверяет инициализацию:

| Ситуация | Результат |
| --- | --- |
| До успешного `SetUp()` или после `DeInit()` | `NotInit`, записи нет |
| `value > 4095` | `Error`, на выходе остаётся прежний код |
| `0 ≤ value ≤ 4095` | одна volatile-запись в регистр, затем `OK` |

`Error` не отменяет выполненную настройку.

Ненулевой указатель на регистр данных означает, что объект настроен.
`SetValue()` пишет по этому указателю. Номера выводов хранятся в общем
описании экземпляра.

При `TEN = 0` запись в DHR автоматически обновляет DOR. `SetValue()`
возвращается после записи в регистр. Учитывайте время запуска и установления
напряжения по datasheet МК и параметрам нагрузки. [ST RM0401, преобразование DAC](https://www.st.com/resource/en/reference_manual/rm0401-stm32f410-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

---

## 6. Поддержка МК и время жизни

**Поддерживаемые МК:** F4/F7/G0/L0/G4, в CMSIS-заголовке которых есть DAC1. Подключение модуля на МК без ЦАП — ошибка компиляции.

| МК | Каналы |
| --- | --- |
| F410 | Только CH1; CH2 отклоняется при `constinit`-конструировании ([ST RM0401](https://www.st.com/resource/en/reference_manual/rm0401-stm32f410-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)) |
| Остальные F4 / L0 с DAC | Наличие CH2 определяется по `DAC_CHANNEL2_SUPPORT` из CMSIS |
| F7 / G0 с DAC | CH1 и CH2 |
| G4 | DAC1 CH1/CH2 на PA4/PA5. DAC2 CH1 на PA6 при наличии DAC2. |

Наличие вывода в конкретном корпусе проверяет приложение. На G4 DAC3 и DAC4
имеют внутренние выходы. Этот API предназначен для внешних выходов.

**Правила владения:**

- Один объект на аппаратный канал. CH1 и CH2 могут принадлежать разным объектам; реестра владельцев нет.
- Настройка, отключение и запись в один канал не должны пересекаться по времени.
- Внешний код не должен менять конфигурацию занятого канала.

**`DeInit()`:**

- отключает только выбранный канал и обнуляет указатель регистра;
- безопасен при повторном вызове;
- сохраняет тактирование DAC/GPIO и аналоговый режим вывода;
- **не гарантирует** удержание прежнего напряжения.

Деструктор аппаратуру не трогает — перед уничтожением активного объекта вызовите `DeInit()`.

---

## 7. Примеры использования

- [Два независимых выхода и отклонение неверного значения](#два-независимых-выхода-и-отклонение-неверного-значения)
- [Выход DAC2 на PA6 на G4](#выход-dac2-на-pa6-на-g4)

Полный пример. Проверьте наличие ЦАП и вывода в вашем МК/корпусе и каждый возвращаемый статус.

```cpp
#include "dac.hpp"

constinit DAC_Module output(DAC_Module::_1::instance, DAC_Module::CHANNEL::CH1);

int main()
{
    // ... успешная инициализация System/RCC ...
    if (output.SetUp() != SysInitStatus::InitOK || output.SetValue(2048) != SysStatus::OK)
        System::DebugTrap("DAC output");
}
```

---

### Два независимых выхода и отклонение неверного значения

Для МК с двумя каналами DAC: CH1 — PA4, CH2 — PA5. Значения — 12-битные коды; перевод напряжения выполняет приложение с реальным опорным напряжением. Значение вне диапазона возвращает Error и не меняет предыдущий код. DeInit первого канала не освобождает второй. В этом классе нет настройки триггера, DMA, генератора waveform и наследуемых IRQ-callback: их нельзя включить другим примером. Если у МК нет DAC или второго канала, используйте только доступные возможности.

```cpp
#include "dac.hpp"
constinit DAC_Module first(DAC_Module::_1::instance, DAC_Module::CHANNEL::CH1);
constinit DAC_Module second(DAC_Module::_1::instance, DAC_Module::CHANNEL::CH2);
void Setup() {
    if (first.SetUp() != SysInitStatus::InitOK || second.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("DAC");
    if (first.SetValue(2048) != SysStatus::OK || second.SetValue(4095) != SysStatus::OK)
        System::DebugTrap("DAC value");
}
bool CheckRejectedCode() {
    return first.SetValue(4096) == SysStatus::Error;
}
void ReleaseFirst() { first.DeInit(); }
```

### Выход DAC2 на PA6 на G4

Для МК с DAC2, например STM32G474. Вызывайте из main после инициализации
System/RCC. Передавайте 12-битный код и проверяйте возвращаемый статус.

```cpp
#include "dac.hpp"
constinit DAC_Module output(DAC_Module::_2::instance, DAC_Module::CHANNEL::CH1);

void Setup() {
    if (output.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("DAC2 setup");
}

SysStatus WritePA6(uint32_t code) { return output.SetValue(code); }
```

---

## 8. Угловые случаи

| Ситуация | Поведение |
| --- | --- |
| Значение больше 4095 | `Error`; на выходе остаётся прежний код. |
| `SetUp()` дважды | `InitError`; сначала вызовите `DeInit()`. |
| Настройка из прерывания | Не предусмотрена — настраивайте из `main`. |
| Используются оба канала | Общие такты GPIO/DAC должны оставаться включёнными; `DeInit()` одного канала их сохраняет. |

---

## См. также

- [Initialization.md](Initialization.md)
- [GPIO.md](GPIO.md)
- [System.md](System.md)
