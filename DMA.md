# DMA / DMA_Sx — Detailed Description

*[English](#english) · [Русский](#русский)*

---

## English

## Table of Contents

1. [Why This Is Needed](#1-why-this-is-needed)
2. [Constant Initialization and Constructor Diagnostics](#2-constant-initialization-and-constructor-diagnostics)
3. [Streams, channels and request routing](#3-streams-channels-and-request-routing)
4. [Register Abstraction](#4-register-abstraction)
5. [Static Descriptor Table and Protection from Double Initialization](#5-static-descriptor-table-and-protection-from-double-initialization)
6. [_N::DMA — Named Request Tables](#6-_ndma--named-request-tables)
7. [SetUp() — Step by Step](#7-setup--step-by-step)
8. [Flags: One Register for Multiple Channels](#8-flags-one-register-for-multiple-channels)
9. [Integration with Peripheral Drivers](#9-integration-with-peripheral-drivers)
10. [Integration Details](#10-integration-details)
11. [Usage Examples](#11-usage-examples)
12. [Edge Cases](#12-edge-cases)
13. [See Also](#see-also)

---

## 1. Why This Is Needed

`DMA_Sx` is one object per DMA **stream** (F4/F7) or DMA **channel** (G0/G4/L0). The same API configures the transfer and owns the hardware resource.

On G4 and L0, use `DMA_Sx` directly with a route from the device reference manual. Peripheral integration for these families is handled in each peripheral driver.

**Usually you do not create `DMA_Sx` yourself.** It is the "engine" inside [USART](UART.md), [SPI](SPI.md), [I2C](I2C.md), [ADC](ADC.md) and [TIM](TIM.md#8-independent-pwm-dma). Those drivers own their DMA objects, call `SetUp()`, register the interrupt and enable it:

| Driver | Where the DMA is chosen | Where it is configured |
| --- | --- | --- |
| USART, SPI, I2C, ADC | constructor (named route on F4/F7, physical channel on G0) | `SetUp()` |
| TIM | constructor, together with each channel pin | `SetUpPWM()` |

Standalone use (memory-to-memory, custom peripherals) is possible too — see section 11.

**Interrupt enable** (after a successful `SetUp()` and handler registration):

- `Enable_IRQ(irq, enable_nvic = true)` enables the DMA interrupt source and, by default, the NVIC line. With `false`, only the source is enabled; NVIC enable/pending state is left as is.
- `Disable_IRQ()` disables only the source.
- Neither clears flags nor starts a transfer.

**`DMA_USE_ATOMIC`** (in `dma.hpp`, default `0`): `1` switches CR/CCR and RCC read-modify-write to ST `ATOMIC_*` macros. Rebuild DMA and its users after changing it. Individual register updates become atomic; acquisition, buffer ownership and multi-step configuration still need external serialization.

---

## 2. Constant Initialization and Constructor Diagnostics

Declare fixed objects at file scope with `constinit` (or as `static constinit` inside a function). A standalone `DMA_Sx` takes either a numeric stream/channel base address or a named peripheral route. Peripheral drivers own their embedded DMA objects — do not create a second one for the same resource.

What happens with a wrong binding:

| Declaration | Result |
| --- | --- |
| `constinit` object | **Compilation error** with the reason text in the message. |
| Object without `constinit` | Compiles; at start-up the constructor stops in `System::DebugTrap(reason)`. |

Every check calls `STM32_CONFIG_ERROR("reason")`: at compile time a GCC error containing the reason, at run time `System::DebugTrap(text)`. `constinit` is required by the usage contract but not enforced. `SetUp()` still checks resource ownership and transfer parameters. Details: [Initialization.md](Initialization.md).

---

## 3. Streams, channels and request routing

```text
F4/F7: DMA_Stream_TypeDef                          G0: DMA_Channel_TypeDef + DMAMUX1
┌─────────────────────────────┐                    ┌─────────────────────────────┐
│ CR: CHSEL[2:0] hard-wired    │                    │ CCR: direction/size/inc      │
│      to the peripheral       │                    │      (no CHSEL — the channel │
│      (see RM0090 Table 42)   │                    │      is physically the same) │
│ NDTR/PAR/M0AR                │                    │ CNDTR/CPAR/CMAR              │
│ LISR/HISR (flags, 2 regs)    │                    │ ISR (flags, one register)    │
│ LIFCR/HIFCR (clear, 2 regs)  │                    │ IFCR (clear, one register)   │
└─────────────────────────────┘                    └─────────────┬───────────────┘
                                                                  │ DMAMUX1_ChannelN->CCR = req_id
     "Which stream serves USART1_TX?"                            ▼
     — fixed in silicon, look it up in _N::DMA                ┌─────────────────────┐
       (see §6) or in RM0090 Table 42                        │ DMAMUX1 — a software │
                                                              │ router: ANY channel  │
                                                              │ → ANY peripheral     │
                                                              └─────────────────────┘
```

| | F4/F7 | G0 |
| --- | --- | --- |
| Unit | stream (8 per controller, 16 total) | channel: 5 or 7 on DMA1, plus 5 on DMA2 where present |
| Who connects it to a peripheral | silicon: each stream has a fixed list of requests, selected by CHSEL | DMAMUX1: any channel can take any request ID |
| What you choose | one of the predefined routes, e.g. `USART::_3::DMA::TX_DMA1_Stream3` or `TX_DMA1_Stream4` — the name shows the occupied resource | any free channel, e.g. `DMA1_Channel4_BASE`; the request ID comes from the peripheral |

---

**G4** shares the channel registers and DMAMUX programming with G0. G4 has 6 or 8 channels per controller, with a separate IRQ for each channel. DMA2 starts at DMAMUX slot 6 or 8. The DMAMUX clock is enabled separately from the DMA controller clock. Use the G4 request numbers. [STM32G4 RM0440](https://www.st.com/resource/en/reference_manual/dm00355726-stm32g4-series-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf)

**L0** shares the channel registers and has 5 or 7 DMA1 channels. Each channel accepts a fixed list of requests through its four-bit field in `DMA1_CSELR`. Selector 0 can be valid, for example ADC on DMA1 Channel 1 on L072. Channel 1 has its own IRQ, channels 2–3 share one, and channels 4–5 or 4–7 share another. Four independently registered handlers on the latter vector need `IRQ_MAX_SHARED >= 4` in the IRQ registry configuration header. [STM32L0x2 RM0376](https://www.st.com/resource/en/reference_manual/rm0376-ultralowpower-stm32l0x2-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

## 4. Register Abstraction

As in [UART](UART.md)/[SPI](SPI.md), the register name differences are hidden behind small private accessors and `constexpr` masks:

```cpp
volatile uint32_t& _CR();    // ->CR   (F4/F7, DMA_Stream_TypeDef) | ->CCR  (G0/G4/L0, DMA_Channel_TypeDef)
volatile uint32_t& _NDTR();  // ->NDTR                              | ->CNDTR
volatile uint32_t& _PAR();   // ->PAR                               | ->CPAR
volatile uint32_t& _MAR();   // ->M0AR                              | ->CMAR
```

Plus masks with family-neutral names:

- `CR_EN`/`CR_MINC`/`CR_PINC`/`CR_CIRC` — same meaning, different CMSIS macros (`DMA_SxCR_EN` vs `DMA_CCR_EN`);
- `FLAG_TC`/`FLAG_ALL` — positions inside one stream's/channel's flag group (section 8).

The whole public API (`SetMemAddr`, `SetCount`, `ClearFlags`, `GetTC_Flag`, `Enable_IRQ`, `Stream_EN`, …) is written once on top of these and uses the hardware definitions selected at compilation.

---

## 5. Static Descriptor Table and Protection from Double Initialization

**Descriptors.** Each hardware stream/channel has a descriptor with its flag registers, bit offset and IRQ number.

- `dma_hw::resources` is a read-only table in **Flash**.
- `dma_used` — a separate zero-initialized "occupied" array in **RAM** with the same indices.
- After successful setup, the object's `_info` points to its const descriptor.

**Index lookup.** The constructor resolves the index from the CMSIS register addresses and stores it as one byte. Numeric addresses in a `constinit` object resolve at compile time. The pointer overload can resolve the index with a bounded address scan. `SetUp()` and `Release()` reuse the index. Only the exact base address of a stream or channel is accepted. G0 DMA2 uses descriptor/DMAMUX indices 7…11 and has its own ISR/IFCR.

**Ownership:**

- A successful `SetUp()` marks the resource occupied by this object.
- A second `SetUp()` — by the same or another object on the same resource — returns `InitError` until the owner calls `Release()`.
- Finishing a transfer keeps ownership.
- `SetUp()`/`Release()` run in the main loop; access is serialized by the caller.

---

## 6. _N::DMA — Named Request Tables

The value type is shared by all drivers:

```cpp
struct DMAReq {
#if defined(STM32F4) || defined(STM32F7) || defined(STM32L0)
    uintptr_t stream;   // DMAx_Streamy_BASE or DMA1_Channely_BASE
    uint32_t  ch;       // CHSEL (0..7) or CSELR selector (0..15)
#else
    uint32_t  ch;       // DMAMUX1 request ID
#endif
    uintptr_t   periph_base;  // owning peripheral (0 = consumer validates its own route)
    DMA_Sx::DIR direction;    // To_Per / From_Per
};
```

The **named routes live with each peripheral**, in its `*_defs.hpp`, next to its pins:

```cpp
struct USART::_1 {
    struct DMA {
#if defined(STM32F4) || defined(STM32F7)
        static constexpr DMA_Sx::DMAReq TX_DMA2_Stream7 = {DMA2_Stream7_BASE, 4U, USART1_BASE, DMA_Sx::DIR::To_Per};
        static constexpr DMA_Sx::DMAReq RX_DMA2_Stream2 = {DMA2_Stream2_BASE, 4U, USART1_BASE, DMA_Sx::DIR::From_Per};
        static constexpr DMA_Sx::DMAReq RX_DMA2_Stream5 = {DMA2_Stream5_BASE, 4U, USART1_BASE, DMA_Sx::DIR::From_Per};
#elif defined(STM32G0)
        static constexpr DMA_Sx::DMAReq TX = {51U, USART1_BASE, DMA_Sx::DIR::To_Per};
        static constexpr DMA_Sx::DMAReq RX = {50U, USART1_BASE, DMA_Sx::DIR::From_Per};
#endif
    };
    // instance, TX/RX pins ...
};
```

- These tables answer **which number goes into CHSEL (F4/F7) or DMAMUX1 (G0)** so the stream/channel listens to the right peripheral. Register selection is the accessors' job (section 4).
- F4/F7 names include controller and stream (`RX_DMA2_Stream2`, `RX_DMA2_Stream5`), so the occupied resource is visible.
- G0 keeps plain `TX`/`RX`: the physical channel is chosen separately in the constructor.
- The old `DMA_Sx::Req::Usart1`-style tables were moved into the peripherals; include the peripheral's header to use its routes.

---

## 7. SetUp() — Step by Step

1. **Resolve.** Find the exact hardware resource.
2. **Validate.** Take the constructor's request, or `settings.channel` when the constructor gave none. Check the effective CHSEL/request ID, direction, data size, address alignment and count (0…65535).
   - `Mem_To_Mem` works on DMA2 streams on F4/F7 and on any available DMA channel on G0/G4/L0. It uses no peripheral request and cannot be circular. For peripheral transfers with DMAMUX a zero request returns `InitError`.
   - Whether the request is valid for this peripheral on this device is checked by the peripheral driver.
3. **Claim and clock.** Reserve the resource if it is free and enable its DMA controller clock. G0 also clocks DMAMUX1 through that enable. G4 sets the DMAMUX1 enable bit explicitly.
4. **Stop.** `Stream_EN(DISABLE)`: clear EN and wait for EN = 0 (no timeout). Clear this resource's flags.
5. **Program.** Select direct mode on F4/F7 and write the configuration, addresses and count. G0/G4 use the matching DMAMUX slot. L0 updates only the selected channel's CSELR field.
6. **Return `InitOK`** with DMA disabled. Zero addresses/count are allowed for deferred preparation — set them before starting.

Rejected settings claim nothing and change no registers. Element size is the same for both ports. Address/count setters require a successful setup and EN = 0; check their return values.

---

## 8. Flags: One Register for Multiple Channels

Controllers pack the flags of **several** streams/channels into one register (F4/F7: `LISR`/`HISR`; G0/G4/L0: `ISR`). Each stream/channel has a small group of bits at offset `if_offset`:

```cpp
inline void ClearFlags() { *_info->ifcr = FLAG_ALL << _info->if_offset; }
inline bool GetTC_Flag() { return (*_info->isr & (FLAG_TC << _info->if_offset)) != 0; }
inline bool GetHT_Flag() const { return (*_info->isr & (FLAG_HT << _info->if_offset)) != 0; }
inline void ClearHT_Flag() { *_info->ifcr = FLAG_HT << _info->if_offset; }
inline void ClearTC_Flag() { *_info->ifcr = FLAG_TC << _info->if_offset; }
```

- `GetHT_Flag()` reads the half-transfer flag whether or not the HT interrupt is enabled.
- `ClearHT_Flag()`/`ClearTC_Flag()` clear only that flag; `ClearFlags()` clears all flags of this resource. Other streams' flags are never touched.
- Each clear is one write to the clear register (no read-modify-write).
- All require a successful `SetUp()`. Enabling interrupt sources and handling errors is the consumer's job.
- ADC uses these together with `GetIRQFlags()` in its DMA handler: HT is enabled via `ADC_N::IRQ_en`, and circular HT/TC invalidate the matching buffer half (the whole buffer if HT is off). See [ADC.md](ADC.md).

**Offsets:**

| Family | Bits per group | Offsets |
| --- | --- | --- |
| F4/F7 | 6 | `0, 6, 16, 22` per register — bits 15:12 are reserved, so offsets are listed explicitly in `dma_streams[]` |
| G0/G4/L0 | 4 | `(channel_number - 1) * 4` |

`ClearFlags()` on G0/G4/L0 writes the individual TC, HT and TE clear bits in one IFCR write. On affected devices writing CGIF can suppress an error that occurs in the same cycle. [ST ES0548](https://www.st.com/resource/en/errata_sheet/es0548-stm32g0b1xbxcxe-device-errata-stmicroelectronics.pdf)

**Shared vectors on G0:**

- Channel2/3 share `DMA1_Channel2_3_IRQn`.
- The other vector serves Channel4/5, or Channel4…7, or Channel4…7 plus DMA2 Channel1…5 (device-dependent), plus DMAMUX overrun.
- [IRQ_Registry](IRQ_Registry.md) allows several handlers per vector; the default capacity is 3 — raise it in the settings header if more consumers share a line.
- Sharing is safe: `Dispatch()` calls every registered handler, and each `DMA_Sx` checks only **its own** `if_offset`.

---

## 9. Integration with Peripheral Drivers

### Nonblocking stop used by USART

| Method | Behaviour | Where to call |
| --- | --- | --- |
| `RequestStop()` | clears EN once and returns immediately | interrupt or main |
| `IsEnabled()` | reads EN once | anywhere |
| `Stream_EN(DISABLE)` | clears EN and **waits** for EN = 0 | main loop only, never in an interrupt |

Both `RequestStop()` and `IsEnabled()` require a successful `SetUp()` and do not clear status flags.

- **F4/F7:** a software stop produces TC; USART finishes the stopped RX packet in its DMA RX handler after that event.
- **G0:** an abort in the middle of a transfer does not guarantee an accurate CNDTR. USART therefore uses a simple IDLE stop: disable DMAR, disable DMA without waiting, report the packet in the USART interrupt. The last request must already be serviced; failed packets are discarded without using CNDTR. This is not a recovery API for arbitrary aborts.

### How peripheral drivers use DMA_Sx

[UART](UART.md), [SPI](SPI.md), [ADC](ADC.md) and [I2C](I2C.md) configure their constructor-bound DMA in `SetUp()`; [TIM](TIM.md#8-independent-pwm-dma) configures channel-bound DMA in `SetUpPWM()`. Common steps:

1. The constructor receives a named F4/F7 route (or G0 channel) and checks owner/direction at compile time. No duplicate DMA tables remain in USART/SPI/ADC/I2C; TIM keeps its channel route map.
2. The driver fills `DMA_Sx::StreamSettings` (direction, data-register address, width, `minc = true`) and calls `dma.SetUp(cfg)`. Drivers never touch `_CR()`/`_NDTR()` directly — only the public `DMA_Sx` API.
3. The driver registers its own handlers: USART/SPI/I2C register separate DMA TX and DMA RX handlers (distinct from the peripheral handler); TIM registers one handler per channel DMA.
4. When TX and RX DMA share an NVIC vector, that still takes two registry slots; each handler checks only its own flags.

`DMA_Sx` has no idea "whose TC this is" — that meaning is added by the peripheral driver on top of `GetTC_Flag()`/`GetIRQFlags()`/`ClearFlags()`.

---

## 10. Integration Details

### UART integration: request inspection and errors

**`CanUseRequest(DMAReq req) const`** — checks a route against the constructor's stream and preset, without touching registers or ownership:

- F4/F7: same stream required; an existing preset must equal `req.ch`.
- G0: any channel; its hardware existence is checked by `SetUp()`.
- Without a constructor preset, the consumer passes the matched `req.ch` to `SetUp()`.

**`GetErrorFlags() const`** returns the normalized error bits. It returns zero before setup. TEIF reports transfer errors on all supported families. F4/F7 also report DMEIF in direct mode. The snapshot excludes FEIF and `ClearFlags()` clears it. Read the error bits before clearing the flags.

**`GetIRQFlags()`** — reads HT, TC and supported errors in **one** ISR access; decode with the public `DMA_Sx::FLAG_HT`, `FLAG_TC`, `FLAG_ERRORS`. FEIF excluded. It neither clears flags nor stops DMA, and returns 0 before `SetUp()`. USART/SPI/ADC/TIM/I2C use it in their DMA handlers. A TC caused by a stop requested after the snapshot is handled in the next DMA interrupt.

### Explicit route names

All F4/F7 routes include controller and stream: `USART::_3::DMA::TX_DMA1_Stream3`, `SPI::_1::DMA::RX_DMA2_Stream0`, `ADC_N::_1::DMA::RX_DMA2_Stream4`.

- They replace the old `TX`/`RX` and `TX_alt`/`RX_alt` names — update application declarations.
- Stream addresses and CHSEL values are unchanged. `DMAReq` stores the integer `DMAx_Streamy_BASE`; `DMA_Sx` turns it into a pointer.
- G0 keeps `TX`/`RX`: the constructor already takes an explicit channel.
- USART1 DMA2_Stream5 / CH4 is named `RX_DMA2_Stream5` (it serves RX). Uart7/Uart8 and G0 Usart3…6 routes exist where those peripherals do.

### SPI transfer preparation

`PrepareTransfer(uint32_t addr, uint32_t count, FunctionalState minc, uint32_t irq_mask)`
is an inline low-level operation for an **owned, stopped** DMA with peripheral
requests disabled. The caller guarantees a valid aligned memory address,
1..65535 elements, valid MINC and IRQ source bits (OR of `DMA_Sx::IRQ` values).
There are no argument, ownership or EN checks. It writes the memory address and
count, updates MINC and the supplied IRQ bits in one control-register operation,
and clears flags for this resource. Other control bits are preserved. It neither
accesses NVIC nor starts/waits for DMA or maintains cache. SPI uses it after its
status/buffer/DMA checks, passing `irq_mask=0`: SPI keeps the IRQ sources
configured once in `SetUpDMA()`. The checked individual setters remain available.

### SPI stop

SPI binds DMA in the constructor; SPI, DMA TX and DMA RX handlers are registered separately. On NSS release it only disables sources and requests a stop — no waiting in interrupts. F4/F7 collect the stop TC in the DMA interrupt. G0 slave RX requires the last request to be serviced before the NSS stop; `Process()` reads the count. Errors discard the packet.

### Independent TIM channels

- TIM accepts up to four `{pin, dma}` bindings. `SetUpPWM()` acquires each channel's DMA and registers a separate handler, even on shared vectors.
- Each PWM DMA uses the TIMx_CHx request with CCDS = 1 and its own CCxDE gate — no TIMx_UP fan-out.
- 16-bit timers use `uint16_t`/Half_Word; 32-bit TIM2/TIM5 use `uint32_t`/Word.
- System cleans the TX buffer from the cache on F7.
- Each DMA handler reads only its own flags, stops without waiting, publishes per-channel OK/Error and calls its callback; other channels keep running. TC means "buffer sent", not "last PWM period finished on the pin".
- The caller masks the affected TIM/DMA interrupts around main-side DIER changes and prevents these handlers from preempting each other. `DeInit()` releases DMA and registrations from `main`.
- `SetUpPWM()` enables NVIC during initialization; `SendDMA()` re-arms TE/DME via `Enable_IRQ(..., false)`, keeping the caller's NVIC mask. See [TIM.md](TIM.md).

---

## 11. Usage Examples

- [Standalone G0 memory copy with a registered IRQ handler](#standalone-g0-memory-copy-with-a-registered-irq-handler)

### G0 — Standalone DMA_Sx with explicit channel and request

```cpp
constinit DMA_Sx dma_tx(DMA1_Channel4_BASE, USART::_1::DMA::TX);
constinit DMA_Sx dma_rx(DMA1_Channel5_BASE, USART::_1::DMA::RX);
// Ch2/Ch3 and Ch4/Ch5 share vectors — pick pairs that do not collide with other peripherals.
```

### F4/F7 — via the peripheral DMA definitions (the Stream Is Already Baked into DMAReq)

```cpp
constinit DMA_Sx dma_rx(USART::_1::DMA::RX_DMA2_Stream2);       // CHSEL = 4
// Alternative route for the same request (not at the same time):
// constinit DMA_Sx dma_rx(USART::_1::DMA::RX_DMA2_Stream5);    // CHSEL = 4
```

### G4 and L0 — Standalone setup

Use the declaration matching the MCU, then call `SetUp()` with the transfer direction, element width and peripheral register address.

```cpp
// STM32G431/G474: DMA2 Channel 1 takes the USART1 TX request through DMAMUX1.
constinit DMA_Sx dma_tx(DMA2_Channel1_BASE, 25U);

// STM32L072: ADC uses selector 0 on DMA1 Channel 1.
constexpr DMA_Sx::DMAReq adc_rx{DMA1_Channel1_BASE, 0U, ADC1_BASE, DMA_Sx::DIR::From_Per};
constinit DMA_Sx dma_rx(adc_rx);
```

### Standalone Memory-to-Memory Transfer

F4/F7 require DMA2 and `SetUp()` enables its hardware FIFO in this mode. G0/G4/L0 use the selected DMA channel directly. `Stream_EN(ENABLE)` starts the copy. Both addresses must be accessible by the selected DMA. On F7, the caller handles D-cache for cacheable buffers.

`per_address` is the source and `mem_address` is the destination. Both increments are enabled in this RAM copy. To read or write a DMA-accessible fixed address, disable the increment on that side. The count is in elements of `data_size`.

```cpp
#if defined(STM32F4) || defined(STM32F7)
static constinit DMA_Sx copier(DMA2_Stream6_BASE);
#else
static constinit DMA_Sx copier(DMA1_Channel3_BASE);
#endif

DMA_Sx::StreamSettings cfg;
cfg.direction = DMA_Sx::DIR::Mem_To_Mem;
cfg.data_size = DMA_Sx::SIZE::Word;
cfg.minc      = true;
cfg.pinc      = true;

if (copier.SetUp(cfg) == SysInitStatus::InitOK
    && copier.SetPerAddr(reinterpret_cast<uint32_t>(src)) == SysStatus::OK
    && copier.SetMemAddr(reinterpret_cast<uint32_t>(dst)) == SysStatus::OK
    && copier.SetCount(len) == SysStatus::OK) {
    copier.Stream_EN(ENABLE);
    // In the main loop, check GetIRQFlags() for FLAG_ERRORS or FLAG_TC.
    // Before reading the destination or rearming, call Stream_EN(DISABLE).
}
```

### Through a Peripheral Driver (the Typical Case — See UART.md/SPI.md)

```cpp
constinit USART a(USART::_3::instance, 115200, USART::_3::TX::PD8, USART::_3::RX::PD9,
                  USART::_3::DMA::TX_DMA1_Stream3);

if (a.SetUp() == SysInitStatus::InitOK)   // configures DMA and registers its handler
    a.Send_DMA(buf, len);
```

---

### Standalone G0 memory copy with a registered IRQ handler

This example uses G0. SetUp configures DMA but does not register an application handler. This example owns a physical channel, registers exactly one adapter, reads flags once and gives errors priority over TC. No peripheral driver may own the same channel. The IRQ requests stop without waiting. FinishFromMain confirms stop before releasing DMA. Shared-vector handlers are preserved. Keep circular mode disabled for this transfer.

```cpp
#include "dma.hpp"
#include "irq_registry.hpp"
constinit DMA_Sx copier(DMA1_Channel3_BASE, 0u);
static uint32_t source[4] = {1, 2, 3, 4}, destination[4];
class CopyIRQ : public IIRQHandler {
public:
    volatile bool done = false;
    volatile uint32_t errors = 0;
    void HandleIRQ() override {
        const uint32_t flags = copier.GetIRQFlags();
        if (!(flags & (DMA_Sx::FLAG_TC | DMA_Sx::FLAG_ERRORS))) return;
        copier.RequestStop();
        copier.ClearFlags();
        errors = flags & DMA_Sx::FLAG_ERRORS;
        __DMB();
        done = errors == 0;
    }
};
CopyIRQ handler;
void SetupAndStart() {
    DMA_Sx::StreamSettings config;
    config.direction = DMA_Sx::DIR::Mem_To_Mem;
    config.data_size = DMA_Sx::SIZE::Word;
    config.minc = config.pinc = true;
    config.per_address = reinterpret_cast<uint32_t>(source);
    config.mem_address = reinterpret_cast<uint32_t>(destination);
    config.count = 4;
    if (copier.SetUp(config) != SysInitStatus::InitOK)
        System::DebugTrap("DMA setup");
    IRQn_Type vector = copier.GetIRQn();
    NVIC_DisableIRQ(vector);
    if (IRQ_Registry::Register(vector, &handler) != SysInitStatus::InitOK)
        System::DebugTrap("DMA register");
    copier.Enable_IRQ(DMA_Sx::IRQ::TC, false);
    copier.Enable_IRQ(DMA_Sx::IRQ::TE, false);
    NVIC_EnableIRQ(vector);
    copier.Stream_EN(ENABLE);
}
SysStatus FinishFromMain() {
    // Call after done/error, serialized with this channel's IRQ.
    copier.Stream_EN(DISABLE);
    IRQn_Type vector = copier.GetIRQn();
    bool enabled = NVIC_GetEnableIRQ(vector) != 0;
    NVIC_DisableIRQ(vector);
    IRQ_Registry::Unregister(vector, &handler);
    if (enabled && IRQ_Registry::HasHandlers(vector)) NVIC_EnableIRQ(vector);
    return copier.Release();
}
```

---

## 12. Edge Cases

- **Count.** `SetUp()` allows zero addresses/count without starting. `SetCount()` accepts 1…65535 **elements** (not necessarily bytes).
- **Address setters** require non-zero addresses aligned to the port width. They return `NotInit` if the object owns no resource, `Busy` while EN = 1, `Error` for invalid arguments; rejected values leave registers unchanged.
- **Request priority.** The constructor's request wins over `settings.channel`. The value must fit CHSEL (0…7), CSELR (0…15) or the device's DMAREQ_ID field. Reserved IDs and routes are checked by the peripheral driver.
- **Stopping.** `Stream_EN(DISABLE)` waits for EN = 0 without SysTick or timeout — main loop only. Interrupt code uses `RequestStop()` and waits for the hardware completion event.
- **Before enabling**, the caller prepares valid transfer arguments. MINC/PINC/CIRC may change only on a stopped channel.
- **G0 shared vectors** depend on the device (section 8). Size `IRQ_MAX_SHARED` for the real number of independent consumers.

### Release and handover

`Release()`:

- returns `OK` after stopping and resetting the owned resource, clearing its flags and releasing ownership; `NotInit` if the object owns nothing;
- F4/F7: also resets M1AR/FIFO; G0/G4 clear the corresponding DMAMUX configuration and overrun flag. L0 clears its own CSELR field;
- keeps the constructor's stream/request selection;
- leaves shared NVIC lines and controller clocks enabled.

Afterwards another object may claim the hardware with a different request. **Before** releasing, the peripheral owner disables its DMA requests and unregisters its handler.

### Cache maintenance

| Moment | Call (sizes in bytes) |
| --- | --- |
| before TX | `System::CacheClean` |
| before RX | `System::CacheCleanInvalidate` |
| after confirmed RX completion/stop | `System::CacheInvalidate` |

- Peripheral drivers do this themselves and determine the actually received range before handing data to the application. Direct `DMA_Sx` users must make these calls; `DMA_Sx` keeps no cache/buffer state.
- Peripheral constructors default to `System::CachePolicy::Cacheable`, which accepts any valid DMA buffer. `NonCacheable` skips cache calls for the whole peripheral (TX/RX together; all TIM channels); the caller must then use only DTCM/non-cacheable MPU buffers. There is no automatic range detection. Direct `DMA_Sx` users omit cache calls themselves when using non-cacheable memory. Cached RX buffers must own every 32-byte line they touch, including padding. The CPU must not access the DMA-owned part during a transfer.
- On F4/G0 the helpers are empty inline functions. See [System.md](System.md).

---

## See Also

- [IRQ_Registry.md](IRQ_Registry.md) — peripheral drivers (not `DMA_Sx`) register themselves as DMA interrupt handlers, including on shared vectors such as `DMA1_Channel2_3_IRQn`.
- [UART.md](UART.md#6-dma-кеш-и-ошибки), [SPI.md](SPI.md#8-dma-и-кеш), [TIM.md](TIM.md#8-независимые-pwm-dma) — DMA consumers: USART and SPI bind DMA in the constructor and configure it in `SetUp()`; TIM configures channel DMA in `SetUpPWM()`.
- [System.md](System.md) — `SysStatus`/`SysInitStatus`, cache helpers.
- [Initialization.md](Initialization.md)
- [UART.md](UART.md)
- [SPI.md](SPI.md)
- [ADC.md](ADC.md)
- [I2C.md](I2C.md)
- [TIM.md](TIM.md)

---

## Русский

## Содержание

1. [Постоянная инициализация и диагностика конструктора](#1-постоянная-инициализация-и-диагностика-конструктора)
2. [Зачем это нужно](#2-зачем-это-нужно)
3. [Потоки, каналы и маршрутизация запросов](#3-потоки-каналы-и-маршрутизация-запросов)
4. [Регистровая абстракция](#4-регистровая-абстракция)
5. [Статическая таблица дескрипторов и защита от двойной инициализации](#5-статическая-таблица-дескрипторов-и-защита-от-двойной-инициализации)
6. [_N::DMA — именованные таблицы запросов](#6-_ndma--именованные-таблицы-запросов)
7. [SetUp() — пошагово](#7-setup--пошагово)
8. [Флаги: один регистр на несколько каналов](#8-флаги-один-регистр-на-несколько-каналов)
9. [Интеграция с периферийными драйверами](#9-интеграция-с-периферийными-драйверами)
10. [Подробности интеграции](#10-подробности-интеграции)
11. [Примеры использования](#11-примеры-использования)
12. [Угловые случаи](#12-угловые-случаи)
13. [См. также](#см-также)

---

## 1. Постоянная инициализация и диагностика конструктора

Объявляйте постоянные объекты глобально с `constinit` (или как `static constinit` внутри функции). Самостоятельный `DMA_Sx` принимает числовой базовый адрес потока/канала либо именованный маршрут периферии. Драйверы периферии сами содержат свои DMA — не создавайте второй объект для того же ресурса.

Что происходит при неверной привязке:

| Объявление | Результат |
| --- | --- |
| Объект с `constinit` | **Ошибка компиляции**, текст причины — в сообщении. |
| Объект без `constinit` | Собирается; при старте конструктор останавливается в `System::DebugTrap(причина)`. |

Каждая проверка вызывает `STM32_CONFIG_ERROR("причина")`: при компиляции — ошибка GCC с текстом причины, во время работы — `System::DebugTrap(text)`. `constinit` обязателен по правилам использования, но не проверяется. `SetUp()` по-прежнему проверяет занятость ресурса и параметры передачи. Подробнее: [Initialization.md](Initialization.md).

---

## 2. Зачем это нужно

`DMA_Sx` — один объект на **поток** DMA (F4/F7) или **канал** DMA (G0/G4/L0). Один API настраивает передачу и закрепляет аппаратный ресурс.

На G4 и L0 используйте `DMA_Sx` напрямую с маршрутом из руководства по МК. Интеграция этих семейств с периферией выполняется в драйвере соответствующего модуля.

**Обычно `DMA_Sx` не создают вручную.** Это «двигатель» внутри [USART](UART.md), [SPI](SPI.md), [I2C](I2C.md), [ADC](ADC.md) и [TIM](TIM.md#8-independent-pwm-dma). Эти драйверы владеют своими DMA, вызывают `SetUp()`, регистрируют прерывание и включают его:

| Драйвер | Где выбирается DMA | Где настраивается |
| --- | --- | --- |
| USART, SPI, I2C, ADC | конструктор (именованный маршрут на F4/F7, физический канал на G0) | `SetUp()` |
| TIM | конструктор, вместе с выводом каждого канала | `SetUpPWM()` |

Самостоятельное использование (память→память, своя периферия) тоже возможно — см. раздел 11.

Индекс ресурса определяется в конструкторе по точному адресу регистров CMSIS. Для `constinit` с числовым адресом это происходит при компиляции.

**Включение прерывания** (после успешного `SetUp()` и регистрации обработчика):

- `Enable_IRQ(irq, enable_nvic = true)` включает источник прерывания DMA и по умолчанию линию NVIC. С `false` включается только источник; разрешение и флаг ожидания NVIC не меняются.
- `Disable_IRQ()` выключает только источник.
- Ни один из методов не сбрасывает флаги и не запускает передачу.

**`DMA_USE_ATOMIC`** (в `dma.hpp`, по умолчанию `0`): `1` переключает «прочитать-изменить-записать» CR/CCR и RCC на макросы ST `ATOMIC_*`. После изменения пересоберите DMA и его потребителей. Атомарными становятся отдельные изменения регистров; захват ресурса, владение буфером и многошаговая настройка по-прежнему требуют внешнего согласования.

---

## 3. Потоки, каналы и маршрутизация запросов

```text
F4/F7: DMA_Stream_TypeDef                          G0: DMA_Channel_TypeDef + DMAMUX1
┌─────────────────────────────┐                    ┌─────────────────────────────┐
│ CR: CHSEL[2:0] жёстко        │                    │ CCR: направление/размер/inc  │
│      привязан к периферии    │                    │      (без CHSEL — канал      │
│      (см. RM0090 Table 42)   │                    │      физически один и тот же) │
│ NDTR/PAR/M0AR                │                    │ CNDTR/CPAR/CMAR              │
│ LISR/HISR (флаги, 2 регистра)│                    │ ISR (флаги, один регистр)    │
│ LIFCR/HIFCR (сброс, 2 рег.)  │                    │ IFCR (сброс, один регистр)   │
└─────────────────────────────┘                    └─────────────┬───────────────┘
                                                                  │ DMAMUX1_ChannelN->CCR = req_id
     "Какой поток обслуживает USART1_TX?"                        ▼
     — фиксировано в кремнии, смотреть в _N::DMA             ┌─────────────────────┐
       (см. §6) или в RM0090 Table 42                       │ DMAMUX1 — программный │
                                                             │ маршрутизатор: ЛЮБОЙ  │
                                                             │ канал → ЛЮБАЯ периферия│
                                                             └─────────────────────┘
```

| | F4/F7 | G0 |
| --- | --- | --- |
| Единица | поток (8 на контроллер, всего 16) | канал: 5 или 7 у DMA1, плюс 5 у DMA2, если он есть |
| Кто связывает с периферией | кремний: у каждого потока фиксированный список запросов, выбор через CHSEL | DMAMUX1: любой канал может взять любой номер запроса |
| Что выбираете вы | один из готовых маршрутов, например `USART::_3::DMA::TX_DMA1_Stream3` или `TX_DMA1_Stream4` — имя показывает занятый ресурс | любой свободный канал, например `DMA1_Channel4_BASE`; номер запроса подставляет периферия |

---

**G4** использует те же регистры каналов и DMAMUX, что и G0. На G4 у каждого контроллера 6 или 8 каналов, у каждого канала свой IRQ. Первый канал DMA2 соответствует слоту DMAMUX 6 или 8. Тактирование DMAMUX включается отдельным битом. Номера запросов берутся из карты G4. [STM32G4 RM0440](https://www.st.com/resource/en/reference_manual/dm00355726-stm32g4-series-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf)

**L0** использует те же регистры каналов. У DMA1 есть 5 или 7 каналов. Для каждого канала аппаратно задан список запросов, выбор идёт через его четырёхбитное поле в `DMA1_CSELR`. Ноль может быть допустимым выбором, например для ADC на DMA1 Channel 1 у L072. У канала 1 свой IRQ, каналы 2–3 делят вектор, а каналы 4–5 или 4–7 делят другой. Для четырёх независимых обработчиков на последнем векторе нужно задать `IRQ_MAX_SHARED >= 4` в заголовке настроек IRQ. [STM32L0x2 RM0376](https://www.st.com/resource/en/reference_manual/rm0376-ultralowpower-stm32l0x2-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

## 4. Регистровая абстракция

Как и в [UART](UART.md)/[SPI](SPI.md), различия имён регистров спрятаны за небольшими приватными функциями доступа и `constexpr`-масками:

```cpp
volatile uint32_t& _CR();    // ->CR   (F4/F7, DMA_Stream_TypeDef) | ->CCR  (G0/G4/L0, DMA_Channel_TypeDef)
volatile uint32_t& _NDTR();  // ->NDTR                              | ->CNDTR
volatile uint32_t& _PAR();   // ->PAR                               | ->CPAR
volatile uint32_t& _MAR();   // ->M0AR                              | ->CMAR
```

Плюс маски с общими для семейств именами:

- `CR_EN`/`CR_MINC`/`CR_PINC`/`CR_CIRC` — одинаковый смысл, разные макросы CMSIS (`DMA_SxCR_EN` и `DMA_CCR_EN`);
- `FLAG_TC`/`FLAG_ALL` — позиции внутри группы флагов одного потока/канала (раздел 8).

Весь публичный API (`SetMemAddr`, `SetCount`, `ClearFlags`, `GetTC_Flag`, `Enable_IRQ`, `Stream_EN`, …) написан один раз поверх них и использует аппаратные определения, выбранные при компиляции.

---

## 5. Статическая таблица дескрипторов и защита от двойной инициализации

**Дескрипторы.** В дескрипторе потока или канала хранятся регистры флагов, смещение битов и номер IRQ.

- `dma_hw::resources` — таблица `static const` во **Flash**.
- `dma_used` — отдельный обнуляемый массив занятости в **RAM** с теми же индексами.
- После успешного `SetUp()` указатель `_info` объекта ссылается на константный дескриптор.

**Поиск индекса.** Конструктор определяет индекс по адресам регистров CMSIS и сохраняет его в одном байте. Для `constinit` с числовым адресом поиск выполняется при компиляции. Для перегрузки с указателем поиск ограничен числом каналов. `SetUp()` и `Release()` используют готовый индекс. Принимается точный базовый адрес потока или канала. DMA2 на G0 использует индексы дескрипторов/DMAMUX 7…11 и собственные ISR/IFCR.

**Владение:**

- Успешный `SetUp()` помечает ресурс занятым этим объектом.
- Повторный `SetUp()` — этим или другим объектом на том же ресурсе — возвращает `InitError` до `Release()` владельца.
- Завершение передачи владение не снимает.
- `SetUp()`/`Release()` выполняются в основном цикле; согласование доступа — за вызывающим кодом.

---

## 6. _N::DMA — именованные таблицы запросов

Тип значения общий для всех драйверов:

```cpp
struct DMAReq {
#if defined(STM32F4) || defined(STM32F7) || defined(STM32L0)
    uintptr_t stream;   // DMAx_Streamy_BASE или DMA1_Channely_BASE
    uint32_t  ch;       // CHSEL (0..7) или селектор CSELR (0..15)
#else
    uint32_t  ch;       // номер запроса DMAMUX1
#endif
    uintptr_t   periph_base;  // периферия-владелец (0 = маршрут проверяет сам потребитель)
    DMA_Sx::DIR direction;    // To_Per / From_Per
};
```

**Именованные маршруты находятся у каждой периферии**, в её `*_defs.hpp`, рядом с выводами:

```cpp
struct USART::_1 {
    struct DMA {
#if defined(STM32F4) || defined(STM32F7)
        static constexpr DMA_Sx::DMAReq TX_DMA2_Stream7 = {DMA2_Stream7_BASE, 4U, USART1_BASE, DMA_Sx::DIR::To_Per};
        static constexpr DMA_Sx::DMAReq RX_DMA2_Stream2 = {DMA2_Stream2_BASE, 4U, USART1_BASE, DMA_Sx::DIR::From_Per};
        static constexpr DMA_Sx::DMAReq RX_DMA2_Stream5 = {DMA2_Stream5_BASE, 4U, USART1_BASE, DMA_Sx::DIR::From_Per};
#elif defined(STM32G0)
        static constexpr DMA_Sx::DMAReq TX = {51U, USART1_BASE, DMA_Sx::DIR::To_Per};
        static constexpr DMA_Sx::DMAReq RX = {50U, USART1_BASE, DMA_Sx::DIR::From_Per};
#endif
    };
    // instance, выводы TX/RX ...
};
```

- Эти таблицы отвечают на вопрос, **какое число записать в CHSEL (F4/F7) или в DMAMUX1 (G0)**, чтобы поток/канал слушал нужную периферию. Выбор регистров — задача функций доступа (раздел 4).
- Имена F4/F7 содержат контроллер и поток (`RX_DMA2_Stream2`, `RX_DMA2_Stream5`), поэтому занятый ресурс виден сразу.
- На G0 остаются `TX`/`RX`: физический канал задаётся отдельно в конструкторе.
- Старые таблицы вида `DMA_Sx::Req::Usart1` перенесены в периферию; чтобы использовать маршруты, подключите заголовок соответствующей периферии.

---

## 7. SetUp() — пошагово

1. **Найти.** Определить точный аппаратный ресурс.
2. **Проверить.** Взять запрос из конструктора, либо `settings.channel`, если в конструкторе его нет. Проверить итоговый CHSEL/номер запроса, направление, размер данных, выравнивание адресов и счётчик (0…65535).
   - `Mem_To_Mem` работает через потоки DMA2 на F4/F7 и через любой доступный канал DMA на G0/G4/L0. Запрос периферии не требуется, кольцевой режим запрещён. Для передачи с периферией через DMAMUX нулевой запрос возвращает `InitError`.
   - Допустимость запроса для данной периферии на данном МК проверяет драйвер периферии.
3. **Захват и тактирование.** Занять свободный ресурс и включить тактирование контроллера DMA. На G0 это включает и DMAMUX1. На G4 отдельно устанавливается бит тактирования DMAMUX1.
4. **Остановка.** `Stream_EN(DISABLE)`: снять EN и ждать EN = 0 (без таймаута). Сбросить флаги этого ресурса.
5. **Запись.** На F4/F7 выставить direct mode. Записать конфигурацию, адреса и счётчик. G0/G4 используют соответствующий слот DMAMUX. L0 меняет только поле выбранного канала в CSELR.
6. **Вернуть `InitOK`** с выключенным DMA. Нулевые адреса/счётчик допустимы для отложенной подготовки — задайте их перед запуском.

Отклонённые настройки ничего не занимают и не меняют регистры. Размер элемента одинаков для обоих портов. Методы адресов/счётчика требуют успешной настройки и EN = 0; проверяйте возвращаемые статусы.

---

## 8. Флаги: один регистр на несколько каналов

Контроллеры упаковывают флаги **нескольких** потоков/каналов в один регистр (F4/F7: `LISR`/`HISR`; G0/G4/L0: `ISR`). У каждого потока/канала своя небольшая группа бит со смещением `if_offset`:

```cpp
inline void ClearFlags() { *_info->ifcr = FLAG_ALL << _info->if_offset; }
inline bool GetTC_Flag() { return (*_info->isr & (FLAG_TC << _info->if_offset)) != 0; }
inline bool GetHT_Flag() const { return (*_info->isr & (FLAG_HT << _info->if_offset)) != 0; }
inline void ClearHT_Flag() { *_info->ifcr = FLAG_HT << _info->if_offset; }
inline void ClearTC_Flag() { *_info->ifcr = FLAG_TC << _info->if_offset; }
```

- `GetHT_Flag()` читает флаг половины передачи независимо от того, включено ли прерывание HT.
- `ClearHT_Flag()`/`ClearTC_Flag()` сбрасывают только свой флаг; `ClearFlags()` — все флаги этого ресурса. Флаги других потоков не затрагиваются.
- Каждый сброс — одна запись в регистр сброса (без «прочитать-изменить-записать»).
- Все методы требуют успешного `SetUp()`. Включение источников прерываний и обработка ошибок — задача потребителя.
- ADC использует их вместе с `GetIRQFlags()` в своём обработчике DMA: HT включается через `ADC_N::IRQ_en`, кольцевые HT/TC инвалидируют соответствующую половину буфера (весь буфер, если HT выключен). См. [ADC.md](ADC.md).

**Смещения:**

| Семейство | Бит в группе | Смещения |
| --- | --- | --- |
| F4/F7 | 6 | `0, 6, 16, 22` в каждом регистре — биты 15:12 зарезервированы, поэтому смещения явно прописаны в `dma_streams[]` |
| G0/G4/L0 | 4 | `(номер_канала - 1) * 4` |

`ClearFlags()` на G0/G4/L0 очищает отдельные флаги TC, HT и TE одной записью в IFCR. На затронутых моделях запись в CGIF может скрыть ошибку, возникшую в том же такте. [ST ES0548](https://www.st.com/resource/en/errata_sheet/es0548-stm32g0b1xbxcxe-device-errata-stmicroelectronics.pdf)

**Общие векторы на G0:**

- Channel2/3 делят `DMA1_Channel2_3_IRQn`.
- Другой вектор обслуживает Channel4/5, или Channel4…7, или Channel4…7 вместе с DMA2 Channel1…5 (зависит от МК), а также переполнение DMAMUX.
- [IRQ_Registry](IRQ_Registry.md) допускает несколько обработчиков на вектор; вместимость по умолчанию — 3, при большем числе потребителей одной линии увеличьте её в заголовке настроек.
- Это безопасно: `Dispatch()` вызывает все зарегистрированные обработчики, а каждый `DMA_Sx` проверяет только **свой** `if_offset`.

---

## 9. Интеграция с периферийными драйверами

### Неблокирующая остановка (используется USART)

| Метод | Поведение | Где вызывать |
| --- | --- | --- |
| `RequestStop()` | один раз сбрасывает EN и сразу возвращается | прерывание или main |
| `IsEnabled()` | однократно читает EN | где угодно |
| `Stream_EN(DISABLE)` | сбрасывает EN и **ждёт** EN = 0 | только основной цикл, никогда в прерывании |

`RequestStop()` и `IsEnabled()` требуют успешного `SetUp()` и флаги состояния не сбрасывают.

- **F4/F7:** программная остановка порождает TC; USART завершает остановленный RX-пакет в обработчике DMA RX после этого события.
- **G0:** остановка посреди переноса не гарантирует точный CNDTR. Поэтому USART использует простую остановку по IDLE: отключить DMAR, выключить DMA без ожидания, сообщить о пакете в прерывании USART. Последний запрос должен быть уже обслужен; ошибочные пакеты отбрасываются без использования CNDTR. Это не API восстановления после произвольной остановки.

### Как драйверы периферии используют DMA_Sx

[UART](UART.md), [SPI](SPI.md), [ADC](ADC.md) и [I2C](I2C.md) настраивают DMA из конструктора в `SetUp()`; [TIM](TIM.md#8-independent-pwm-dma) настраивает DMA каналов в `SetUpPWM()`. Общие шаги:

1. Конструктор получает именованный маршрут F4/F7 (или канал G0) и проверяет владельца/направление при компиляции. Дублирующих таблиц DMA в USART/SPI/ADC/I2C больше нет; TIM сохраняет свою карту маршрутов каналов.
2. Драйвер заполняет `DMA_Sx::StreamSettings` (направление, адрес регистра данных, ширина, `minc = true`) и вызывает `dma.SetUp(cfg)`. Драйвер никогда не трогает `_CR()`/`_NDTR()` напрямую — только публичный API `DMA_Sx`.
3. Драйвер регистрирует свои обработчики: USART/SPI/I2C — отдельные обработчики DMA TX и DMA RX (отличные от обработчика периферии); TIM — по одному на DMA каждого канала, прерывание таймера флаги DMA не опрашивает.
4. Если TX и RX DMA делят вектор NVIC, это всё равно два места в реестре; каждый обработчик проверяет только свои флаги.

`DMA_Sx` не знает, «чей это TC» — этот смысл добавляет драйвер периферии поверх `GetTC_Flag()`/`GetIRQFlags()`/`ClearFlags()`.

---

## 10. Подробности интеграции

### Интеграция UART

**`CanUseRequest(DMAReq req) const`** — проверяет маршрут относительно потока и preset из конструктора, не трогая регистры и владение:

- F4/F7: нужен тот же поток; существующий preset должен совпадать с `req.ch`.
- G0: подходит любой канал; его существование проверяет `SetUp()`.
- Если preset не задан, потребитель передаёт подходящий `req.ch` в `SetUp()`.

**`GetErrorFlags() const`** возвращает нормализованные биты ошибок. До настройки возвращает ноль. TEIF сообщает об ошибках переноса на всех поддерживаемых семействах. На F4/F7 в прямом режиме также доступен DMEIF. В снимок не входит FEIF, его сбрасывает `ClearFlags()`. Читайте биты ошибок до их сброса.

**`GetIRQFlags()`** — за **одно** чтение ISR возвращает HT, TC и поддерживаемые ошибки; разбор — публичными `DMA_Sx::FLAG_HT`, `FLAG_TC`, `FLAG_ERRORS` (позиции приведены к первой группе). FEIF исключён. Флаги не сбрасываются, DMA не останавливается; до `SetUp()` возвращается 0. USART/SPI/ADC/TIM/I2C используют этот единый снимок; ADC берёт из него и HT без повторного чтения ISR. TC от остановки, запрошенной после снимка, обрабатывается следующим прерыванием DMA.

### Явные имена маршрутов — 15.10.2026

Все маршруты F4/F7 содержат контроллер и поток: `USART::_3::DMA::TX_DMA1_Stream3`, `SPI::_1::DMA::RX_DMA2_Stream0`, `ADC_N::_1::DMA::RX_DMA2_Stream4`.

- Они заменили старые имена `TX`/`RX` и `TX_alt`/`RX_alt` — обновите объявления в приложении.
- Адреса потоков и значения CHSEL не изменились. `DMAReq` хранит целочисленный `DMAx_Streamy_BASE`; указатель формирует `DMA_Sx`.
- На G0 имена `TX`/`RX` сохранены: канал явно задаётся в конструкторе.
- Маршрут USART1 DMA2_Stream5 / CH4 называется `RX_DMA2_Stream5` (он обслуживает RX). Маршруты Uart7/Uart8 и G0 Usart3…6 есть там, где есть эта периферия.

### Подготовка передачи SPI

`PrepareTransfer(uint32_t addr, uint32_t count, FunctionalState minc, uint32_t irq_mask)` —
inline-операция для **захваченного, остановленного** DMA при отключённых запросах
периферии. Вызывающий код гарантирует корректный выровненный адрес памяти,
1..65535 элементов, корректные MINC и маску источников IRQ (OR значений
`DMA_Sx::IRQ`). Проверок аргументов, владения и EN нет. Метод записывает адрес
памяти и счётчик, обновляет MINC и переданные биты IRQ одним изменением
управляющего регистра и очищает флаги своего ресурса. Остальные биты управления
сохраняются. Метод не обращается к NVIC, не запускает DMA, не ждёт и не
обслуживает кеш. SPI использует его после проверки статуса/буферов/наличия DMA;
при этом `irq_mask=0`, поскольку SPI настраивает источники IRQ один раз в
`SetUpDMA()`. Отдельные методы записи с проверками остаются доступны.

### Остановка SPI

SPI получает DMA в конструкторе; обработчики SPI, DMA TX и DMA RX регистрируются отдельно. При снятии NSS драйвер только отключает источники и запрашивает остановку — без ожиданий в прерываниях. F4/F7 фиксируют TC остановки в прерывании DMA. Для slave RX на G0 последний запрос должен быть обслужен до остановки по NSS; `Process()` читает счётчик. При ошибке пакет отбрасывается.

### Независимые каналы TIM

- TIM принимает до четырёх привязок `{вывод, dma}`. `SetUpPWM()` захватывает DMA каждого канала и регистрирует отдельный обработчик, даже на общем векторе.
- DMA каждого PWM-канала использует запрос TIMx_CHx с CCDS = 1 и свой бит CCxDE — без размножения TIMx_UP.
- 16-битные таймеры — `uint16_t`/Half_Word; 32-битные TIM2/TIM5 — `uint32_t`/Word.
- На F7 System очищает TX-буфер в кеше.
- Каждый обработчик DMA читает только свои флаги, останавливает поток без ожидания, публикует статус OK/Error своего канала и вызывает его callback; остальные каналы продолжают работу. TC означает «буфер отправлен», а не «последний период PWM закончился на выводе».
- Изменения DIER из `main` вызывающий код окружает маскированием затронутых прерываний TIM/DMA; обработчики одного объекта не должны вытеснять друг друга. `DeInit()` освобождает DMA и регистрации из `main`.
- `SetUpPWM()` включает NVIC при инициализации; `SendDMA()` снова разрешает TE/DME через `Enable_IRQ(..., false)`, сохраняя маску NVIC вызывающего кода. См. [TIM.md](TIM.md).

---

## 11. Примеры использования

- [Самостоятельное копирование на G0 с обработчиком IRQ](#самостоятельное-копирование-на-g0-с-обработчиком-irq)

### G0 — отдельный DMA_Sx с явным каналом и запросом

```cpp
constinit DMA_Sx dma_tx(DMA1_Channel4_BASE, USART::_1::DMA::TX);
constinit DMA_Sx dma_rx(DMA1_Channel5_BASE, USART::_1::DMA::RX);
// Ch2/Ch3 и Ch4/Ch5 делят векторы — выбирайте пары, не пересекающиеся с другой периферией.
```

### F4/F7 — через определения _N::DMA (стрим уже зашит в DMAReq)

```cpp
constinit DMA_Sx dma_rx(USART::_1::DMA::RX_DMA2_Stream2);       // CHSEL = 4
// Альтернативный маршрут того же запроса (не одновременно):
// constinit DMA_Sx dma_rx(USART::_1::DMA::RX_DMA2_Stream5);    // CHSEL = 4
```

### G4 и L0 — самостоятельное использование

Выберите объявление для своего МК. В `SetUp()` укажите направление, ширину элемента и адрес регистра периферии.

```cpp
// STM32G431/G474: DMA2 Channel 1 получает запрос USART1_TX через DMAMUX1.
constinit DMA_Sx dma_tx(DMA2_Channel1_BASE, 25U);

// STM32L072: ADC использует селектор 0 на DMA1 Channel 1.
constexpr DMA_Sx::DMAReq adc_rx{DMA1_Channel1_BASE, 0U, ADC1_BASE, DMA_Sx::DIR::From_Per};
constinit DMA_Sx dma_rx(adc_rx);
```

### Автономный перенос память→память

На F4/F7 нужен DMA2, и `SetUp()` в этом режиме включает его аппаратный FIFO. На G0/G4/L0 используется выбранный канал DMA. Перенос запускается вызовом `Stream_EN(ENABLE)`. Оба адреса должны быть доступны выбранному DMA. На F7 за обслуживание D-cache кешируемых буферов отвечает вызывающий код.

`per_address` задаёт источник, `mem_address` — назначение. В примере копирования ОЗУ оба адреса увеличиваются. Для чтения или записи по фиксированному адресу, доступному DMA, отключите инкремент с соответствующей стороны. Счётчик задаётся в элементах размера `data_size`.

```cpp
#if defined(STM32F4) || defined(STM32F7)
static constinit DMA_Sx copier(DMA2_Stream6_BASE);
#else
static constinit DMA_Sx copier(DMA1_Channel3_BASE);
#endif

DMA_Sx::StreamSettings cfg;
cfg.direction = DMA_Sx::DIR::Mem_To_Mem;
cfg.data_size = DMA_Sx::SIZE::Word;
cfg.minc      = true;
cfg.pinc      = true;

if (copier.SetUp(cfg) == SysInitStatus::InitOK
    && copier.SetPerAddr(reinterpret_cast<uint32_t>(src)) == SysStatus::OK
    && copier.SetMemAddr(reinterpret_cast<uint32_t>(dst)) == SysStatus::OK
    && copier.SetCount(len) == SysStatus::OK) {
    copier.Stream_EN(ENABLE);
    // В основном цикле проверяйте FLAG_ERRORS и FLAG_TC через GetIRQFlags().
    // Перед чтением результата или повторной настройкой вызовите Stream_EN(DISABLE).
}
```

### Через периферийный драйвер (типичный случай — см. UART.md/SPI.md)

```cpp
constinit USART a(USART::_3::instance, 115200, USART::_3::TX::PD8, USART::_3::RX::PD9,
                  USART::_3::DMA::TX_DMA1_Stream3);

if (a.SetUp() == SysInitStatus::InitOK)   // настраивает DMA и регистрирует его обработчик
    a.Send_DMA(buf, len);
```

---

### Самостоятельное копирование на G0 с обработчиком IRQ

Этот пример использует G0. SetUp настраивает DMA, но не регистрирует обработчик приложения. Здесь занят физический канал, зарегистрирован один адаптер, флаги читаются один раз, ошибка имеет приоритет над TC. Этот канал нельзя одновременно отдавать драйверу периферии. IRQ запрашивает остановку без ожидания. FinishFromMain подтверждает остановку перед Release. Остальные обработчики общего вектора сохраняются. Кольцевой режим для такого переноса должен быть выключен.

```cpp
#include "dma.hpp"
#include "irq_registry.hpp"
constinit DMA_Sx copier(DMA1_Channel3_BASE, 0u);
static uint32_t source[4] = {1, 2, 3, 4}, destination[4];
class CopyIRQ : public IIRQHandler {
public:
    volatile bool done = false;
    volatile uint32_t errors = 0;
    void HandleIRQ() override {
        const uint32_t flags = copier.GetIRQFlags();
        if (!(flags & (DMA_Sx::FLAG_TC | DMA_Sx::FLAG_ERRORS))) return;
        copier.RequestStop();
        copier.ClearFlags();
        errors = flags & DMA_Sx::FLAG_ERRORS;
        __DMB();
        done = errors == 0;
    }
};
CopyIRQ handler;
void SetupAndStart() {
    DMA_Sx::StreamSettings config;
    config.direction = DMA_Sx::DIR::Mem_To_Mem;
    config.data_size = DMA_Sx::SIZE::Word;
    config.minc = config.pinc = true;
    config.per_address = reinterpret_cast<uint32_t>(source);
    config.mem_address = reinterpret_cast<uint32_t>(destination);
    config.count = 4;
    if (copier.SetUp(config) != SysInitStatus::InitOK)
        System::DebugTrap("DMA setup");
    IRQn_Type vector = copier.GetIRQn();
    NVIC_DisableIRQ(vector);
    if (IRQ_Registry::Register(vector, &handler) != SysInitStatus::InitOK)
        System::DebugTrap("DMA register");
    copier.Enable_IRQ(DMA_Sx::IRQ::TC, false);
    copier.Enable_IRQ(DMA_Sx::IRQ::TE, false);
    NVIC_EnableIRQ(vector);
    copier.Stream_EN(ENABLE);
}
SysStatus FinishFromMain() {
    // Call after done/error, serialized with this channel's IRQ.
    copier.Stream_EN(DISABLE);
    IRQn_Type vector = copier.GetIRQn();
    bool enabled = NVIC_GetEnableIRQ(vector) != 0;
    NVIC_DisableIRQ(vector);
    IRQ_Registry::Unregister(vector, &handler);
    if (enabled && IRQ_Registry::HasHandlers(vector)) NVIC_EnableIRQ(vector);
    return copier.Release();
}
```

---

## 12. Угловые случаи

- **Счётчик.** `SetUp()` допускает нулевые адреса/счётчик без запуска. `SetCount()` принимает 1…65535 **элементов** (не обязательно байт).
- **Методы адресов** требуют ненулевых адресов, выровненных по ширине порта. Возвращают `NotInit`, если объект ничем не владеет, `Busy` при EN = 1, `Error` при неверных аргументах; при отказе регистры не меняются.
- **Приоритет запроса.** Запрос из конструктора важнее `settings.channel`. Значение должно помещаться в CHSEL (0…7), CSELR (0…15) или в поле DMAREQ_ID данного МК. Зарезервированные номера и маршруты проверяет драйвер периферии.
- **Остановка.** `Stream_EN(DISABLE)` ждёт EN = 0 без SysTick и таймаута — только основной цикл. Код прерываний использует `RequestStop()` и ждёт аппаратного события завершения.
- **Перед включением** вызывающий код готовит корректные аргументы передачи. MINC/PINC/CIRC меняются только у остановленного канала.
- **Общие векторы G0** зависят от модели (раздел 8). Задайте `IRQ_MAX_SHARED` по реальному числу независимых потребителей.

### Освобождение и передача ресурса

`Release()`:

- возвращает `OK` после остановки и сброса своего ресурса, очистки флагов и снятия занятости; `NotInit`, если объект ничем не владеет;
- на F4/F7 также сбрасывает M1AR/FIFO; на G0/G4 — конфигурацию своего канала DMAMUX и флаг переполнения. На L0 очищает поле своего канала в CSELR;
- сохраняет выбор потока/запроса из конструктора;
- оставляет включёнными общие линии NVIC и тактирование контроллера.

После этого другой объект может занять ресурс с другим запросом. **До** освобождения владелец-периферия отключает свои DMA-запросы и удаляет свой обработчик.

### Обслуживание кеша

| Момент | Вызов (размер в байтах) |
| --- | --- |
| перед TX | `System::CacheClean` |
| перед RX | `System::CacheCleanInvalidate` |
| после подтверждённого завершения/остановки RX | `System::CacheInvalidate` |

- Драйверы периферии делают это сами и определяют фактически принятый диапазон до передачи данных приложению. При прямом использовании `DMA_Sx` вызовы делает пользователь; `DMA_Sx` не хранит состояние кеша/буфера.
- В конструкторах периферии по умолчанию `System::CachePolicy::Cacheable`: допускается любой корректный DMA-буфер. `NonCacheable` пропускает вызовы кеша для всей периферии (TX/RX вместе; все каналы TIM); пользователь тогда обязан передавать только DTCM/некешируемые буферы MPU. Автоматического определения области нет. При прямой работе с `DMA_Sx` пользователь сам пропускает вызовы кеша для некешируемой памяти. Кешируемый RX-буфер должен владеть всеми затронутыми 32-байтными линиями, включая выравнивающие байты. Процессор не обращается к части буфера, принадлежащей DMA, во время передачи.
- На F4/G0 функции пустые и определены inline. Подробнее — [System.md](System.md).

---

## См. также

- [IRQ_Registry.md](IRQ_Registry.md) — обработчиками прерываний DMA регистрируются драйверы периферии (а не `DMA_Sx`), в том числе на общих векторах вроде `DMA1_Channel2_3_IRQn`.
- [UART.md](UART.md#6-dma-кеш-и-ошибки), [SPI.md](SPI.md#8-dma-и-кеш), [TIM.md](TIM.md#8-независимые-pwm-dma) — потребители DMA: USART и SPI привязывают DMA в конструкторе и настраивают в `SetUp()`; TIM настраивает DMA каналов в `SetUpPWM()`.
- [System.md](System.md) — `SysStatus`/`SysInitStatus`, функции кеша.
- [Initialization.md](Initialization.md)
- [UART.md](UART.md)
- [SPI.md](SPI.md)
- [ADC.md](ADC.md)
- [I2C.md](I2C.md)
- [TIM.md](TIM.md)
