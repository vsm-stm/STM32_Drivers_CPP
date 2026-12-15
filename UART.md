# UART / USART — Detailed Description

*[English](#english) · [Русский](#русский)*

---

## English

## Table of Contents

1. [Why This Is Needed](#1-why-this-is-needed)
2. [Constant Initialization and Constructor Diagnostics](#2-constant-initialization-and-constructor-diagnostics)
3. [Initialization and ownership](#3-initialization-and-ownership)
4. [Kernel clock and baud rate](#4-kernel-clock-and-baud-rate)
5. [Transfer contract](#5-transfer-contract)
6. [One packet at a time](#6-one-packet-at-a-time)
7. [DMA and cache](#7-dma-and-cache)
8. [Errors, FIFO and callbacks](#8-errors-fifo-and-callbacks)
9. [Usage Examples](#9-usage-examples)
10. [Edge Cases](#10-edge-cases)
11. [See Also](#see-also)

---

## 1. Why This Is Needed

`USART` is a byte-oriented serial port driver:

- **TX and RX are independent** — each can run its own operation at the same time.
- Three ways to transfer: **blocking**, **interrupt** and **DMA**.
- Asynchronous reception ends a **packet** on line idle (IDLE) or when the buffer is full.
- The constructor fixes the pins, the DMA channels and (F7/G0/L0/G4) the clock source.
- The UART and each DMA direction have their own interrupt handlers.

---

## 2. Constant Initialization and Constructor Diagnostics

Declare the object at file scope with `constinit` (or as `static constinit` inside a function). Arguments: `USART::_N::instance`, baud rate, named pins, optional DMA (named `_N::DMA::...` routes on F4/F7/L0, physical `DMAx_Channely_BASE` on G0/G4 — the USART supplies the request ID).

What happens with a wrong argument (e.g. a pin of another USART):

| Declaration | Result |
| --- | --- |
| `constinit` object | **Compilation error** with the reason text in the message, e.g. `USART: TX pin belongs to another peripheral`. |
| Object without `constinit` | Compiles; at start-up the constructor stops in `System::DebugTrap(reason)`. |

Every check calls `STM32_CONFIG_ERROR("reason")`: at compile time a GCC error containing the reason, at run time `System::DebugTrap(text)`. `constinit` is required by the usage contract but not enforced.

`SetUp()` still checks hardware state and occupied resources. The object keeps the instance reference plus one register pointer; null means "not set up" (cleared after a failed first `SetUp()` and by `DeInit()`). Details: [Initialization.md](Initialization.md).

---

## 3. Initialization and ownership

Use one driver object per hardware instance.

**One object controls one UART.** Initialize System/RCC first.

**`SetUp()`** applies:

- the clock source chosen in the constructor (default PCLK);
- oversampling ×16 for USART/UART;
- frame format 8N1 (default), 8E1, 8O1 or 8N2;
- PRESC = /1 where the peripheral has this register.

**Baud rate** is rounded to the nearest divider:

```text
BRR = (kernel_clock + baud/2) / baud,   16 ≤ BRR ≤ 65535,   baud ≤ kernel_clock / 16
```

LPUART uses `BRR = (256 * kernel_clock + baud/2) / baud` with `0x300 ≤ BRR ≤ 0xFFFFF` and `baud ≤ kernel_clock / 3`. Zero or unrepresentable baud returns `InitError`.

The selected `Instance` binds its BRR calculation. With section garbage collection, direct references to ordinary USART instances let the linker discard the LPUART calculator when the application uses no LPUART. The legacy pointer constructor can retain it through the runtime instance lookup. Constant frame and FIFO arguments let the compiler prepare the control-register values at the call site.

**Pins:** use `USART::_N::TX/RX`. `PIN{}` leaves that direction unused. The tables follow what the CMSIS device header declares:

| Family | Instances in the tables |
| --- | --- |
| F4/F7 | UART/USART 1…8, where present, and UART9/10 on STM32F413/F423 |
| G0 | USART1…6 and LPUART1/2, where present |
| G4 | USART1…3, UART4/5 and LPUART1, where present. STM32G414 CMSIS exposes USART1/2 without USART3 |
| L0 | USART1/2/4/5 and LPUART1, where present |

LPUART instances are named `USART::_LP1` and `USART::_LP2` where present. Check the package pinout before selecting TX and RX. On STM32F413/F423, UART9 and UART10 use `USART::_9` and `USART::_10`. Their listed DMA routes share DMA2 streams 0 and 7. [STM32F413/F423 reference manual, DMA2 request mapping](https://www.st.com/resource/en/reference_manual/rm0430-stm32f413423-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=219)

**Interrupt ownership:**

- `SetUp()` registers the object on the UART vector once and checks the result. Do not register it manually.
- A repeated `SetUp()` → `InitError` until `DeInit()`.
- `IRQ_en()` changes only peripheral source bits. Finishing a transfer disables its sources but never unregisters.
- `DeInit()` removes only this object's registrations; other handlers on shared vectors stay.
- Call setup/teardown from `main`. The object must outlive its registration; the destructor does **not** call `DeInit()`.

**`UART_USE_ATOMIC`** (in `uart.hpp`, default `0`) — how control bits (CR1/CR3, `IRQ_en`/DMA enable) and the UART's RCC clock fields are updated:

| Value | Update method |
| --- | --- |
| `0` | plain `SET_BIT`/`CLEAR_BIT`/`MODIFY_REG` |
| `1` | ST `ATOMIC_*`: LDREX/STREX with retry on F4/F7/G4. Short PRIMASK mask/restore per update on G0/L0 |

- Set `UART_USE_ATOMIC=1` in `project.json` under `defines` and rebuild the drivers and application. The fallback value is in `uart.hpp`. [Compile-time driver settings](ReadMe.md#compile-time-driver-settings)
- Chosen by the preprocessor — no run-time branch.
- It protects individual register updates only. Serializing transfer calls, buffer/state access and setup/teardown is still the caller's job.
- Status reads, SR/ICR flag clearing and whole-register initialization are always direct accesses.

---

## 4. Kernel clock and baud rate

On F7/G0/L0/G4, `USART::ClockSource` follows both DMA arguments; the new shared cache policy follows the clock source:

| Source | Frequency used for BRR |
| --- | --- |
| `PCLK` (default) | this instance's APB clock |
| `SYSCLK` | system clock before the AHB divider (derived from HCLK and HPRE) |
| `HSI` | 16 MHz. G0 takes HSI before HSIDIV. L0 uses 4 MHz when HSIDIVF is set |
| `LSE` | 32768 Hz |

```cpp
// F7/G0/L0/G4; the caller enables HSI and waits for HSIRDY before SetUp().
constinit USART link(USART::_1::instance, 115200, USART::_1::TX::PB6, USART::_1::RX::PB7,
                     {}, {}, USART::ClockSource::HSI);
SysInitStatus status = link.SetUp();
```

- `SetUp()` only **checks** that HSI/LSE is on and ready; it never starts or waits for an oscillator. Not ready → `InitError` before any UART configuration.
- Instances without an RCC clock selector accept only `PCLK`; anything else → `InitError`.
- F4 has no such argument — always PCLK.
- The source is fixed for the object's life, including across `DeInit()`/`SetUp()`. Keep the oscillator running and RCC dividers unchanged while the UART is in use.
- `SetBaud()` uses the same source and returns `Error` if it is no longer ready.
- With ×16 oversampling, LSE limits ordinary USART to 2048 baud. LPUART can use LSE at 9600 baud.

For LPUART, the driver computes `BRR = round(256 * kernel_clock / baud)` and requires BRR in `0x300…0xFFFFF` with `baud <= kernel_clock / 3`. The existing blocking, IRQ and DMA methods apply to asynchronous data exchange. Wake-up from Stop requires separate peripheral and power configuration. [ST AN4991](https://www.st.com/resource/en/application_note/an4991-how-to-wake-up-an-stm32xx-series-microcontroller-from-lowpower-mode-with-the-usart-or-the-lpuart-stmicroelectronics.pdf)

---

## 5. Transfer contract

| Mode | Methods | Length | Completion |
| --- | --- | --- | --- |
| Blocking | `Send` / `Receive` | any non-zero `uint32_t` | timeout covers the whole call |
| IRQ | `Send_IRQ` / `Receive_IRQ` | 1…65535 | RX ends on full buffer or IDLE |
| DMA | `Send_DMA` / `Receive_DMA` | 1…65535 | DMA set up by `SetUp()`; RX ends on full buffer or IDLE |

**Status codes:**

| Result | When |
| --- | --- |
| `NotInit` | before `SetUp()` |
| `Error` | null pointer, zero/too large length or missing required DMA |
| `Busy` | an operation is already running in that direction |

TX and RX run independently. After `Error` or `Timeout` a new operation may be started.

Start validates direction status, buffer/length once, and the required DMA
selection for DMA methods. `NotInit`/`Busy` are returned directly from the status;
there is no second register-pointer or TE/RE check. The caller selects a direction
configured by the constructor pins and preserves that hardware configuration.
`SetUp()` registers the selected DMA channels and enables their NVIC vectors.
`PrepareTransfer()` programs the buffer and enables TC/TE and, on F4/F7, DME
in one control-register update at the start of each transfer. NVIC is managed
during setup. UART sources are enabled together with one update per control register.

**What TX "OK" means:**

- `Send()` → all bytes were handed to the UART.
- `Send_IRQ`/`Send_DMA` → the source buffer may be reused.
- In both cases **the last stop bit may still be on the wire**. For physical completion (e.g. before releasing RS-485 DE) use the UART **TC** event / `OnTC()`.

**`SetBaud(baud)`:** validates the divider, writes BRR with UE = 0, stores the new rate and restores only the previous UE bit (other CR1 bits are kept). Returns `NotInit`, `Error` or `Busy` if the change cannot be made. The `Busy` check covers only the software operation — **you** must make sure the last stop bit has left the pin (wait for TC) before changing the baud rate.

**Blocking calls** need a running System tick ([System.md](System.md)). Blocking `Receive()` reads exactly the requested number of bytes and does not set the asynchronous "packet ready" flag.

---

## 6. One packet at a time

`Receive_IRQ`/`Receive_DMA` starts a **fresh packet** and clears the previous ready flag, count and overflow counter.

`AbortRx()` cancels an active `Receive_IRQ` or `Receive_DMA` from main. It discards partial data, waits for DMA EN=0 when needed and leaves RX ready for another receive. It preserves a completed packet, TX, DMA ownership and IRQ registrations. Cancellation generates no completion or error callback.

**End of packet on IDLE — F4/F7 with DMA** (no waiting inside interrupts):

1. Disable the UART RX interrupt sources and DMA requests (DMAR).
2. Request a DMA stop and return from the USART handler; RX stays `Busy`.
3. The DMA RX "transfer complete" interrupt confirms the stop, reads the remaining count and invalidates the written bytes in the cache.
4. Any byte still pending in the UART/FIFO is appended if it fits.
5. Publish the byte count, `OK` and the ready flag.

Notes:

- On F4 the SR/DR read that clears IDLE happens after the DMA stops; a pending RXNE byte is kept when there is room.
- A packet is never published twice (DMA TC and IDLE cannot both complete it).
- With DMA RX on F4/F7, `OnIdle()` runs in the **DMA RX** interrupt (after the stop); with IRQ reception it runs in the USART interrupt.
- The USART handler and its DMA handlers must not preempt each other for the same object.

**End of packet on IDLE on G0/G4/L0.** IDLE disables DMAR, requests the DMA stop and completes the packet in the USART interrupt. A full buffer completes in the DMA RX interrupt. After the stop request, the driver reads the current status to catch a pending byte or FIFO tail.

> **Condition for G0/G4/L0.** the last DMA request must already be serviced when IDLE stops the transfer. Aborting an active DMA transfer can leave CNDTR inaccurate; such a packet is discarded without reading its DMA length. Arbitrary abort with recovery of partial data is not supported. No `Process()` call or completion timer is used.

**Reading the result:**

```cpp
if (uart.GetDataReceivedFlag()) {
    uint32_t count = uart.GetDataReceivedCount();   // pure read
    // ... use buffer[0..count) ...
    uart.ClearDataReceivedFlag();                   // clears ready + count
    uart.Receive_DMA(buffer, sizeof(buffer));       // re-arm
}
```

- `GetDataReceivedCount()` changes nothing: 0 while `Busy` or with no completed packet, otherwise the count.
- Consume the buffer **before** clearing the flag and starting the next receive.
- `GetOverflow()` tests `data_overflow_count != 0` (no separate flag). The `uint32_t` counter wraps without saturation — wrapping to 0 also clears the reported overflow.
- `GetOverflowCount()` reads **and clears** the counter; call it after reception has stopped. A new `Receive` also resets it.

> **Not continuous reception.** DMAR = 0 stops DMA requests but not the receiver. Bytes arriving before the next `Receive` can fill RDR/FIFO or cause an overrun (ORE). A new `Receive` discards stale input and errors before arming the buffer. This is packet reception with explicit re-arming, not gap-free streaming.

---

## 7. DMA and cache

**DMA buffer policy.** The last constructor argument is `System::CachePolicy`, fixed for the object. `Cacheable` is the default and accepts any valid DMA buffer, including non-cacheable memory; the F7 driver performs its normal cache operations without detecting the memory region. `NonCacheable` skips every cache call for both TX and RX. The application must then place **every** buffer used by that object entirely in DTCM or non-cacheable MPU memory; a cacheable buffer in this mode is a caller error. The policy does not place buffers or configure MPU. F4/G0/G4/L0 perform no cache operations with either value. DMA completion and buffer ownership requirements remain unchanged.

F7 example (supply only non-cacheable buffers to this object):

```cpp
using U = USART::_3;
constinit USART port(U::instance, 115200, U::TX::PD8, U::RX::PD9,
    U::DMA::TX_DMA1_Stream3, U::DMA::RX_DMA1_Stream1,
    USART::ClockSource::PCLK, System::CachePolicy::NonCacheable);
```

**Binding.** Pass DMA requests right after the pins:

```text
USART(instance, baud, tx_pin, rx_pin, dma_tx = {}, dma_rx = {} [, clock_source])
```

- F4/F7: named requests (`_N::DMA::TX_DMA2_Stream7`…) already contain stream, channel and direction.
- L0 uses named routes carrying the channel and CSELR selector, for example `_LP1::DMA::RX_DMA1_Channel6` on L072.
- G0/G4 use `DMAx_Channely_BASE`. The USART selects the TX/RX request.
- The USART **embeds** both `DMA_Sx` objects — there is no external DMA object, manual DMA `SetUp()` or `AttachDMA()`.
- With `constinit` the constructor checks request validity, owner, direction and that TX/RX use different resources, at compile time.
- The deprecated CMSIS-pointer constructor additionally looks up the instance at run time.
- DMA binding does not prevent blocking or IRQ transfers.

**`SetUp()` and DMA:** configures byte size, memory increment, direction and the data register; acquires the resources. It rejects repeated setup and invalid/busy hardware resources; on failure it releases only what this call acquired. `DeInit()` releases DMA but keeps the constructor bindings for a later `SetUp()`.

**Interrupt slots:**

- USART, DMA TX and DMA RX have separate handlers. When TX and RX DMA share one vector, that vector needs **two** registry slots for this UART.
- Shared UART vectors also consume registry capacity. Using all four G0B0/B1 USART3…6 needs at least **four** slots in `irq_registry_settings.hpp` (not configurable through CMake). LPUART1 adds a fifth handler when using the same vector on G0B1/C1. USART4/5 share a vector on L0. A full row returns `InitError`.

**Routes and request tables:**

- USART1 DMA2_Stream5 / CH4 is named `RX_DMA2_Stream5` — it is an RX route.
- UART7/8 routes and G0 USART3…6 request IDs are provided where those peripherals exist.
- The USART reads owner/direction from the named request; the old duplicated UART DMA route table was removed. SPI and ADC validate their requests in the constructor too.
- `GetErrorFlags()` reads hardware error flags. The UART enables TC/TE and, on F4/F7, DME interrupts.

**Cache maintenance** is done by the UART through [System helpers](System.md):

| Handover | Operation |
| --- | --- |
| CPU → TX DMA | `CacheClean(buffer, length)` |
| CPU → RX DMA | `CacheCleanInvalidate(buffer, capacity)` |
| RX DMA → CPU | stop first, then `CacheInvalidate(buffer, actual DMA count)` |

- On F4/G0/G4/L0 cache operations and their argument evaluation are compiled out.
- On F7 only `Cacheable` invokes System/CMSIS. `NonCacheable` skips the calls; no address, MPU/linker-region or D-cache enable check is performed.
- There is one UART implementation — no buffer-specific `#ifdef`.

**Cacheable RX buffers on F7** must own every 32-byte line they touch, including padding. No unrelated object may share those lines, and the CPU must not touch them while DMA owns the buffer. Packet lengths need not be multiples of 32 — e.g. 64 bytes of aligned storage can receive up to 37 bytes:

```cpp
alignas(32) static uint8_t packet[64];
uart.Receive_DMA(packet, 37);
```

Cost grows with the number of touched lines, dirty write-backs and barriers; no benchmark was made. Background: [ST AN4839](https://www.st.com/resource/en/application_note/an4839-level-1-cache-on-stm32f7-series-and-stm32h7-series-stmicroelectronics.pdf).

---

## 8. Errors, FIFO and callbacks

**Errors:**

- Line errors PE/FE/NE/ORE are checked through a common mask of enabled errors.
- DMA errors take precedence over completion.
- The affected operation stops, becomes `Error` and calls `OnError(uint32_t errors)` **once** with the combined mask (bits `Parity`, `Framing`, `Noise`, `Overrun`, `DmaTx`, `DmaRx`).
- A faulty RX packet is never published as ready.
- For blocking `Receive`, `OnError` runs in the caller's context; for asynchronous transfers — in the interrupt.

**Callbacks** (protected virtual):

`OnIdle()` only notifies a successful IDLE-ended packet. RX is already stopped,
its tail/count/cache handling is complete and status/ready are published.
`OnDmaRxComplete()` similarly notifies capacity completion without calling
`OnIdle()`. `OnDmaTxComplete()` runs after DMA cleanup and TX OK. Existing calls
to these empty base methods remain valid but do no processing. Error packets
call `OnError()` instead; their contents must be discarded. No new state flags,
`Process()` method or waiting loops are involved.

IRQ reception and stopped-DMA reception have separate completion paths, with
one common result publication. Byte callbacks only move bytes; packet readiness
is published once after they return. An IDLE tail filling the buffer therefore
does not stop/publish it a second time. On F4/F7 DMA IDLE, UART RX sources/DMAR
are disabled once (one CR1 and one CR3 update), then the DMA IRQ performs only
buffer handover. Normal DMA capacity uses the known full length without reading
NDTR/CNDTR; an IDLE stop reads the final remaining count.

| Callback | Type | Override rule |
| --- | --- | --- |
| `OnRxByte`, `OnTxEmpty` | byte-buffer handling | call the base to keep storage/cursor/count handling |
| `OnIdle`, `OnDmaTxComplete`, `OnDmaRxComplete`, `OnTC`, `OnError` | notifications after standard processing | empty by default; no base call required |

No `Register`/`Unregister`, `SetUp()` or `DeInit()` from callbacks.

**Inside the USART interrupt.** The initial status, CR1 and CR3 snapshot selects active sources and DMA gates. The parity/error enable bits are decoded only when a receive error flag is set. On G0/G4 the RX FIFO budget comes from the same CR1 snapshot, and TX uses the initial status for the first byte. Further FIFO accesses check the current status. TCIE and TC are re-read after TX handling because callbacks may enable TCIE and writing DR/TDR clears TC.

**Work per interrupt entry is bounded:** at most the hardware FIFO depth per direction — 8 words on G0/G4 with FIFO enabled, otherwise one byte. On IDLE the normal RX draining is skipped; the IRQ/DMA completion path handles the tail with the same bound before notifying `OnIdle`. The handler never waits for future bytes; remaining data is serviced by later interrupts. Hardware oversampling does not multiply CPU interrupts.

**FIFO on G0/G4.** allowed only for instances listed in `IS_UART_FIFO_INSTANCE`. Threshold codes 0…5; `FIFO_TH::all` = 5 (RX full / TX empty). On F4/F7/L0 select `FIFO::NO`. Ordinary USART uses ×16 oversampling.

**Frame format** is chosen once in `SetUp(fifo, tx_threshold, rx_threshold, FrameFormat::E8_1 / O8_1 / N8_2 / N8_1)`. All formats carry 8 data bits; parity uses the ninth hardware bit. The legacy `SetParity()` still ignores its argument — use `FrameFormat`.

---

## 9. Usage Examples

Additional complete scenarios below are independent configurations. Call setup functions from main after System/RCC initialization, unless the example explicitly configures RCC. Do not run examples that own the same peripheral simultaneously.

- [Blocking byte echo](#blocking-byte-echo)
- [DMA packet reception on F4/F7, G0/G4 and L0](#dma-packet-reception-on-f4f7-g0g4-and-l0)
- [DMA transmission without RX](#dma-transmission-without-rx)
- [LPUART with DMA on G0, G4 and L0](#lpuart-with-dma-on-g0-g4-and-l0)
- [Adding application work through inheritance](#adding-application-work-through-inheritance)
- [IRQ packet reception with parity](#irq-packet-reception-with-parity)
- [RS-485 with a GPIO-controlled DE pin](#rs-485-with-a-gpio-controlled-de-pin)

### Blocking byte echo

This example uses USART2 on PA2/PA3. Call `Setup()` once from main, then call
`EchoByte()` in the main loop. Send one byte from the peer and wait for its echo
before sending the next one. `Timeout` means the call's 100 ms wait budget expired.

```cpp
#include "uart.hpp"
using U = USART::_2;

constinit USART port(U::instance, 115200, U::TX::PA2, U::RX::PA3);

void Setup() {
    if (port.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("USART setup");
}

SysStatus EchoByte() {
    uint8_t byte = 0;
    const auto status = port.Receive(&byte, 1, 100);
    return status == SysStatus::OK ? port.Send(&byte, 1, 100) : status;
}
```

### DMA packet reception on F4/F7, G0/G4 and L0

Copy one of these USART2 declarations and the common receive code below into
the same source file. PA3 is RX in all three examples. The TX pin and TX DMA
are omitted because this is an RX-only port.

**F4/F7.** Select the named DMA stream for USART2 RX.

```cpp
#include "uart.hpp"
using U = USART::_2;
constinit USART uart(U::instance, 115200, PIN{}, U::RX::PA3,
                     {}, U::DMA::RX_DMA1_Stream5);
```

**G0/G4.** Select a free physical DMA channel. The driver sets its DMAMUX
request to USART2 RX.

```cpp
#include "uart.hpp"
using U = USART::_2;
constinit USART uart(U::instance, 115200, PIN{}, U::RX::PA3,
                     {}, DMA1_Channel5_BASE);
```

**L0.** Select the named DMA channel for USART2 RX, which includes its CSELR
selection. This route is available on L010 and L072.

```cpp
#include "uart.hpp"
using U = USART::_2;
constinit USART uart(U::instance, 115200, PIN{}, U::RX::PA3,
                     {}, U::DMA::RX_DMA1_Channel5);
```

Call `SetupRx()` once and `PollRx()` from the main loop. RX completes on IDLE
or when 128 bytes have been received. Implement `HandlePacket()` in the
application and consume the buffer within that call. The buffer owns whole
32-byte cache lines for F7 and must be placed in DMA-accessible RAM. Leave
enough time between packets to process the previous one and re-arm reception.

```cpp
alignas(32) static uint8_t packet[128];
void HandlePacket(const uint8_t* data, uint32_t count);

void ArmRx() {
    if (uart.Receive_DMA(packet, sizeof packet) != SysStatus::OK)
        System::DebugTrap("USART RX start");
}

void SetupRx() {
    if (uart.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("USART setup");
    ArmRx();
}

void PollRx() {
    if (uart.GetDataReceivedFlag()) {
        HandlePacket(packet, uart.GetDataReceivedCount());
        uart.ClearDataReceivedFlag();
        ArmRx();
    } else if (uart.GetRxStatus() == SysStatus::Error) {
        // The failed packet was discarded. Arm a fresh receive.
        ArmRx();
    }
}
```

### DMA transmission without RX

This USART2 sends a four-byte status message. Call `SetupTx()` once, then
`SendStatus()` when a message is due. `SendStatus()` returns `OK` when DMA has
started. Check `uart.GetTxStatus()` for completion or an asynchronous error.
Keep the source buffer intact until TX completes. On F7 the aligned buffer
occupies its own cache line in DMA-accessible RAM.

```cpp
#include "uart.hpp"
using U = USART::_2;

#if defined(STM32G0) || defined(STM32G4)
constexpr auto tx_dma = DMA1_Channel4_BASE;
#elif defined(STM32L0)
constexpr auto tx_dma = U::DMA::TX_DMA1_Channel4;
#else  // STM32F4 / STM32F7
constexpr auto tx_dma = U::DMA::TX_DMA1_Stream6;
#endif
constinit USART uart(U::instance, 115200, U::TX::PA2, PIN{}, tx_dma);
alignas(32) static uint8_t message[32] = {'O', 'K', '\r', '\n'};

void SetupTx() {
    if (uart.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("USART setup");
}

SysStatus SendStatus() {
    return uart.Send_DMA(message, 4);
}
```

### LPUART with DMA on G0, G4 and L0

These examples use LSE at 9600 baud. Start LSE before calling `SetUp()`. Use
the same packet receive code as above with the object named `link` in place
of `uart`.

```cpp
#include "uart.hpp"
#if defined(STM32G0B1xx)
using U = USART::_LP2;
constinit USART link(U::instance, 9600, U::TX::PB6, U::RX::PB7,
                     DMA2_Channel3_BASE, DMA2_Channel4_BASE, USART::ClockSource::LSE);
#elif defined(STM32G474xx)
using U = USART::_LP1;
constinit USART link(U::instance, 9600, U::TX::PA2, U::RX::PA3,
                     DMA2_Channel1_BASE, DMA2_Channel2_BASE, USART::ClockSource::LSE);
#elif defined(STM32L072xx)
using U = USART::_LP1;
constinit USART link(U::instance, 9600, U::TX::PC4, U::RX::PC5,
                     U::DMA::TX_DMA1_Channel7, U::DMA::RX_DMA1_Channel6,
                     USART::ClockSource::LSE);
#endif
```

### Adding application work through inheritance

Override callbacks, not HandleIRQ(): the dispatch method is final. OnRxByte/OnTxEmpty need their base implementation to retain standard byte processing; OnIdle/OnTC/OnDma*Complete/OnError are notifications and need no base call. Byte callbacks do not run once per DMA byte. Call Setup from main after System/RCC, BeginReceive for a packet, and StartTransmit only when the previous physical transmission has ended. Enable TC after the last byte has been handed to the peripheral. Process the received buffer in main before rearming it; inspect GetRxStatus() on errors. The callback counters have one IRQ writer; serialize any main-side resets.

```cpp
#include "uart.hpp"
class AppUsart : public USART {
public:
    using USART::USART;
    volatile uint32_t byte_count = 0, tx_irq_count = 0;
    volatile uint32_t idle_count = 0, dma_rx_count = 0, dma_tx_count = 0;
    volatile uint32_t errors = 0;
    volatile bool wire_done = false;
protected:
    void OnRxByte(uint8_t byte) override {
        USART::OnRxByte(byte);
        byte_count = byte_count + 1;
    }
    void OnTxEmpty() override {
        USART::OnTxEmpty();
        tx_irq_count = tx_irq_count + 1;
        if (GetTxStatus() == SysStatus::OK) IRQ_en(IRQ::TC, ENABLE);
    }
    void OnIdle() override { idle_count = idle_count + 1; }
    void OnDmaRxComplete() override { dma_rx_count = dma_rx_count + 1; }
    void OnDmaTxComplete() override {
        dma_tx_count = dma_tx_count + 1;
        IRQ_en(IRQ::TC, ENABLE);
    }
    void OnTC() override {
        IRQ_en(IRQ::TC, DISABLE);
        wire_done = true;
    }
    void OnError(uint32_t mask) override { errors = mask; }
};
using U = USART::_2;
#if defined(STM32G0) || defined(STM32G4)
constinit AppUsart port(U::instance, 115200, U::TX::PA2, U::RX::PA3,
                       DMA1_Channel4_BASE, DMA1_Channel5_BASE);
#elif defined(STM32L0)
constinit AppUsart port(U::instance, 115200, U::TX::PA2, U::RX::PA3,
                       U::DMA::TX_DMA1_Channel4, U::DMA::RX_DMA1_Channel5);
#else  // STM32F4 / STM32F7
constinit AppUsart port(U::instance, 115200, U::TX::PA2, U::RX::PA3,
                       U::DMA::TX_DMA1_Stream6, U::DMA::RX_DMA1_Stream5);
#endif
alignas(32) static uint8_t rx[64], tx[32] = {'O', 'K', '\r', '\n'};
void Setup() {
    if (port.SetUp() != SysInitStatus::InitOK) System::DebugTrap("USART");
}
SysStatus BeginReceive(bool dma) {
    return dma ? port.Receive_DMA(rx, sizeof rx) : port.Receive_IRQ(rx, sizeof rx);
}
SysStatus StartTransmit(bool dma) {
    port.wire_done = false;
    return dma ? port.Send_DMA(tx, 4) : port.Send_IRQ(tx, 4);
}
```

### IRQ packet reception with parity

Configure the peer for 19200 baud, eight data bits, even parity and one stop
bit. Call `Setup()` once and `Poll()` from the main loop. Read the overflow count
before arming the next packet. A new receive resets it.

```cpp
#include "uart.hpp"
using U = USART::_2;
constinit USART link(U::instance, 19200, PIN{}, U::RX::PA3);
static uint8_t packet[32];
volatile uint32_t received_bytes = 0, overflow_bytes = 0;
void Setup() {
    if (link.SetUp(USART::FIFO::NO, USART::FIFO_TH::NO, USART::FIFO_TH::NO,
                   USART::FrameFormat::E8_1) != SysInitStatus::InitOK)
        System::DebugTrap("USART format");
    if (link.Receive_IRQ(packet, sizeof packet) != SysStatus::OK)
        System::DebugTrap("USART RX");
}
void Poll() {
    if (link.GetDataReceivedFlag()) {
        uint32_t count = link.GetDataReceivedCount();
        received_bytes = count; // Consume packet[0..count) here.
        overflow_bytes = link.GetOverflowCount();
        link.ClearDataReceivedFlag();
    } else if (link.GetRxStatus() != SysStatus::Error) {
        return;
    }
    if (link.Receive_IRQ(packet, sizeof packet) != SysStatus::OK)
        System::DebugTrap("USART rearm");
}
```

### RS-485 with a GPIO-controlled DE pin

This transmit example connects USART2 TX to the transceiver and uses PB0 as
active-high DE. Call `Setup()` once and `Reply()` from main. The TX interrupt
queues the last byte before enabling the UART TC interrupt. `OnTC()` drops DE
after the last stop bit. If the transceiver requires DE setup time before the
first bit, provide it before starting `Send_IRQ()`.

```cpp
#include "uart.hpp"

constinit PIN de(GPIOB_BASE, 0);
class Rs485Tx : public USART {
public:
    using USART::USART;

    SysStatus Reply(uint8_t* data, uint32_t count) {
        if (sending) return SysStatus::Busy;
        sending = true;
        de.SetLevel(true);
        const auto status = Send_IRQ(data, count);
        if (status != SysStatus::OK) {
            de.SetLevel(false);
            sending = false;
        }
        return status;
    }

protected:
    void OnTxEmpty() override {
        USART::OnTxEmpty();
        if (GetTxStatus() == SysStatus::OK) IRQ_en(IRQ::TC, ENABLE);
    }

    void OnTC() override {
        IRQ_en(IRQ::TC, DISABLE);
        de.SetLevel(false);
        sending = false;
    }

private:
    volatile bool sending = false; // Main starts TX; UART TC releases the bus.
};

using U = USART::_2;
constinit Rs485Tx bus(U::instance, 115200, U::TX::PA2);
static uint8_t reply[] = {'O', 'K', '\r', '\n'};

void Setup() {
    if (de.SetUp(PIN::TYPE::OUTPUT_PushPull) != SysInitStatus::InitOK ||
        bus.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("RS-485 setup");
}

SysStatus Reply() {
    return bus.Reply(reply, sizeof reply);
}
```

---

## 10. Edge Cases

| Situation | Behaviour |
| --- | --- |
| IDLE on the line | Ends the packet and stops RX DMA. This is **not** strict Modbus RTU t1.5/t3.5 framing. |
| G0/G4/L0: IDLE before the last DMA request was serviced | Must not happen — the final request has to be serviced before the IDLE stop. |
| TX DMA complete | Not physical completion — wait for TC before releasing DE or changing baud. |
| Bytes arrive between packets | May be lost or cause ORE until the next `Receive`. |
| Buffer/cache ownership, IRQ serialization | Application responsibility. |

---

## See Also

- [Initialization.md](Initialization.md)
- [DMA.md](DMA.md)
- [GPIO.md](GPIO.md)
- [IRQ_Registry.md](IRQ_Registry.md)
- [Modbus.md](Modbus.md)
- [ST USART F7 — clock sources](https://www.st.com/resource/en/product_training/STM32F7_Peripheral_USART.pdf)
- [ST RM0440 — G4 USART/LPUART and DMAMUX](https://www.st.com/resource/en/reference_manual/dm00355726-stm32g4-series-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf)
- [ST RM0376 — L0x2 USART/LPUART and CSELR](https://www.st.com/resource/en/reference_manual/rm0376-ultralowpower-stm32l0x2-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)
- [ST RM0444 — RCC/USART G0x1](https://www.st.com/resource/en/reference_manual/dm00371828.pdf)
- [ST AN4031 — F4/F7 DMA tables](https://www.st.com/resource/en/application_note/dm00046011-using-the-stm32f2-stm32f4-and-stm32f7-series-dma-controller-stmicroelectronics.pdf)

---

## Русский

## Содержание

1. [Зачем это нужно](#1-зачем-это-нужно)
2. [Постоянная инициализация и диагностика конструктора](#2-постоянная-инициализация-и-диагностика-конструктора)
3. [Настройка и владение](#3-настройка-и-владение)
4. [Источник тактирования и скорость](#4-источник-тактирования-и-скорость)
5. [Обмен и готовность пакета](#5-обмен-и-готовность-пакета)
6. [DMA, кеш и ошибки](#6-dma-кеш-и-ошибки)
7. [Совместимость](#7-совместимость)
8. [Источники для таблиц](#8-источники-для-таблиц)
9. [Примеры использования](#9-примеры-использования)
10. [Угловые случаи](#10-угловые-случаи)
11. [См. также](#см-также)

---

## 1. Зачем это нужно

`USART` — драйвер последовательного порта, работающий с байтами:

- **TX и RX независимы** — каждое направление может одновременно выполнять свою операцию.
- Три способа обмена: **блокирующий**, **через прерывания** и **через DMA**.
- Асинхронный приём завершает **пакет** по паузе на линии (IDLE) или при заполнении буфера.
- Конструктор закрепляет выводы, каналы DMA и (на F7/G0/L0/G4) источник тактирования.
- У UART и у каждого направления DMA свои обработчики прерываний.

---

## 2. Постоянная инициализация и диагностика конструктора

Объявляйте объект глобально с `constinit` (или как `static constinit` внутри функции). Аргументы: `USART::_N::instance`, скорость, именованные выводы, необязательные DMA (именованные маршруты `_N::DMA::...` на F4/F7/L0, физические `DMAx_Channely_BASE` на G0/G4 — номер запроса подставляет USART).

Что происходит при неверном аргументе (например, выводе другого USART):

| Объявление | Результат |
| --- | --- |
| Объект с `constinit` | **Ошибка компиляции**, текст причины — в сообщении, например `USART: TX pin belongs to another peripheral`. |
| Объект без `constinit` | Собирается; при старте конструктор останавливается в `System::DebugTrap(причина)`. |

Каждая проверка вызывает `STM32_CONFIG_ERROR("причина")`: при компиляции — ошибка GCC с текстом причины, во время работы — `System::DebugTrap(text)`. `constinit` обязателен по правилам использования, но не проверяется.

`SetUp()` по-прежнему проверяет состояние аппаратуры и занятость ресурсов. Объект хранит ссылку на instance и один указатель регистров; нулевой указатель — «не настроен» (обнуляется после неудачного первого `SetUp()` и в `DeInit()`). Подробнее: [Initialization.md](Initialization.md).

---

## 3. Настройка и владение

Для каждого экземпляра периферии используйте один объект драйвера.

**Один объект управляет одним UART.** Сначала настройте System и RCC.

**`SetUp()`** применяет:

- источник тактирования, выбранный в конструкторе (по умолчанию PCLK);
- oversampling ×16 для USART/UART;
- формат кадра 8N1 (по умолчанию), 8E1, 8O1 или 8N2;
- предделитель PRESC = /1 там, где есть этот регистр.

**Скорость** округляется до ближайшего делителя:

```text
BRR = (kernel_clock + baud/2) / baud,   16 ≤ BRR ≤ 65535,   baud ≤ kernel_clock / 16
```

Для LPUART используется `BRR = (256 * kernel_clock + baud/2) / baud` с пределами `0x300 ≤ BRR ≤ 0xFFFFF` и `baud ≤ kernel_clock / 3`. Для нулевой или непредставимой скорости возвращается `InitError`.

Способ расчёта BRR закреплён в `Instance`. При удалении неиспользуемых секций прямые ссылки на обычные экземпляры USART позволяют линкеру убрать расчёт для LPUART, если приложение его не использует. Старый конструктор с CMSIS-указателем может сохранить этот расчёт из-за поиска экземпляра во время работы. Для постоянных аргументов формата кадра и FIFO компилятор может подготовить значения регистров в месте вызова.

**Выводы:** используйте `USART::_N::TX/RX`. `PIN{}` оставляет направление неиспользуемым. Таблицы следуют тому, что объявлено в CMSIS-заголовке:

| Семейство | Экземпляры в таблицах |
| --- | --- |
| F4/F7 | UART/USART 1…8, при наличии, а также UART9/10 на STM32F413/F423 |
| G0 | USART1…6 и LPUART1/2, при наличии |
| G4 | USART1…3, UART4/5 и LPUART1, при наличии. У STM32G414 заголовок CMSIS объявляет USART1/2, USART3 отсутствует |
| L0 | USART1/2/4/5 и LPUART1, при наличии |

Для LPUART используются имена `USART::_LP1` и `USART::_LP2` при наличии. Перед выбором TX и RX проверьте распиновку корпуса. На STM32F413/F423 для UART9 и UART10 используются `USART::_9` и `USART::_10`. Для обоих в таблице DMA указаны потоки DMA2 Stream0 и Stream7. [Справочник STM32F413/F423, таблица запросов DMA2](https://www.st.com/resource/en/reference_manual/rm0430-stm32f413423-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=219)

**Владение прерываниями:**

- `SetUp()` один раз регистрирует объект на векторе UART и проверяет результат. Не регистрируйте его вручную.
- Повторный `SetUp()` → `InitError` до `DeInit()`.
- `IRQ_en()` меняет только биты источников в периферии. Завершение обмена выключает свои источники, но регистрацию не снимает.
- `DeInit()` останавливает DMA, освобождает свои ресурсы и удаляет только свои регистрации; другие обработчики общих векторов остаются.
- Настройку и освобождение вызывайте из `main`. Объект должен жить до снятия регистрации; деструктор `DeInit()` **не** вызывает.

**`UART_USE_ATOMIC`** (в `uart.hpp`, по умолчанию `0`) — способ изменения управляющих битов (CR1/CR3, включая `IRQ_en`/включение DMA) и полей тактирования UART в RCC:

| Значение | Способ |
| --- | --- |
| `0` | обычные `SET_BIT`/`CLEAR_BIT`/`MODIFY_REG` |
| `1` | `ATOMIC_*` от ST: LDREX/STREX с повтором на F4/F7/G4. На G0/L0 кратко маскируются прерывания с восстановлением прежнего PRIMASK |

- Добавьте `UART_USE_ATOMIC=1` в массив `defines` файла `project.json` и пересоберите драйверы и приложение. Значение по умолчанию задано в `uart.hpp`. [Настройки драйверов при компиляции](ReadMe.md#настройки-драйверов-при-компиляции)
- Выбор делает препроцессор — ветвления во время работы нет.
- Защищается только отдельное изменение регистра. Согласование вызовов обмена, доступа к буферам/состоянию и настройки/освобождения остаётся задачей вызывающего кода.
- Чтение статуса, сброс флагов SR/ICR и полная инициализация регистров — всегда прямые обращения.

---

## 4. Источник тактирования и скорость

На F7/G0/L0/G4 `USART::ClockSource` идёт после обоих аргументов DMA; за ним следует новая общая политика кеша:

| Источник | Частота для расчёта BRR |
| --- | --- |
| `PCLK` (по умолчанию) | частота APB данного USART |
| `SYSCLK` | системная частота до делителя AHB (вычисляется по HCLK и HPRE) |
| `HSI` | 16 МГц. На G0 берётся HSI до HSIDIV. На L0 при HSIDIVF = 1 берётся 4 МГц |
| `LSE` | 32768 Гц |

```cpp
// F7/G0/L0/G4: вызывающий код заранее включает HSI и ждёт HSIRDY.
constinit USART link(USART::_1::instance, 115200, USART::_1::TX::PB6, USART::_1::RX::PB7,
                     {}, {}, USART::ClockSource::HSI);
SysInitStatus status = link.SetUp();
```

- `SetUp()` только **проверяет**, что HSI/LSE включён и готов; запускать генератор и ждать его готовности должен вызывающий код. Не готов → `InitError` до настройки UART.
- Экземпляры без селектора тактирования RCC принимают только `PCLK`; иначе → `InitError`.
- На F4 этого аргумента нет — всегда PCLK.
- Источник неизменен всё время жизни объекта, в том числе после `DeInit()`/`SetUp()`. Пока UART используется, генератор должен работать, а делители RCC — не меняться.
- `SetBaud()` использует тот же источник и возвращает `Error`, если он перестал быть готов.
- При oversampling ×16 LSE ограничивает обычный USART скоростью 2048 бод. LPUART от LSE работает на 9600 бод.

Для LPUART драйвер вычисляет `BRR = round(256 * kernel_clock / baud)` и проверяет диапазон `0x300…0xFFFFF` и условие `baud <= kernel_clock / 3`. Для асинхронного обмена подходят те же блокирующие, IRQ- и DMA-методы. Пробуждение из Stop требует отдельной настройки периферии и питания. [ST AN4991](https://www.st.com/resource/en/application_note/an4991-how-to-wake-up-an-stm32xx-series-microcontroller-from-lowpower-mode-with-the-usart-or-the-lpuart-stmicroelectronics.pdf)

---

## 5. Обмен и готовность пакета

| Режим | Методы | Длина | Завершение |
| --- | --- | --- | --- |
| Блокирующий | `Send` / `Receive` | любая ненулевая `uint32_t` | таймаут на весь вызов, а не на байт |
| IRQ | `Send_IRQ` / `Receive_IRQ` | 1…65535 | приём заканчивается по заполнению или IDLE |
| DMA | `Send_DMA` / `Receive_DMA` | 1…65535 | приём заканчивается по заполнению или IDLE |

**Коды статуса:**

| Результат | Когда |
| --- | --- |
| `NotInit` | до `SetUp()` |
| `Error` | нулевой указатель, нулевая/слишком большая длина или нет нужного DMA |
| `Busy` | в этом направлении уже идёт операция |

После `Error`/`Timeout` можно запускать новую операцию. Блокирующим методам нужен работающий `System::GetTick()`. Блокирующий `Receive` читает ровно `len` байт и не выставляет флаг готовности асинхронного пакета.

При запуске один раз проверяются статус направления, буфер/длина и наличие
нужного DMA для DMA-методов. `NotInit`/`Busy` возвращаются прямо из статуса;
повторной проверки указателя регистров и TE/RE нет. Вызывающий код использует
направление, настроенное выводами конструктора, и сохраняет эту конфигурацию.
`SetUp()` регистрирует выбранные DMA-каналы и включает их векторы NVIC.
При каждом запуске `PrepareTransfer()` задаёт буфер и одним изменением
управляющего регистра включает TC/TE и DME на F4/F7. NVIC настраивается при
инициализации. Источники UART включаются вместе, одним изменением каждого управляющего регистра.

**Что означает «OK» при передаче:**

- `Send()` → все байты переданы в UART.
- `Send_IRQ`/`Send_DMA` → исходный буфер можно использовать повторно.
- В обоих случаях **последний стоп-бит может ещё передаваться**. Физическое завершение (например, перед снятием DE в RS-485) определяется событием UART **TC** / `OnTC()`.

**`SetBaud(baud)`:** проверяет делитель, записывает BRR при UE = 0, сохраняет новую скорость и восстанавливает только прежний бит UE (остальные биты CR1 сохраняются, с учётом `UART_USE_ATOMIC`). Возвращает `SysStatus`. Проверка `Busy` касается только программной операции — дождаться ухода последнего стоп-бита (TC) перед сменой скорости должен **вызывающий код**.

**Конец пакета по IDLE — F4/F7 с DMA** (без ожиданий в прерываниях):

1. Отключаются источники прерываний RX и запросы DMA (DMAR).
2. Запрашивается остановка DMA, обработчик USART сразу выходит; RX остаётся `Busy`.
3. Прерывание DMA RX «передача завершена» подтверждает остановку, читает остаток счётчика и обслуживает кеш.
4. Оставшийся в UART/FIFO байт добавляется, если есть место.
5. Публикуются длина, `OK` и флаг готовности.

Замечания:

- На F4 чтение SR/DR для сброса IDLE выполняется после остановки DMA.
- Пакет не публикуется дважды (DMA TC и IDLE не могут оба завершить одну операцию).
- При DMA RX на F4/F7 `OnIdle()` вызывается из прерывания **DMA RX** (после остановки); при приёме через IRQ — из прерывания USART.
- Обработчики USART и его DMA не должны вытеснять друг друга.

**Конец пакета по IDLE на G0/G4/L0.** IDLE отключает DMAR, запрашивает остановку DMA и завершает пакет в прерывании USART. Заполнение буфера обрабатывается в прерывании DMA RX. После запроса остановки драйвер читает текущий статус, чтобы дочитать оставшийся байт или хвост FIFO.

> **Условие для G0/G4/L0.** к моменту остановки по IDLE последний запрос DMA уже должен быть обслужен. Прерывание DMA посреди переноса может оставить CNDTR недостоверным; такой пакет отбрасывается без чтения длины из DMA. Восстановление частичных данных после произвольной остановки не поддерживается. `Process()` и дополнительный таймер завершения не используются.

`AbortRx()` отменяет активный `Receive_IRQ` или `Receive_DMA` из основного цикла. Метод отбрасывает неполный пакет, при работе с DMA дожидается EN=0 и разрешает новый приём. Уже готовый пакет, передача TX, ресурсы DMA и регистрация IRQ сохраняются. Отмена не вызывает обработчики завершения или ошибки.

**Чтение результата:**

- `GetDataReceivedCount()` ничего не сбрасывает: 0 при `Busy` или без готового пакета, иначе — длина.
- После обработки вызовите `ClearDataReceivedFlag()`, затем запустите следующий приём.
- `GetOverflowCount()` читает **и сбрасывает** счётчик; вызывайте после остановки приёма.

> **Это не непрерывный приём.** DMAR отключает запросы DMA, но не приёмник UART. До следующего запуска новые байты могут заполнить регистр/FIFO и вызвать переполнение (ORE). Следующий `Receive` удаляет старый ввод и ошибки. Приём без пауз эта модель не обеспечивает.

---

## 6. DMA, кеш и ошибки

**Политика DMA-буферов.** Последний аргумент конструктора — `System::CachePolicy`, неизменный для объекта. По умолчанию `Cacheable`: можно передавать любой допустимый DMA-буфер, включая некешируемую память; на F7 драйвер выполняет обычное обслуживание кеша без определения области памяти. `NonCacheable` пропускает все вызовы обслуживания кеша одновременно для TX и RX. В этом режиме приложение обязано размещать **все** используемые объектом буферы целиком в DTCM или некешируемой памяти MPU; передача кешируемого буфера — ошибка вызывающего кода. Политика не размещает буферы и не настраивает MPU. На F4/G0/G4/L0 при обоих значениях операций с кешем нет. Требования к завершению DMA и владению буфером сохраняются.

Пример F7 (этому объекту передаются только некешируемые буферы):

```cpp
using U = USART::_3;
constinit USART port(U::instance, 115200, U::TX::PD8, U::RX::PD9,
    U::DMA::TX_DMA1_Stream3, U::DMA::RX_DMA1_Stream1,
    USART::ClockSource::PCLK, System::CachePolicy::NonCacheable);
```

**Переполнение.** `GetOverflow()` проверяет `data_overflow_count != 0` (отдельного флага нет). Счётчик `uint32_t` переполняется без насыщения — после перехода через ноль `GetOverflow()` вернёт `false`. `GetOverflowCount()` читает и обнуляет счётчик после остановки приёма; новый `Receive` тоже его сбрасывает.

**Привязка DMA.** Описания `dma_tx` и `dma_rx` передаются после выводов, по умолчанию `{}`:

```text
USART(instance, baud, tx_pin, rx_pin, dma_tx = {}, dma_rx = {} [, clock_source])
```

- F4/F7: именованный `DMAReq` уже содержит поток, канал и направление.
- L0 использует именованные маршруты с каналом и селектором CSELR, например `_LP1::DMA::RX_DMA1_Channel6` на L072.
- G0/G4 используют `DMAx_Channely_BASE`. Запрос TX/RX выбирает USART.
- USART **содержит** оба объекта `DMA_Sx` внутри — отдельные DMA-объекты в приложении не создаются, `AttachDMA()` удалён.
- С `constinit` при компиляции проверяются принадлежность запроса, направление и разные ресурсы TX/RX — так же, как принадлежность выводов. Проверки во время работы с `DebugTrap` остались только у устаревшего конструктора с CMSIS-указателем. `Config` не нужен; дублирующая таблица маршрутов UART DMA удалена.
- На F7/G0/L0/G4 `ClockSource` идёт после обоих DMA.
- Привязки неизменны; блокирующие и IRQ-методы доступны и при наличии DMA.

**`SetUp()` и DMA:** захватывает выбранные ресурсы (занятость проверяется при захвате) и проверяет результаты настройки/регистрации. Повторная настройка — ошибка до `DeInit()`. При отказе освобождается только захваченное этим вызовом. `DeInit()` освобождает DMA, но сохраняет привязки для следующего `SetUp()`.

**Места в реестре прерываний:**

- У USART, DMA TX и DMA RX отдельные обработчики. Если TX и RX DMA делят один вектор, этому UART нужно **два** места в реестре. Сам реестр и пул адаптеров функций не меняются.
- Общие векторы UART тоже расходуют места. Для одновременной работы всех четырёх USART3…6 на G0B0/B1 нужно не менее **четырёх** мест в `irq_registry_settings.hpp` (через CMake не настраивается). LPUART1 на том же векторе G0B1/C1 добавляет пятый обработчик. На L0 USART4/5 делят вектор. Заполненная строка возвращает `InitError`.

**Обслуживание кеша** выполняет UART через функции System:

| Передача владения | Операция |
| --- | --- |
| CPU → TX DMA | `CacheClean(buffer, length)` |
| CPU → RX DMA | `CacheCleanInvalidate(buffer, capacity)` |
| RX DMA → CPU | сначала остановка, затем `CacheInvalidate(buffer, фактическое число байт)` |

- На F4/G0/G4/L0 cache-операции и вычисление их аргументов исключены при компиляции.
- На F7 System/CMSIS вызывается только при `Cacheable`. `NonCacheable` пропускает вызовы; адрес, регионы MPU/линкера и состояние включения D-cache не проверяются.
- Отдельной реализации UART для разных буферов нет.

**Кешируемый RX-буфер на F7** должен владеть всеми 32-байтными линиями, которые он задевает, включая выравнивающие байты. Пока работает DMA, процессор к этим линиям не обращается. Длина пакета может быть некратной 32, если выделенная память включает запас:

```cpp
alignas(32) static uint8_t packet[64];
uart.Receive_DMA(packet, 37);   // до 37 байт в 64-байтном выровненном буфере
```

Стоимость зависит от числа линий, записи «грязных» данных и барьеров; замеров нет.

**Ошибки:**

- Ошибки линии PE/FE/NE/ORE проверяются общей маской разрешённых ошибок.
- Ошибки DMA имеют приоритет над успешным завершением.
- Операция останавливается, получает `Error` и **один раз** вызывает `OnError(errors)` с общей маской (биты `Parity`, `Framing`, `Noise`, `Overrun`, `DmaTx`, `DmaRx`).
- Повреждённый RX-пакет никогда не помечается готовым.
- При блокирующем `Receive` callback вызывается в контексте вызывающего кода, при асинхронном обмене — из прерывания.

**Callback** (protected virtual):

`OnIdle()` только уведомляет об успешном завершении пакета по IDLE. Приём уже
остановлен, хвост/счётчик/кеш обработаны, статус и ready опубликованы.
`OnDmaRxComplete()` аналогично уведомляет о заполнении буфера, не вызывая
`OnIdle()`. `OnDmaTxComplete()` выполняется после очистки DMA и установки TX OK.
Старые вызовы этих пустых базовых методов допустимы, но обработки не выполняют.
Ошибочный пакет вызывает `OnError()`; содержимое такого буфера использовать
нельзя. Новых флагов состояния, `Process()` или циклов ожидания нет.

Приём через IRQ и остановленный DMA завершаются разными функциями с одной общей
публикацией результата. Байтовые callbacks только перемещают байты; готовность
пакета публикуется один раз после их возврата. Заполнение буфера хвостом IDLE
не вызывает повторного отключения и публикации. При DMA IDLE на F4/F7 источники
UART RX/DMAR отключаются один раз (по одному изменению CR1 и CR3), затем DMA IRQ
выполняет только передачу буфера процессору. При обычном DMA TC длина уже равна
вместимости, NDTR/CNDTR не читается; после IDLE читается итоговый остаток.

| Callback | Тип | Правило переопределения |
| --- | --- | --- |
| `OnRxByte`, `OnTxEmpty` | обработка байтового буфера | вызывайте базовую реализацию для записи/указателей/счётчиков |
| `OnIdle`, `OnDmaTxComplete`, `OnDmaRxComplete`, `OnTC`, `OnError` | уведомления после штатной обработки | по умолчанию пустые; вызов базовой реализации не нужен |

Из callback нельзя менять реестр и вызывать `SetUp()`/`DeInit()`.

**Внутри прерывания USART.** По начальному снимку status/CR1/CR3 определяются активные источники и разрешения DMA. Биты разрешения ошибок проверяются при наличии флага ошибки приёма. На G0/G4 предел чтения RX FIFO берётся из того же снимка CR1, а готовность TX к записи первого байта — из начального статуса. При следующих обращениях к FIFO читается текущий статус. TCIE и TC перечитываются после обработки TX, поскольку callback может включить TCIE, а запись DR/TDR сбрасывает TC.

**FIFO на G0/G4.** проверяется по возможностям конкретного USART. Код `FIFO_TH::all` исправлен на 5 (RX — полный FIFO, TX — пустой). На F4/F7/L0 доступен `FIFO::NO`. Обычный USART работает с oversampling ×16.

**Работа за один вход в прерывание ограничена** глубиной FIFO в каждом направлении: 8 слов на G0/G4 с включённым FIFO, иначе один байт. При IDLE обычное чтение RX пропускается; хвост с тем же пределом обрабатывает путь завершения IRQ/DMA до уведомления `OnIdle`. Новые байты не ожидаются: остаток обслуживается следующими прерываниями; после IDLE поступления относятся к следующему пакету.

**Формат кадра** выбирается один раз: `SetUp(fifo, tx_threshold, rx_threshold, FrameFormat::E8_1 / O8_1 / N8_2 / N8_1)`. Во всех вариантах 8 бит данных; чётность занимает девятый аппаратный бит слова. Старый `SetParity()` по-прежнему игнорирует аргумент — используйте `FrameFormat`.

---

## 7. Совместимость

- USART1 DMA2_Stream5 / CH4 называется `RX_DMA2_Stream5` — это маршрут RX.
- Добавлены `DMAReq` для UART7/8 и G0 USART3…6; исправлены AF USART1/4 на G0 и общие IRQ.
- Добавлены `DMA_Sx::CanUseRequest()` и `GetErrorFlags()`; остальные потребители DMA не менялись.
- Код, который рассчитывал на сброс флага в `GetDataReceivedCount()`, теперь должен явно вызывать `ClearDataReceivedFlag()`.
- Конструктор Modbus переведён на те же описания запросов; актуальные правила передачи/IDLE — в [Modbus.md](Modbus.md).

---

## 8. Источники для таблиц

- [ST USART F7 — источники тактирования](https://www.st.com/resource/en/product_training/STM32F7_Peripheral_USART.pdf)
- [ST RM0440 — G4 USART/LPUART and DMAMUX](https://www.st.com/resource/en/reference_manual/dm00355726-stm32g4-series-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf)
- [ST RM0376 — L0x2 USART/LPUART and CSELR](https://www.st.com/resource/en/reference_manual/rm0376-ultralowpower-stm32l0x2-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)
- [ST RM0444 — RCC/USART G0x1](https://www.st.com/resource/en/reference_manual/dm00371828.pdf)
- [ST G0 workshop — глубина FIFO USART](https://www.st.com/content/dam/AME/2019/STM32G0-q1-webinar-workshops/STM32G0_Workshop_Presentation.pdf)
- [ST AN4031 — таблицы DMA F4/F7](https://www.st.com/resource/en/application_note/dm00046011-using-the-stm32f2-stm32f4-and-stm32f7-series-dma-controller-stmicroelectronics.pdf)
- [ST G0 LL DMAMUX — идентификаторы запросов](https://raw.githubusercontent.com/STMicroelectronics/stm32g0xx-hal-driver/master/Inc/stm32g0xx_ll_dmamux.h)
- [ST G071 datasheet — AF USART1/4](https://www.st.com/resource/en/datasheet/stm32g071kb.pdf)
- [ST G0B1 datasheet — AF USART3…6](https://www.st.com/resource/en/datasheet/stm32g0b1me.pdf)
- [ST AN4839 — кеш L1 на STM32F7/H7](https://www.st.com/resource/en/application_note/an4839-level-1-cache-on-stm32f7-series-and-stm32h7-series-stmicroelectronics.pdf)

---

## 9. Примеры использования

Дополнительные полные сценарии ниже — независимые конфигурации. Функции настройки вызываются из main после System/RCC, если пример явно не настраивает RCC сам. Не запускайте одновременно примеры, занимающие одну периферию.

- [Блокирующее эхо одного байта](#блокирующее-эхо-одного-байта)
- [Приём пакетов через DMA на F4/F7, G0/G4 и L0](#приём-пакетов-через-dma-на-f4f7-g0g4-и-l0)
- [Передача через DMA без RX](#передача-через-dma-без-rx)
- [LPUART с DMA на G0, G4 и L0](#lpuart-с-dma-на-g0-g4-и-l0)
- [Дополнительные действия в IRQ через наследование](#дополнительные-действия-в-irq-через-наследование)
- [Приём пакетов через IRQ с чётностью](#приём-пакетов-через-irq-с-чётностью)
- [RS-485 с управлением DE через GPIO](#rs-485-с-управлением-de-через-gpio)

### Блокирующее эхо одного байта

Пример использует USART2 на PA2/PA3. Вызовите `Setup()` один раз из main, а
`EchoByte()` — в основном цикле. На другой стороне отправляйте по одному
байту и ждите эхо перед отправкой следующего. `Timeout` означает, что
истекли 100 мс ожидания в текущем вызове.

```cpp
#include "uart.hpp"
using U = USART::_2;

constinit USART port(U::instance, 115200, U::TX::PA2, U::RX::PA3);

void Setup() {
    if (port.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("USART setup");
}

SysStatus EchoByte() {
    uint8_t byte = 0;
    const auto status = port.Receive(&byte, 1, 100);
    return status == SysStatus::OK ? port.Send(&byte, 1, 100) : status;
}
```

### Приём пакетов через DMA на F4/F7, G0/G4 и L0

Поместите одно из этих объявлений USART2 и общий код приёма ниже в один
исходный файл. Во всех примерах PA3 используется для RX. Порт работает
только на приём, поэтому пин и DMA для TX оставлены пустыми.

**F4/F7.** Выберите именованный поток DMA для USART2 RX.

```cpp
#include "uart.hpp"
using U = USART::_2;
constinit USART uart(U::instance, 115200, PIN{}, U::RX::PA3,
                     {}, U::DMA::RX_DMA1_Stream5);
```

**G0/G4.** Выберите свободный физический канал DMA. Драйвер настроит для
него запрос USART2 RX в DMAMUX.

```cpp
#include "uart.hpp"
using U = USART::_2;
constinit USART uart(U::instance, 115200, PIN{}, U::RX::PA3,
                     {}, DMA1_Channel5_BASE);
```

**L0.** Выберите именованный канал DMA для USART2 RX с заданным селектором
CSELR. Этот маршрут доступен на L010 и L072.

```cpp
#include "uart.hpp"
using U = USART::_2;
constinit USART uart(U::instance, 115200, PIN{}, U::RX::PA3,
                     {}, U::DMA::RX_DMA1_Channel5);
```

Вызовите `SetupRx()` один раз, а `PollRx()` — в основном цикле. Приём
заканчивается по IDLE или при заполнении 128 байт. Реализуйте
`HandlePacket()` в приложении и обработайте буфер до выхода из функции.
На F7 буфер занимает целые линии кеша по 32 байта. Разместите его в RAM,
доступной DMA. Между пакетами нужна пауза на обработку и повторный запуск.

```cpp
alignas(32) static uint8_t packet[128];
void HandlePacket(const uint8_t* data, uint32_t count);

void ArmRx() {
    if (uart.Receive_DMA(packet, sizeof packet) != SysStatus::OK)
        System::DebugTrap("USART RX start");
}

void SetupRx() {
    if (uart.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("USART setup");
    ArmRx();
}

void PollRx() {
    if (uart.GetDataReceivedFlag()) {
        HandlePacket(packet, uart.GetDataReceivedCount());
        uart.ClearDataReceivedFlag();
        ArmRx();
    } else if (uart.GetRxStatus() == SysStatus::Error) {
        // Пакет отброшен. Запускаем новый приём.
        ArmRx();
    }
}
```

### Передача через DMA без RX

В этом примере USART2 отправляет сообщение из четырёх байт. Вызовите
`SetupTx()` один раз, затем `SendStatus()` для отправки. `SendStatus()`
возвращает `OK` после запуска DMA. Завершение или ошибку обмена проверяйте
через `uart.GetTxStatus()`. Содержимое буфера сохраняйте до завершения
передачи. На F7 выровненный буфер занимает отдельную кеш-линию в RAM,
доступной DMA.

```cpp
#include "uart.hpp"
using U = USART::_2;

#if defined(STM32G0) || defined(STM32G4)
constexpr auto tx_dma = DMA1_Channel4_BASE;
#elif defined(STM32L0)
constexpr auto tx_dma = U::DMA::TX_DMA1_Channel4;
#else  // STM32F4 / STM32F7
constexpr auto tx_dma = U::DMA::TX_DMA1_Stream6;
#endif
constinit USART uart(U::instance, 115200, U::TX::PA2, PIN{}, tx_dma);
alignas(32) static uint8_t message[32] = {'O', 'K', '\r', '\n'};

void SetupTx() {
    if (uart.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("USART setup");
}

SysStatus SendStatus() {
    return uart.Send_DMA(message, 4);
}
```

### LPUART с DMA на G0, G4 и L0

В этих примерах LPUART работает от LSE на 9600 бод. Запустите LSE до вызова
`SetUp()`. Для приёма пакетов используйте общий код выше, заменив имя
объекта `uart` на `link`.

```cpp
#include "uart.hpp"
#if defined(STM32G0B1xx)
using U = USART::_LP2;
constinit USART link(U::instance, 9600, U::TX::PB6, U::RX::PB7,
                     DMA2_Channel3_BASE, DMA2_Channel4_BASE, USART::ClockSource::LSE);
#elif defined(STM32G474xx)
using U = USART::_LP1;
constinit USART link(U::instance, 9600, U::TX::PA2, U::RX::PA3,
                     DMA2_Channel1_BASE, DMA2_Channel2_BASE, USART::ClockSource::LSE);
#elif defined(STM32L072xx)
using U = USART::_LP1;
constinit USART link(U::instance, 9600, U::TX::PC4, U::RX::PC5,
                     U::DMA::TX_DMA1_Channel7, U::DMA::RX_DMA1_Channel6,
                     USART::ClockSource::LSE);
#endif
```

### Дополнительные действия в IRQ через наследование

Переопределяются callbacks, а не HandleIRQ(): диспетчер объявлен final. В OnRxByte/OnTxEmpty нужен вызов базы для штатной обработки байтов; OnIdle/OnTC/OnDma*Complete/OnError — уведомления, база не нужна. При DMA байтовые callbacks не вызываются на каждый байт. Setup вызывается из main после System/RCC, BeginReceive запускает пакет, StartTransmit — только после физического завершения предыдущей передачи. Прерывание TC включается после передачи последнего байта в периферию. Буфер разбирается в main до повторного приёма; при ошибке проверяется GetRxStatus(). Счётчики пишет IRQ; их сброс из main нужно выполнять согласованно.

```cpp
#include "uart.hpp"
class AppUsart : public USART {
public:
    using USART::USART;
    volatile uint32_t byte_count = 0, tx_irq_count = 0;
    volatile uint32_t idle_count = 0, dma_rx_count = 0, dma_tx_count = 0;
    volatile uint32_t errors = 0;
    volatile bool wire_done = false;
protected:
    void OnRxByte(uint8_t byte) override {
        USART::OnRxByte(byte);
        byte_count = byte_count + 1;
    }
    void OnTxEmpty() override {
        USART::OnTxEmpty();
        tx_irq_count = tx_irq_count + 1;
        if (GetTxStatus() == SysStatus::OK) IRQ_en(IRQ::TC, ENABLE);
    }
    void OnIdle() override { idle_count = idle_count + 1; }
    void OnDmaRxComplete() override { dma_rx_count = dma_rx_count + 1; }
    void OnDmaTxComplete() override {
        dma_tx_count = dma_tx_count + 1;
        IRQ_en(IRQ::TC, ENABLE);
    }
    void OnTC() override {
        IRQ_en(IRQ::TC, DISABLE);
        wire_done = true;
    }
    void OnError(uint32_t mask) override { errors = mask; }
};
using U = USART::_2;
#if defined(STM32G0) || defined(STM32G4)
constinit AppUsart port(U::instance, 115200, U::TX::PA2, U::RX::PA3,
                       DMA1_Channel4_BASE, DMA1_Channel5_BASE);
#elif defined(STM32L0)
constinit AppUsart port(U::instance, 115200, U::TX::PA2, U::RX::PA3,
                       U::DMA::TX_DMA1_Channel4, U::DMA::RX_DMA1_Channel5);
#else  // STM32F4 / STM32F7
constinit AppUsart port(U::instance, 115200, U::TX::PA2, U::RX::PA3,
                       U::DMA::TX_DMA1_Stream6, U::DMA::RX_DMA1_Stream5);
#endif
alignas(32) static uint8_t rx[64], tx[32] = {'O', 'K', '\r', '\n'};
void Setup() {
    if (port.SetUp() != SysInitStatus::InitOK) System::DebugTrap("USART");
}
SysStatus BeginReceive(bool dma) {
    return dma ? port.Receive_DMA(rx, sizeof rx) : port.Receive_IRQ(rx, sizeof rx);
}
SysStatus StartTransmit(bool dma) {
    port.wire_done = false;
    return dma ? port.Send_DMA(tx, 4) : port.Send_IRQ(tx, 4);
}
```

### Приём пакетов через IRQ с чётностью

Настройте вторую сторону на 19200 бод и формат 8E1. Вызовите `Setup()`
один раз, а `Poll()` — в основном
цикле. Считайте число байтов переполнения перед запуском следующего
пакета. Новый приём обнуляет счётчик.

```cpp
#include "uart.hpp"
using U = USART::_2;
constinit USART link(U::instance, 19200, PIN{}, U::RX::PA3);
static uint8_t packet[32];
volatile uint32_t received_bytes = 0, overflow_bytes = 0;
void Setup() {
    if (link.SetUp(USART::FIFO::NO, USART::FIFO_TH::NO, USART::FIFO_TH::NO,
                   USART::FrameFormat::E8_1) != SysInitStatus::InitOK)
        System::DebugTrap("USART format");
    if (link.Receive_IRQ(packet, sizeof packet) != SysStatus::OK)
        System::DebugTrap("USART RX");
}
void Poll() {
    if (link.GetDataReceivedFlag()) {
        uint32_t count = link.GetDataReceivedCount();
        received_bytes = count; // Здесь обработайте packet[0..count).
        overflow_bytes = link.GetOverflowCount();
        link.ClearDataReceivedFlag();
    } else if (link.GetRxStatus() != SysStatus::Error) {
        return;
    }
    if (link.Receive_IRQ(packet, sizeof packet) != SysStatus::OK)
        System::DebugTrap("USART rearm");
}
```

### RS-485 с управлением DE через GPIO

Подключите TX USART2 к трансиверу, а PB0 — к входу DE, активному высоким
уровнем. Вызовите `Setup()` один раз, а `Reply()` — из main. Обработчик
передачи включает прерывание TC после записи последнего байта в USART.
`OnTC()` снимает DE после последнего стоп-бита. Если трансиверу нужна
задержка между установкой DE и первым битом, выдержите её до
`Send_IRQ()`.

```cpp
#include "uart.hpp"

constinit PIN de(GPIOB_BASE, 0);
class Rs485Tx : public USART {
public:
    using USART::USART;

    SysStatus Reply(uint8_t* data, uint32_t count) {
        if (sending) return SysStatus::Busy;
        sending = true;
        de.SetLevel(true);
        const auto status = Send_IRQ(data, count);
        if (status != SysStatus::OK) {
            de.SetLevel(false);
            sending = false;
        }
        return status;
    }

protected:
    void OnTxEmpty() override {
        USART::OnTxEmpty();
        if (GetTxStatus() == SysStatus::OK) IRQ_en(IRQ::TC, ENABLE);
    }

    void OnTC() override {
        IRQ_en(IRQ::TC, DISABLE);
        de.SetLevel(false);
        sending = false;
    }

private:
    volatile bool sending = false; // Main запускает TX, USART TC освобождает шину.
};

using U = USART::_2;
constinit Rs485Tx bus(U::instance, 115200, U::TX::PA2);
static uint8_t reply[] = {'O', 'K', '\r', '\n'};

void Setup() {
    if (de.SetUp(PIN::TYPE::OUTPUT_PushPull) != SysInitStatus::InitOK ||
        bus.SetUp() != SysInitStatus::InitOK)
        System::DebugTrap("RS-485 setup");
}

SysStatus Reply() {
    return bus.Reply(reply, sizeof reply);
}
```

---

## 10. Угловые случаи

| Ситуация | Поведение |
| --- | --- |
| IDLE на линии | Завершает пакет и останавливает RX DMA. Это **не** строгие интервалы Modbus RTU t1.5/t3.5. |
| G0/G4/L0: IDLE до обслуживания последнего запроса DMA | Недопустимо — последний запрос должен быть обслужен до остановки по IDLE. |
| Завершение TX DMA | Это не физическое завершение — ждите TC перед снятием DE или сменой скорости. |
| Байты между пакетами | Могут потеряться или вызвать ORE до следующего `Receive`. |
| Владение буфером/кеш-линиями, согласование с IRQ | Ответственность приложения. |

---

## См. также

- [Initialization.md](Initialization.md)
- [DMA.md](DMA.md)
- [GPIO.md](GPIO.md)
- [IRQ_Registry.md](IRQ_Registry.md)
- [Modbus.md](Modbus.md)
