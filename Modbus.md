# Modbus RTU — Slave and Master

*[English](#english) · [Русский](#русский)*

---

## English

## Table of Contents

1. [Why This Is Needed and Scope](#1-why-this-is-needed-and-scope)
2. [Constant Initialization and Constructor Diagnostics](#2-constant-initialization-and-constructor-diagnostics)
3. [Initialization and Line Format](#3-initialization-and-line-format)
4. [Receive and Main-Loop Parsing](#4-receive-and-main-loop-parsing)
5. [Reply Buffer, CRC and Physical Completion](#5-reply-buffer-crc-and-physical-completion)
6. [Usage Examples](#6-usage-examples)
7. [Edge Cases](#7-edge-cases)
8. [Modbus RTU Master](#8-modbus-rtu-master)
9. [See Also](#see-also)

---

## 1. Why This Is Needed and Scope

`ModbusRTU_Master` sends register requests and validates replies. `ModbusRTU_Slave` passes received requests to an application parser. Both use USART with TX/RX DMA and the same CRC16. See [Master setup and request lifecycle](#8-modbus-rtu-master).

`ModbusRTU_Slave` is the **transport layer** of a Modbus RTU slave on RS-485. It provides:

- a USART with its own TX and RX DMA;
- two fixed 256-byte buffers (receive and reply);
- CRC16 checking on receive and CRC16 appending on send;
- control of the RS-485 driver-enable (DE) pin;
- a call to **your** parser function for every packet with a correct CRC.

It is **not** a ready Modbus register map. Your parser decides everything protocol-related: slave address, function code, request length, broadcast handling and whether to reply.

> **Packet boundaries are detected by UART IDLE, not by strict RTU t1.5/t3.5 timing.**
>
> - IDLE fires after about one character time of silence. A pause inside a frame that RTU allows (up to 1.5 characters) can split one request into two packets.
> - There is no separate t3.5 delay before the reply.
> - No hardware timer is used for these intervals.
>
> Use this transport where the master's timing is known to be compatible. Full RTU timing conformance is not claimed.

---

## 2. Constant Initialization and Constructor Diagnostics

Declare either role at file scope with `constinit` or inside a function with `static constinit`. The Slave constructor takes the following arguments.

- `USART::_N::instance`;
- baud rate;
- named TX and RX pins of that USART;
- the DE pin (any GPIO);
- **both** DMA routes — TX and RX.

| Family | DMA argument |
| --- | --- |
| F4/F7 | Named route from the selected USART's `DMA` definitions. Each route identifies the controller, stream, channel and direction. |
| L0 | Named route from the selected USART's `DMA` definitions. |
| G0/G4 | Base address of the selected physical DMA channel. USART supplies the DMAMUX request ID for each direction. |

What happens with a wrong argument:

| Declaration | Result |
| --- | --- |
| `constinit` object | **Compilation error** with the reason text in the message. |
| Object without `constinit` | Compiles; at start-up the constructor stops in `System::DebugTrap(reason)`. |

Every check calls `STM32_CONFIG_ERROR("reason")`: at compile time it produces a GCC error containing the reason, at run time it calls `System::DebugTrap(text)`. `constinit` is required by the usage contract but not enforced. `SetUp()` still checks hardware state and occupied resources. Details: [Initialization.md](Initialization.md).

---

## 3. Initialization and Line Format

Order of calls:

1. `SetRxParse(function)` — install your parser **before** reception starts.
2. `SetUp(format)` — configures USART + DMA, then the DE pin (driven low before it becomes an output).
3. Call `Rx_Process()` in the main loop.

A repeated `SetUp()` fails until `DeInit()` is called.

| FrameFormat | Line | Meaning |
| --- | --- | --- |
| `E8_1` | 8E1 | 8 data bits, even parity, 1 stop bit — standard RTU |
| `O8_1` | 8O1 | 8 data bits, odd parity, 1 stop bit |
| `N8_2` | 8N2 | 8 data bits, no parity, 2 stop bits — standard RTU without parity |
| `N8_1` | 8N1 | Legacy default, kept for existing devices |

The format is fixed at `SetUp()`. For 8E1/8O1 the USART is configured for a 9-bit word whose last bit is parity, so the payload stays 8 bits and DMA keeps working with bytes.

---

## 4. Receive and Main-Loop Parsing

Call `Rx_Process()` often from `main`. Each call:

1. If reception is not running (and no packet is waiting), arms RX DMA into the receive buffer.
2. If a packet is ready:
   - packets of 3 bytes or less, or a missing parser → discarded;
   - CRC is checked; on match, your parser is called with the data **without** the 2 CRC bytes;
   - on mismatch the packet is silently dropped;
   - the "packet ready" flag is cleared, so the next call re-arms reception.

After an RX error the next `Rx_Process()` starts reception again.

**One receive buffer, no queue.** A ready packet stays in the buffer until `Rx_Process()` handles it; reception restarts only on the next call. While DMA is stopped or your parser is running, incoming bytes can be lost. The application is responsible for processing quickly enough and for the master's pauses.

**Parser rules:**

- runs in `main` context, not in an interrupt;
- `data` points into the receive buffer — do not keep the pointer after returning, it will be overwritten by the next packet.

**Packet end detection:**

- F4/F7: IDLE requests a DMA stop; the packet is published from the DMA RX interrupt once the stop is confirmed.
- G0/L0/G4: the last DMA request must be serviced before the IDLE stop, as described for USART.
- Packets with line errors are not passed to the parser.

Count and cache handover details: [UART.md](UART.md).

---

## 5. Reply Buffer, CRC and Physical Completion

Master and Slave share [`crc16_modbus(data, len)`](crc/crc16.h). The `MODBUS` module pulls in `CRC16` automatically. For standalone use, select `CRC16` or compile `crc/crc16.c` directly. By default, one lookup per byte uses a 512-byte table in Flash. Add `crc16_modbus_runtime` to `defines` in `project.json` for bitwise calculation without the table. The check value for `123456789` is `0x4B37` (wire bytes `37 4B`).

**Sending a reply:**

1. `GetTxBufferPtr()` reserves the reply buffer. `nullptr` means busy or not set up.
2. Fill up to **254** bytes (2 more are reserved for CRC).
3. `SendData(len)` appends the CRC (low byte first, byte-wise — no unaligned 16-bit access), raises DE and starts TX DMA.

Do not modify the buffer after `SendData()` returned `OK`.

| `SendData()` result | Meaning |
| --- | --- |
| `OK` | Transmission **started** (not finished on the wire). |
| `NotInit` | `SetUp()` was not done. |
| `Busy` | A reply is still being sent. |
| `Error` | `len` is 0 or more than 254, or the buffer was not reserved. |

If the DMA start fails, DE is lowered immediately and the prepared reply is kept, so you can retry `SendData()` or call `CancelTxBuffer()`.

**When does DE go low?** Not when DMA finishes, but when the USART reports **TC** (transmission complete: the last stop bit has left the pin):

- `Send_DMA()` clears the old TC flag before transmission. `OnDmaTxComplete()` enables the USART TC interrupt after the DMA has finished;
- the TC handler lowers DE, frees the buffer and disables only the TC interrupt source;
- a DMA TX error also lowers DE and frees the buffer;
- an RX error does **not** affect a reply being sent.

Handlers never wait and never change the IRQ registry or NVIC.

**`CancelTxBuffer()`** — give up a reserved but unsent reply:

| Result | When |
| --- | --- |
| `OK` | Buffer was reserved or free — now free. |
| `Busy` | A reply is on the wire; cannot cancel. |
| `NotInit` | Before `SetUp()`. |

**F7 cache:** both internal buffers are 32-byte aligned and occupy their own cache lines; no control field shares a line with them. Cache maintenance is done by USART through System.

**`DeInit()`** (from `main`): releases USART/DMA, lowers DE and frees the reply buffer. A reply on the wire is cut off — wait for TC first (`GetTxBufferPtr()` returns non-null again) if the reply must be complete. GPIO and clocks follow the USART rules.

---

## 6. Usage Examples

### A complete application parser and reply-buffer cancellation

The application header `modbus_board.hpp` supplies the USART instance, baud rate, pins, DMA routes and this slave's address. The parser below echoes a request with the example function code `0x41`. It filters by address and function before reserving the reply buffer. The parser receives a frame with its CRC already removed. `SendData()` appends the CRC. If the send fails to start, `CancelTxBuffer()` releases the reservation.

```cpp
#include "Modbus-slave.hpp"
#include "modbus_board.hpp"
#include <cstring>

constinit ModbusRTU_Slave slave(modbus_port, modbus_baud,
    modbus_tx, modbus_rx, modbus_direction, modbus_tx_dma, modbus_rx_dma);

void Parse(uint8_t* request, uint32_t length)
{
    if (length < 2 || length > 254 ||
        request[0] != modbus_unit_id || request[1] != 0x41) return;

    uint8_t* reply = slave.GetTxBufferPtr();
    if (!reply) return;
    std::memcpy(reply, request, length);
    if (slave.SendData(length) != SysStatus::OK)
        slave.CancelTxBuffer();
}

SysInitStatus SetUpSlave()   // After System and RCC initialization.
{
    slave.SetRxParse(Parse);
    return slave.SetUp(ModbusRTU_Slave::FrameFormat::E8_1);
}

void PollSlave()              // Call in main after successful setup.
{
    slave.Rx_Process();
}
```

---

## 7. Edge Cases

| Situation | Behaviour |
| --- | --- |
| Master pauses inside a frame | Strict t1.5/t3.5 is not implemented; the frame may be split by IDLE and fail CRC. |
| Reply longer than 254 bytes | `SendData()` returns `Error`. |
| Parser keeps the `data` pointer | Not allowed — the buffer is reused by the next reception. |
| Cancel or edit a reply on the wire | Not possible — `CancelTxBuffer()` returns `Busy`. |
| `DeInit()` during a reply | The reply is cut off; wait for TC first if it must be complete. |

---

## 8. Modbus RTU Master

`ModbusRTU_Master` initiates one request at a time and completes it when the application calls `Process()`. The application supplies the slave address and register offsets and decides when to send the next request. The public interface is in [Modbus-master.hpp](Interfaces/Modbus-master.hpp).

### Build and setup

1. Enable `MODBUS` to pull in UART, DMA, CRC16 and the `Interfaces` include directory. The module currently builds the Slave source only. With `stm32_cmake_base`, add the Master source to `driver_sources` in `project.json`. With another build system, compile `Modbus-master.cpp` once in the application target.

   ```json
   "drivers": ["MODBUS"],
   "driver_sources": ["Drivers/Interfaces/Modbus-master.cpp"]
   ```

2. Select the USART instance, its TX/RX pins and both DMA routes using the family rules in [section 2](#2-constant-initialization-and-constructor-diagnostics). Pass a free-running millisecond counter callable from main and IRQ, for example `System::GetTick`. The optional direction pin controls shared DE and active-low RE. High enables transmission and low enables reception. Pass `PIN{}` if direction is controlled outside the driver.
3. Place the Master object in RAM accessible to the selected DMA. It has one internal 256-byte frame buffer reused for TX and RX. On F7 the buffer is cache-line aligned and USART handles cache maintenance.
4. After initializing System and RCC, call `SetUp(format)` and check for `SysInitStatus::InitOK`. Match the baud rate, parity and stop bits to the bus. The formats are listed in [section 3](#3-initialization-and-line-format). Calling `SetUp()` without a format selects 8N1.

In `modbus_board.hpp`, bind `modbus_port` to the selected `USART::Instance` by `constexpr` reference and define `modbus_baud` as a constant baud rate. Define `modbus_tx`, `modbus_rx` and `modbus_direction` as `constexpr PIN` values and both DMA selections as `constexpr USART::DMAReq`. Use the Master or Slave example for a given USART.

```cpp
#include "Modbus-master.hpp"
#include "modbus_board.hpp"

using Master = ModbusRTU_Master;

constinit Master bus(modbus_port, modbus_baud, modbus_tx, modbus_rx,
    modbus_tx_dma, modbus_rx_dma, System::GetTick, modbus_direction);

SysInitStatus SetUpMaster()   // After System and RCC initialization.
{
    return bus.SetUp(Master::FrameFormat::E8_1);
}
```

`DeInit()` is declared in the Master header but has no implementation in this checkout. The Master examples initialize once at startup and keep the object for the lifetime of the program.

### Requests and buffer ownership

| Call | Function | Count and buffer |
| --- | --- | --- |
| `Read(slave, address, count, values, timeout_ms)` | `0x03` Read Holding Registers | 1–125 writable words |
| `Read(slave, address, count, values, timeout_ms, Master::ReadType::Input)` | `0x04` Read Input Registers | 1–125 writable words |
| `WriteSingleRegister(slave, address, value, timeout_ms)` | `0x06` Write Single Register | One word passed by value |
| `WriteMultipleRegisters(slave, address, count, values, timeout_ms)` | `0x10` Write Multiple Registers | 1–123 readable words, copied before return |

Use slave IDs 1–247 and a nonzero response timeout in milliseconds. Register addresses are zero-based 16-bit offsets. The last address, `address + count - 1`, must fit in 16 bits. Broadcasts and functions outside the table are unavailable through the Master API.

Keep a read destination writable until the request reaches a final status. `Process()` fills it only after validating the whole response. Register words are returned as `uint16_t` values. Interpretation of those words, including multi-register values, belongs to the application. Write inputs may be reused immediately after the start call returns.

| Start result | Meaning |
| --- | --- |
| `SysStatus::OK` | The request was accepted and TX DMA started. The transaction is now `Busy`. |
| `SysStatus::Busy` | A previous request is still in progress. Call `Process()` to advance it. |
| `SysStatus::NotInit` | USART setup has not completed. |
| `SysStatus::Error` | A request argument is invalid or the transfer could not be started. |

A rejected start preserves `GetResult()` for the previous request. Check the start status before treating the next `GetResult()` as a result for the new request.

### From TX to the final result

1. The start method encodes the request, appends the CRC, raises DE if configured and starts TX DMA.
2. DMA TX completion enables USART TC. At TC the last stop bit has left the line. The driver switches to receive, timestamps the start of the response window and arms RX DMA.
3. UART IDLE ends normal reception. The RX completion handler records the timestamp, and `Process()` validates the frame in main. A complete frame that arrived before the deadline can be processed after it. A frame completed at or after the deadline yields `Timeout`. On an expired wait without a response, `Process()` stops RX. The response timeout starts at TC and covers the whole reply up to receive completion.
4. Call `GetResult()` after `Process()`. It returns a copy of `status`, `function`, `slave`, `address`, `count` and `exception_code`. The result stays available until the next accepted request. Treat `address` and `count` as request metadata. For `0x06` the count is one.

Call the request methods, `Process()` and `GetResult()` from the same main-loop context. IRQ handlers timestamp and publish transport events. The application handles the completed result in main. USART and its DMA IRQ handlers must run at priorities that prevent them from preempting one another.

| Result status | Meaning |
| --- | --- |
| `Idle` | No request has been accepted yet. |
| `Busy` | The request is transmitting, awaiting RX or awaiting processing in main. |
| `OK` | The response passed validation. A read updated the caller's buffer. A write echoed the requested address and the expected value (`0x06`) or count (`0x10`). |
| `Timeout` | A complete response was unavailable before the deadline. |
| `CRC_Error` | The response CRC did not match. |
| `UART_Error` | USART or DMA reported an error, or RX could not be started. |
| `InvalidResponse` | The frame size, overflow flag, slave ID, function, register byte count or write echo did not pass validation. |
| `Exception` | The slave replied with the requested function code plus bit 7 and a nonzero `exception_code`. |

### Main-loop polling example

Pass the address, range and timing from the application. This loop reads two registers at a time and consumes the result once. Call it after successful setup. Choose an interval that accommodates the required bus silence and, after a timeout, possible late replies. This example repeats reads only. Decide separately whether a write can be repeated after an uncertain result.

```cpp
void RunPolling(Master& bus, uint8_t unit_id, uint16_t first_register,
                Master::ReadType type, uint32_t timeout_ms, uint32_t interval_ms)
{
    uint16_t values[2]{};
    bool waiting = false;
    uint32_t last_attempt_ms = System::GetTick();

    for (;;) {
        bus.Process();
        const uint32_t now = System::GetTick();

        if (waiting) {
            const auto result = bus.GetResult();
            if (result.status != Master::Status::Busy) {
                waiting = false;
                last_attempt_ms = now;
                if (result.status == Master::Status::OK) {
                    // Use values[0] and values[1].
                } else {
                    // Report result.status and result.exception_code.
                }
            }
        } else if (now - last_attempt_ms >= interval_ms) {
            const auto start = bus.Read(unit_id, first_register, 2, values, timeout_ms, type);
            waiting = start == SysStatus::OK;
            last_attempt_ms = now;
            // Handle start separately if the request was rejected.
        }

        // Run other main-loop work here.
    }
}
```

For a single write or a block write, replace the `Read()` call with one of the following. The same poll loop waits for `GetResult()` to leave `Busy` and checks the write result. Supply `words` and `word_count` from application data for a block write.

```cpp
// Write one register.
auto start = bus.WriteSingleRegister(unit_id, first_register, value, timeout_ms);
```

```cpp
// Write a block of registers.
auto start = bus.WriteMultipleRegisters(unit_id, first_register, word_count, words, timeout_ms);
```

UART IDLE can split a reply containing a pause of about one character. The driver leaves t1.5/t3.5 timing, retries and recovery from late replies to the application. RTU has no transaction ID, so a late reply with matching fields can be mistaken for the reply to a later request. See the [function definitions](https://www.modbus.org/docs/Modbus_Application_Protocol_V1_1b3.pdf) and [serial line guide](https://www.modbus.org/file/secure/modbusoverserial.pdf).

---

## See Also

- [Modbus over Serial Line, §2.5.1](https://www.modbus.org/file/secure/modbusoverserial.pdf) — RTU framing, parity and timing. The IDLE-based boundary described above is a deliberate design decision.
- [Initialization.md](Initialization.md)
- [UART.md](UART.md)
- [DMA.md](DMA.md)
- [GPIO.md](GPIO.md)

---

## Русский

## Содержание

1. [Зачем это нужно и область ответственности](#1-зачем-это-нужно-и-область-ответственности)
2. [Постоянная инициализация и диагностика конструктора](#2-постоянная-инициализация-и-диагностика-конструктора)
3. [Инициализация](#3-инициализация)
4. [Приём](#4-приём)
5. [Ответ](#5-ответ)
6. [Примеры использования](#6-примеры-использования)
7. [Угловые случаи](#7-угловые-случаи)
8. [Ведущий Modbus RTU](#8-ведущий-modbus-rtu)
9. [См. также](#см-также)

---

## 1. Зачем это нужно и область ответственности

`ModbusRTU_Master` отправляет запросы к регистрам и проверяет ответы. `ModbusRTU_Slave` передаёт принятые запросы парсеру приложения. Оба используют USART с DMA TX/RX и общую CRC16. Настройка ведущего и порядок обмена описаны в [разделе 8](#8-ведущий-modbus-rtu).

`ModbusRTU_Slave` — **транспортный уровень** ведомого Modbus RTU на RS-485. Он даёт:

- USART с собственными DMA на передачу и приём;
- два фиксированных буфера по 256 байт (приём и ответ);
- проверку CRC16 при приёме и добавление CRC16 при отправке;
- управление выводом разрешения передатчика RS-485 (DE);
- вызов **вашей** функции-парсера для каждого пакета с правильным CRC.

Это **не** готовая таблица регистров Modbus. Всё, что касается протокола, решает ваш парсер: адрес устройства, код функции, длина запроса, широковещательные запросы и нужен ли ответ.

> **Граница пакета определяется по UART IDLE, а не по строгим интервалам RTU t1.5/t3.5.**
>
> - IDLE срабатывает примерно через один символ тишины. Пауза внутри кадра, допустимая по RTU (до 1,5 символа), может разрезать запрос на два пакета.
> - Отдельной паузы t3.5 перед ответом нет.
> - Аппаратный таймер для этих интервалов не используется.
>
> Применяйте транспорт там, где тайминги ведущего заведомо совместимы. Полное соответствие RTU по таймингам не заявляется.

---

## 2. Постоянная инициализация и диагностика конструктора

Объявляйте объект Master или Slave глобально с `constinit` либо внутри функции с `static constinit`. Ниже параметры конструктора Slave.

- `USART::_N::instance`;
- скорость;
- именованные выводы TX и RX этого USART;
- вывод DE (любой GPIO);
- **оба** DMA-маршрута — TX и RX.

| Семейство | Аргумент DMA |
| --- | --- |
| F4/F7 | Именованный маршрут из `DMA` выбранного USART. Он задаёт контроллер, поток, канал и направление. |
| L0 | Именованный маршрут из `DMA` выбранного USART. |
| G0/G4 | Базовый адрес выбранного физического канала DMA. USART подставляет номер запроса DMAMUX для каждого направления. |

Что происходит при неверном аргументе:

| Объявление | Результат |
| --- | --- |
| Объект с `constinit` | **Ошибка компиляции**, текст причины — в сообщении. |
| Объект без `constinit` | Собирается; при старте конструктор останавливается в `System::DebugTrap(причина)`. |

Каждая проверка вызывает `STM32_CONFIG_ERROR("причина")`: при компиляции это ошибка GCC с текстом причины, во время работы — вызов `System::DebugTrap(text)`. `constinit` обязателен по правилам использования, но не проверяется. `SetUp()` по-прежнему проверяет состояние аппаратуры и занятость ресурсов. Подробнее: [Initialization.md](Initialization.md).

---

## 3. Инициализация

Порядок вызовов:

1. `SetRxParse(функция)` — установить парсер **до** начала приёма.
2. `SetUp(формат)` — настраивает USART и DMA, затем вывод DE (сначала в нём выставляется 0, потом он становится выходом).
3. Вызывать `Rx_Process()` в основном цикле.

На L0 в тех же позициях конструктора передаются именованные маршруты, а на G0/G4 — адреса физических каналов DMA. Оба DMA обязательны. Неверные привязки диагностирует конструктор, как у USART. Повторный `SetUp()` — ошибка до вызова `DeInit()`.

| FrameFormat | Линия | Значение |
| --- | --- | --- |
| `E8_1` | 8E1 | 8 бит данных, чётность even, 1 стоп-бит — стандарт RTU |
| `O8_1` | 8O1 | 8 бит данных, чётность odd, 1 стоп-бит |
| `N8_2` | 8N2 | 8 бит данных без чётности, 2 стоп-бита — стандарт RTU без чётности |
| `N8_1` | 8N1 | Старый формат по умолчанию, оставлен для существующих устройств |

Формат задаётся только в `SetUp()`. Для 8E1/8O1 USART настраивается на 9-битное слово, последний бит которого — чётность; полезных бит остаётся 8, и DMA продолжает работать с байтами.

---

## 4. Приём

Вызывайте `Rx_Process()` из `main` часто. Каждый вызов:

1. Если приём не запущен (и нет ожидающего пакета) — запускает RX DMA в буфер приёма.
2. Если пакет готов:
   - пакет из 3 байт и меньше или отсутствие парсера → пакет отбрасывается;
   - проверяется CRC; при совпадении вызывается ваш парсер с данными **без** 2 байт CRC;
   - при несовпадении пакет молча отбрасывается;
   - признак «пакет готов» сбрасывается, и следующий вызов снова запускает приём.

После ошибки приёма следующий `Rx_Process()` запускает приём заново.

**Один буфер приёма, без очереди.** Готовый пакет лежит в буфере, пока его не обработает `Rx_Process()`; приём возобновляется только на следующем вызове. Пока DMA остановлен или работает парсер, входящие байты могут потеряться. Успевать обрабатывать пакеты и обеспечивать паузы ведущего — задача приложения.

**Правила для парсера:**

- вызывается в контексте `main`, не из прерывания;
- `data` указывает в буфер приёма — не сохраняйте указатель после возврата, следующий пакет его перезапишет.

**Определение конца пакета:**

- F4/F7: IDLE запрашивает остановку DMA; пакет публикуется из прерывания DMA RX после подтверждения остановки.
- G0/L0/G4: последний запрос DMA должен быть обслужен до остановки по IDLE, как описано для USART.
- Пакеты с ошибками линии в парсер не передаются.

Подробности о счётчике и кеше: [UART.md](UART.md).

---

## 5. Ответ

Master и Slave используют общую функцию [`crc16_modbus(data, len)`](crc/crc16.h). Модуль `MODBUS` автоматически подключает `CRC16`. Для отдельного использования выберите `CRC16` или соберите `crc/crc16.c`. По умолчанию на каждый байт приходится одно обращение к таблице размером 512 байт во Flash. Для побитового расчёта без таблицы добавьте `crc16_modbus_runtime` в `defines` файла `project.json`. Для `123456789` результат равен `0x4B37`, на линии передаются байты `37 4B`.

```cpp
uint8_t* reply = bus.GetTxBufferPtr();
if (reply) {
    reply[0] = 1; // Адрес; содержимое ответа определяет приложение.
    reply[1] = 3;
    reply[2] = 0;
    SysStatus sent = bus.SendData(3); // Добавит CRC и запустит DMA.
    // OK = запуск, а не завершение на проводе.
}
// Если передумали отправлять подготовленный ответ:
SysStatus cancelled = bus.CancelTxBuffer();
```

**Отправка ответа:**

1. `GetTxBufferPtr()` резервирует буфер ответа. `nullptr` — занято или не выполнен `SetUp()`.
2. Заполните до **254** байт (ещё 2 зарезервированы под CRC).
3. `SendData(len)` дописывает CRC (младший байт первым, побайтно — без невыровненного 16-битного доступа), поднимает DE и запускает TX DMA.

После `OK` от `SendData()` буфер менять нельзя.

| Результат `SendData()` | Значение |
| --- | --- |
| `OK` | Передача **запущена** (ещё не завершена на линии). |
| `NotInit` | Не выполнен `SetUp()`. |
| `Busy` | Предыдущий ответ ещё передаётся. |
| `Error` | `len` равен 0 или больше 254, либо буфер не был зарезервирован. |

Если запуск DMA не удался, DE сразу опускается, а подготовленный ответ сохраняется — можно повторить `SendData()` или вызвать `CancelTxBuffer()`.

**Когда опускается DE?** Не по окончании DMA, а по флагу USART **TC** (передача завершена: последний стоп-бит покинул вывод):

- `Send_DMA()` сбрасывает старый флаг TC перед передачей. `OnDmaTxComplete()` разрешает прерывание USART TC по завершении DMA;
- обработчик TC опускает DE, освобождает буфер и выключает только источник прерывания TC;
- ошибка DMA TX тоже опускает DE и освобождает буфер;
- ошибка приёма передачу ответа **не** прерывает.

Обработчики ничего не ждут и не меняют реестр прерываний или NVIC.

**`CancelTxBuffer()`** — отказаться от зарезервированного, но не отправленного ответа:

| Результат | Когда |
| --- | --- |
| `OK` | Буфер был зарезервирован или свободен — теперь свободен. |
| `Busy` | Ответ на линии; отменить нельзя. |
| `NotInit` | До `SetUp()`. |

**Кеш F7:** оба внутренних буфера выровнены по 32 байтам и занимают собственные кеш-линии; управляющие поля с ними линию не делят. Обслуживание кеша выполняет USART через System.

**`DeInit()`** (из `main`): освобождает USART/DMA, опускает DE и освобождает буфер ответа. Передаваемый ответ обрывается — если он должен дойти целиком, сначала дождитесь TC (`GetTxBufferPtr()` снова возвращает не-`nullptr`). GPIO и тактирование освобождаются по правилам USART.

---

## 6. Примеры использования

### Полный парсер приложения и отмена подготовленного ответа

В заголовке приложения `modbus_board.hpp` задаются экземпляр USART, скорость, выводы, маршруты DMA и адрес ведомого. Парсер возвращает эхо на запрос с условным кодом функции `0x41`. Он проверяет адрес и функцию до резервирования буфера ответа. Парсер получает кадр без CRC, а `SendData()` добавляет CRC при отправке. Если отправка не запустилась, `CancelTxBuffer()` освобождает резервирование.

```cpp
#include "Modbus-slave.hpp"
#include "modbus_board.hpp"
#include <cstring>

constinit ModbusRTU_Slave slave(modbus_port, modbus_baud,
    modbus_tx, modbus_rx, modbus_direction, modbus_tx_dma, modbus_rx_dma);

void Parse(uint8_t* request, uint32_t length)
{
    if (length < 2 || length > 254 ||
        request[0] != modbus_unit_id || request[1] != 0x41) return;

    uint8_t* reply = slave.GetTxBufferPtr();
    if (!reply) return;
    std::memcpy(reply, request, length);
    if (slave.SendData(length) != SysStatus::OK)
        slave.CancelTxBuffer();
}

SysInitStatus SetUpSlave()   // После инициализации System и RCC.
{
    slave.SetRxParse(Parse);
    return slave.SetUp(ModbusRTU_Slave::FrameFormat::E8_1);
}

void PollSlave()              // Вызывать из main после успешной настройки.
{
    slave.Rx_Process();
}
```

---

## 7. Угловые случаи

| Ситуация | Поведение |
| --- | --- |
| Ведущий делает паузу внутри кадра | Строгие t1.5/t3.5 не реализованы; кадр может разрезаться по IDLE и не пройти CRC. |
| Ответ длиннее 254 байт | `SendData()` вернёт `Error`. |
| Парсер сохраняет указатель `data` | Нельзя — буфер переиспользуется следующим приёмом. |
| Отменить или изменить ответ на линии | Невозможно — `CancelTxBuffer()` вернёт `Busy`. |
| `DeInit()` во время ответа | Ответ обрывается; если он нужен целиком, сначала дождитесь TC. |

---

## 8. Ведущий Modbus RTU

`ModbusRTU_Master` запускает один запрос за раз и завершает его при вызове `Process()`. Приложение задаёт адрес ведомого, смещения регистров и момент отправки следующего запроса. Публичный интерфейс описан в [Modbus-master.hpp](Interfaces/Modbus-master.hpp).

### Подключение и настройка

1. Включите `MODBUS`. Модуль подключает UART, DMA, CRC16 и каталог заголовков `Interfaces`. Сейчас он собирает только исходник Slave. В проекте на `stm32_cmake_base` добавьте исходник Master в `driver_sources` файла `project.json`. В другой системе сборки добавьте `Modbus-master.cpp` один раз в цель приложения.

   ```json
   "drivers": ["MODBUS"],
   "driver_sources": ["Drivers/Interfaces/Modbus-master.cpp"]
   ```

2. Выберите экземпляр USART, его выводы TX/RX и оба маршрута DMA по правилам из [раздела 2](#2-постоянная-инициализация-и-диагностика-конструктора). Передайте функцию счётчика миллисекунд, доступную из main и IRQ, например `System::GetTick`. Опциональный выход управления соединяется с DE и инверсным RE. Высокий уровень включает передачу, низкий — приём. Передайте `PIN{}`, если направлением управляет внешний узел.
3. Разместите объект Master в ОЗУ, доступном выбранному DMA. Внутренний буфер кадра на 256 байт сначала используется для TX, затем для RX. На F7 буфер выровнен по кеш-линии, операции с кешем выполняет USART.
4. После инициализации System и RCC вызовите `SetUp(формат)` и проверьте `SysInitStatus::InitOK`. Скорость, чётность и стоп-биты должны совпадать у всех участников шины. Форматы перечислены в [разделе 3](#3-инициализация). Без аргумента `SetUp()` выбирает 8N1.

В `modbus_board.hpp` объявите `modbus_port` как `constexpr`-ссылку на выбранный `USART::Instance`, а `modbus_baud` как константу скорости. Выводы `modbus_tx`, `modbus_rx` и `modbus_direction` имеют тип `constexpr PIN`, а обе привязки DMA — `constexpr USART::DMAReq`. Для одного USART выберите одну роль.

```cpp
#include "Modbus-master.hpp"
#include "modbus_board.hpp"

using Master = ModbusRTU_Master;

constinit Master bus(modbus_port, modbus_baud, modbus_tx, modbus_rx,
    modbus_tx_dma, modbus_rx_dma, System::GetTick, modbus_direction);

SysInitStatus SetUpMaster()   // После инициализации System и RCC.
{
    return bus.SetUp(Master::FrameFormat::E8_1);
}
```

`DeInit()` объявлен в заголовке Master, но в текущей версии у него нет реализации. В примерах Master настраивается один раз при запуске и работает до конца выполнения программы.

### Запросы и время жизни буферов

| Вызов | Функция | Количество и буфер |
| --- | --- | --- |
| `Read(slave, address, count, values, timeout_ms)` | `0x03` Чтение Holding Registers | 1–125 слов в буфере для результата |
| `Read(slave, address, count, values, timeout_ms, Master::ReadType::Input)` | `0x04` Чтение Input Registers | 1–125 слов в буфере для результата |
| `WriteSingleRegister(slave, address, value, timeout_ms)` | `0x06` Запись одного регистра | Одно слово передаётся по значению |
| `WriteMultipleRegisters(slave, address, count, values, timeout_ms)` | `0x10` Запись нескольких регистров | 1–123 слова копируются при вызове |

Адрес ведомого — от 1 до 247. Тайм-аут ответа задаётся в миллисекундах и должен быть больше нуля. Адрес регистра — 16-битное смещение от нуля. Последний адрес диапазона `address + count - 1` должен помещаться в 16 бит. Master поддерживает только адресные запросы и функции из таблицы.

Буфер чтения должен оставаться доступным для записи до конечного статуса. `Process()` заполняет его значениями `uint16_t` после проверки всего ответа. Приложение интерпретирует эти слова, в том числе значения из нескольких регистров. Буфер с данными для записи можно переиспользовать сразу после возврата из функции запуска.

| Результат запуска | Значение |
| --- | --- |
| `SysStatus::OK` | Запрос принят, DMA TX запущен. Статус обмена стал `Busy`. |
| `SysStatus::Busy` | Предыдущий запрос ещё выполняется. Продолжайте вызывать `Process()`. |
| `SysStatus::NotInit` | Настройка USART не завершена. |
| `SysStatus::Error` | Недопустимый аргумент или отказ при запуске передачи. |

При отказе `GetResult()` сохраняет результат предыдущего запроса. Привязывайте новый результат к запросу только после `SysStatus::OK`.

### От передачи до получения результата

1. Функция запуска собирает кадр, добавляет CRC, поднимает DE при наличии вывода и запускает DMA TX.
2. По завершении DMA TX включается прерывание USART TC. TC означает, что последний стоп-бит ушёл на линию. Драйвер переключает направление на приём, фиксирует начало отсчёта тайм-аута и запускает DMA RX.
3. Штатный приём заканчивается по UART IDLE. IRQ завершения приёма фиксирует время, а `Process()` в main проверяет кадр. Если кадр принят до истечения тайм-аута, поздний вызов `Process()` его не отклоняет. Кадр, завершившийся в момент истечения тайм-аута или позже, даёт `Timeout`. Если время вышло, а кадр не завершился, `Process()` останавливает RX. Тайм-аут отсчитывается от TC до завершения приёма всего ответа.
4. После `Process()` вызовите `GetResult()`. Он возвращает копию полей `status`, `function`, `slave`, `address`, `count` и `exception_code`. Итог доступен до следующего принятого запроса. Поля `address` и `count` описывают исходный запрос. Для `0x06` количество равно одному.

Запускайте запросы и вызывайте `Process()` и `GetResult()` из одного основного цикла. IRQ фиксируют транспортные события и их время. Приложение обрабатывает готовый результат в main. Приоритеты прерываний USART и его DMA должны исключать взаимное вытеснение.

| Статус обмена | Значение |
| --- | --- |
| `Idle` | Ни одного запроса ещё не принято. |
| `Busy` | Идёт передача, ожидание ответа или ожидание обработки в main. |
| `OK` | Ответ проверен. При чтении заполнен буфер приложения. При записи ведомый подтвердил адрес и значение (`0x06`) либо количество (`0x10`). |
| `Timeout` | Полный ответ не был получен до истечения тайм-аута. |
| `CRC_Error` | CRC ответа не совпал. |
| `UART_Error` | Ошибка USART, DMA или запуска RX. |
| `InvalidResponse` | Переполнение буфера или неверная длина кадра, адрес ведомого, функция, число байт регистров либо подтверждение записи. |
| `Exception` | Ведомый вернул функцию с установленным битом 7 и ненулевой `exception_code`. |

### Пример опроса в основном цикле

Адрес ведомого, диапазон регистров и интервалы передаёт приложение. Цикл читает по два регистра и обрабатывает каждый результат один раз. Запускайте его после успешного `SetUp()`. Выберите интервал с учётом паузы на линии и возможного запоздалого ответа после тайм-аута. Пример повторяет чтение. Возможность повторной записи после неопределённого результата приложение решает отдельно.

```cpp
void RunPolling(Master& bus, uint8_t unit_id, uint16_t first_register,
                Master::ReadType type, uint32_t timeout_ms, uint32_t interval_ms)
{
    uint16_t values[2]{};
    bool waiting = false;
    uint32_t last_attempt_ms = System::GetTick();

    for (;;) {
        bus.Process();
        const uint32_t now = System::GetTick();

        if (waiting) {
            const auto result = bus.GetResult();
            if (result.status != Master::Status::Busy) {
                waiting = false;
                last_attempt_ms = now;
                if (result.status == Master::Status::OK) {
                    // Использовать values[0] и values[1].
                } else {
                    // Обработать result.status и result.exception_code.
                }
            }
        } else if (now - last_attempt_ms >= interval_ms) {
            const auto start = bus.Read(unit_id, first_register, 2, values, timeout_ms, type);
            waiting = start == SysStatus::OK;
            last_attempt_ms = now;
            // При отказе в запуске обработать start отдельно.
        }

        // Здесь выполняются остальные задачи основного цикла.
    }
}
```

Для записи одного регистра или блока замените вызов `Read()` на одну из функций ниже. Тот же цикл ждёт перехода `GetResult()` из `Busy` и проверяет результат записи. Массив `words` и число слов `word_count` задаёт приложение.

```cpp
// Запись одного регистра.
auto start = bus.WriteSingleRegister(unit_id, first_register, value, timeout_ms);
```

```cpp
// Запись блока регистров.
auto start = bus.WriteMultipleRegisters(unit_id, first_register, word_count, words, timeout_ms);
```

UART IDLE может разделить ответ с паузой около одного символа внутри кадра. Интервалы t1.5/t3.5, повторы и обработка запоздалых ответов остаются задачей приложения. В RTU нет идентификатора транзакции, поэтому поздний ответ с совпадающими полями может быть принят за ответ на следующий запрос. См. [описание функций](https://www.modbus.org/docs/Modbus_Application_Protocol_V1_1b3.pdf) и [интервалы RTU](https://www.modbus.org/file/secure/modbusoverserial.pdf).

---

## См. также

- [Modbus over Serial Line, §2.5.1](https://www.modbus.org/file/secure/modbusoverserial.pdf) — кадры RTU, чётность и интервалы. Граница по IDLE, описанная выше, — осознанное проектное решение.
- [Initialization.md](Initialization.md)
- [UART.md](UART.md)
- [DMA.md](DMA.md)
- [GPIO.md](GPIO.md)
