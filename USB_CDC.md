# USB CDC ACM

[English](#english) · [Русский](#русский)

## English

- [Setup](#setup)
- [Transfers and line settings](#transfers-and-line-settings)
- [Example](#example)

### Setup

Select `"drivers": ["USB_CDC"]` in `project.json` and include `usb_cdc_acm.hpp`. The module uses the [USB Device FS transport](USB.md). Configure the 48 MHz USB clock before `SetUp()`. Pass a static USB device descriptor with the application's VID and PID. Optional string descriptors use the same format as `USB_Device`.

The class supplies one CDC ACM configuration with a control interface, a data interface, bulk OUT/IN on endpoint 1 and interrupt IN on endpoint 2. The configuration descriptor advertises a bus-powered device with a maximum current of 100 mA. On G0 call `Process()` in the main loop.

### Transfers and line settings

| API | Behaviour |
|---|---|
| `SetUp(device, buffers, sizes, count, strings, string_count)` | Connects CDC ACM using `count` caller-owned `RxBuffer` slots and a byte per slot in `sizes`. Optional strings use the last two arguments. |
| `IsConfigured()` | Reports whether the host selected the configuration. |
| `Send(buffer, size)` | Queues one nonempty buffer. The class sends 64-byte chunks and appends a ZLP when the size is a multiple of 64. `OnSent()` runs after the last packet is acknowledged. |
| `GetDataReceivedFlag()` | True while at least one OUT packet is ready. Remains true after releasing a packet when another is queued. |
| `GetRxPacket()` | Returns the oldest packet's pointer and actual size. A null pointer indicates an empty ring. A size of zero indicates a ZLP. |
| `ClearDataReceivedFlag()` | Releases the oldest packet. Reception resumes when a slot is freed from a full ring. |
| `GetLineCoding()` | Returns the baud rate, stop bits, parity and data bits requested by the host. The initial setting is 115200 8N1. |
| `GetControlLineState()` | Returns DTR in bit 0 and RTS in bit 1. |
| `SendSerialState(state)` | Sends the seven-bit CDC serial status to the host. |
| `DeInit()` | Disconnects and releases the USB resources. |

`OnLineCodingChanged()` and `OnControlLineStateChanged()` run after the host acknowledges the new setting. Use them if the application needs to apply the settings to a physical UART. On a bus reset, pending transfers are cancelled and DTR/RTS are cleared.

Reception starts when the host configures the device. Each slot contains one USB packet of up to 64 bytes. Application message boundaries follow the application protocol. A full ring causes OUT to respond with NAK, and the host can retry. Completed packets remain available until released, including across a USB bus reset. Keep the two arrays alive and let the driver manage the lengths and free slots. The driver owns the payload until it publishes the ready flag.

A received buffer remains valid until `ClearDataReceivedFlag()` or `DeInit()`. The main loop may poll and read packets while the IRQ receives into other slots. Serialize `ClearDataReceivedFlag()`, `Send()`, other control operations and line-coding reads in main with the USB and DMA IRQs. Keep both IRQ priorities equal on OTG FS. Call `SetUp()` and `DeInit()` outside callbacks. For DMA, place the RX buffers in DMA-accessible RAM. On F7, `RxBuffer` is aligned to keep adjacent slots on separate cache lines.

### Example

This echo example holds the oldest RX slot until its TX completes. Use the [USB clock and DMA setup](USB.md) for your STM32. Set `APP_USB_VID` and `APP_USB_PID` to the identifiers assigned to the application. Call `ProcessCdc()` each main-loop iteration.

```cpp
#include "usb_cdc_acm.hpp"

constexpr uint16_t vid = APP_USB_VID;
constexpr uint16_t pid = APP_USB_PID;
static constexpr uint8_t device[] = {
    18, 1, 0x00, 0x02, 0x02, 0x02, 0, 64,
    uint8_t(vid), uint8_t(vid >> 8), uint8_t(pid), uint8_t(pid >> 8),
    0x00, 0x01, 0, 0, 0, 1
};

class CdcEcho : public USB_CDC_ACM {
public:
    using USB_CDC_ACM::USB_CDC_ACM;

private:
    void OnSent() override { ClearDataReceivedFlag(); }
};

#if defined(USB_OTG_FS)
static constinit CdcEcho cdc(DMA2_Stream6_BASE, DMA2_Stream7_BASE);
static constexpr IRQn_Type cdc_irqs[] = {OTG_FS_IRQn, DMA2_Stream6_IRQn, DMA2_Stream7_IRQn};
#else
static constinit CdcEcho cdc;
#if defined(STM32G4)
static constexpr IRQn_Type cdc_irqs[] = {USB_LP_IRQn};
#elif defined(STM32G0B1xx) || defined(STM32G0C1xx)
static constexpr IRQn_Type cdc_irqs[] = {USB_UCPD1_2_IRQn};
#else
static constexpr IRQn_Type cdc_irqs[] = {USB_IRQn};
#endif
#endif
static constexpr size_t rx_count = 4;
static USB_CDC_ACM::RxBuffer rx[rx_count];
static uint8_t sizes[rx_count];

SysInitStatus StartCdc()
{
    return cdc.SetUp({device, sizeof(device)}, rx, sizes, rx_count);
}

void ProcessCdc()
{
#if defined(USB_DRD_FS)
    cdc.Process();
#endif
    if (!cdc.IsConfigured() || !cdc.GetDataReceivedFlag())
        return;

    constexpr size_t irq_count = sizeof(cdc_irqs) / sizeof(cdc_irqs[0]);
    bool enabled[irq_count];
    for (size_t i = 0; i < irq_count; ++i) {
        enabled[i] = NVIC_GetEnableIRQ(cdc_irqs[i]);
        NVIC_DisableIRQ(cdc_irqs[i]);
    }

    const auto packet = cdc.GetRxPacket();
    if (packet.data && cdc.IsConfigured()) {
        if (packet.size)
            cdc.Send(packet.data, packet.size); // Busy leaves the slot queued until OnSent.
        else
            cdc.ClearDataReceivedFlag();
    }

    for (size_t i = 0; i < irq_count; ++i)
        if (enabled[i]) NVIC_EnableIRQ(cdc_irqs[i]);
}
```

### Reference

[USB-IF CDC 1.2 and PSTN subclass specification](https://www.usb.org/document-library/class-definitions-communication-devices-12)

## Русский

- [Настройка](#настройка)
- [Обмен и параметры порта](#обмен-и-параметры-порта)
- [Пример](#пример)

### Настройка

Укажите `"drivers": ["USB_CDC"]` в `project.json` и подключите `usb_cdc_acm.hpp`. Модуль использует общий [USB Device FS](USB.md). До `SetUp()` настройте 48 МГц для USB. Передайте статический дескриптор устройства с VID и PID приложения. Строковые дескрипторы задаются так же, как в `USB_Device`.

Класс предоставляет одну конфигурацию CDC ACM с управляющим интерфейсом и интерфейсом данных. Endpoint 1 обслуживает bulk OUT/IN, endpoint 2 — interrupt IN для уведомлений. Дескриптор конфигурации указывает питание от USB и ток до 100 мА. На G0 вызывайте `Process()` в основном цикле.

### Обмен и параметры порта

| API | Поведение |
|---|---|
| `SetUp(device, buffers, sizes, count, strings, string_count)` | Подключает CDC ACM. Приложение выделяет `count` слотов `RxBuffer` и по одному байту на слот в `sizes`. Строковые дескрипторы необязательны. |
| `IsConfigured()` | Сообщает, выбрал ли хост конфигурацию. |
| `Send(buffer, size)` | Запускает отправку непустого буфера пакетами по 64 байта. При длине, кратной 64, добавляет ZLP. `OnSent()` вызывается после подтверждения последнего пакета. |
| `GetDataReceivedFlag()` | Установлен, пока в кольце есть готовый пакет. После освобождения пакета остаётся установленным, если ждёт следующий. |
| `GetRxPacket()` | Возвращает указатель на самый старый пакет и его фактическую длину. Нулевой указатель означает пустое кольцо, длина 0 — ZLP. |
| `ClearDataReceivedFlag()` | Освобождает самый старый пакет. Если кольцо было заполнено, приём возобновляется. |
| `GetLineCoding()` | Возвращает скорость, стоп-биты, чётность и разрядность, заданные хостом. Начальные параметры — 115200 8N1. |
| `GetControlLineState()` | Возвращает DTR в бите 0, RTS — в бите 1. |
| `SendSerialState(state)` | Отправляет хосту семибитный статус последовательного порта. |
| `DeInit()` | Отключает устройство и освобождает ресурсы USB. |

`OnLineCodingChanged()` и `OnControlLineStateChanged()` срабатывают после подтверждения новых параметров хостом. Через эти обработчики приложение может применить параметры к физическому UART. Сброс шины отменяет обмен и сбрасывает DTR/RTS.

Приём включается после выбора конфигурации хостом. В одном слоте хранится один USB-пакет размером до 64 байт. Границы сообщений определяет прикладной протокол. При заполнении кольца endpoint отвечает NAK и хост может повторить передачу. Готовые пакеты остаются в кольце до освобождения, в том числе при сбросе USB. Оба массива должны жить до `DeInit()`. Длинами и свободными слотами управляет драйвер.

Указатель на принятый пакет действителен до `ClearDataReceivedFlag()` или `DeInit()`. Основной цикл может проверять флаг и читать готовый пакет, пока IRQ принимает данные в другие слоты. Вызовы `ClearDataReceivedFlag()`, `Send()`, другие операции управления и чтение параметров из основного цикла сериализуйте с IRQ USB и DMA. На OTG FS задавайте одинаковый приоритет этим IRQ. `SetUp()` и `DeInit()` вызывайте вне callbacks. При работе с DMA размещайте буферы в доступной DMA памяти. На F7 `RxBuffer` выровнен так, чтобы соседние слоты занимали разные кеш-линии.

### Пример

В [примере эха выше](#example) приложение читает кольцо из основного цикла, а `OnSent()` освобождает отправленный слот. Подставьте VID и PID приложения через `APP_USB_VID` и `APP_USB_PID`. Вызывайте `ProcessCdc()` на каждой итерации основного цикла. Настройка тактирования и условия использования DMA описаны в [USB.md](USB.md).

### Источник

[USB-IF CDC 1.2 и спецификация подкласса PSTN](https://www.usb.org/document-library/class-definitions-communication-devices-12)
