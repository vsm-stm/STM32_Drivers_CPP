# USB Device Full Speed

[English](#english) · [Русский](#русский)

## English

### Overview

`USB_Device` handles enumeration on EP0 and single packets on bulk and interrupt endpoints. The application supplies the descriptors and the IN/OUT buffers. The driver uses OTG FS on STM32F4/F7 and PMA on USB-equipped STM32L0/G4 and STM32G0B0/G0B1/G0C1.

Use the [USB_CDC module](USB_CDC.md) for a CDC ACM virtual serial port.

### SetUp and packet exchange

Add `"drivers": ["USB"]` to `project.json` and include `usb_device.hpp`. The application starts SysTick and configures the USB clock at an accurate 48 MHz before calling `SetUp()`. Keep the oscillator and USB clock selection stable while the device is connected. With OTG FS use PA11 for D−, PA12 for D+ and PA9 for VBUS sensing.

| API | Contract |
|---|---|
| `SetUp(descriptors)` | Checks the descriptors, prepares EP0 and connects the device. Keep the descriptors alive until `DeInit()`. |
| `IsConfigured()` | Becomes true after the host selects the configuration. |
| `Send(ep, data, size)` | Sends one IN packet up to the endpoint's maximum packet size. Size zero sends a ZLP. |
| `Receive(ep, data, capacity)` | Arms one OUT packet. The buffer must hold the endpoint's maximum packet size. |
| `Process()` | G0 only. Call it in every main-loop iteration to finish deferred OUT and SETUP transactions. |
| `OnConfigured(bool)`, `OnSent(ep)`, `OnReceived(ep, length)`, `OnTransferError(ep, in)` | Override the notifications needed by the application. They run in IRQ context or in `Process()` on G0. A configuration change or reset cancels outstanding packets. |
| `DeInit()` | Disconnects, stops transfers and releases IRQ registrations and DMA ownership. Call from the main loop. |

Keep the data buffer until the completion notification or cancellation. When starting transfers in main, serialize the calls with the USB IRQ and the configured DMA IRQs. Keep these IRQs at the same priority.

On G0 keep SysTick running from the core clock. The IRQ records the time of OUT or SETUP and leaves the packet in PMA. `Process()` reads it after the interval required by the errata. Call `SetUp()` and `DeInit()` outside the callbacks. The board must supply and enable the USB power domain where applicable. [ES0547](https://www.st.com/resource/en/errata_sheet/dm00760231-.pdf#page=17) · [ES0548](https://www.st.com/resource/en/errata_sheet/dm00760234-stm32g0b1xbxcxe-device-errata-stmicroelectronics.pdf#page=22) · [ES0549](https://www.st.com/resource/en/errata_sheet/es0549-stm32g0c1xcxe-device-errata-stmicroelectronics.pdf#page=22)

### Enumeration example

Supply your VID and PID in `APP_USB_VID` and `APP_USB_PID`. This interface uses EP0 only.

```cpp
#include "usb_device.hpp"

constexpr uint16_t vid = APP_USB_VID;
constexpr uint16_t pid = APP_USB_PID;
static constexpr uint8_t device[] = {
    18, 1, 0x00, 0x02, 0, 0, 0, 64,
    uint8_t(vid), uint8_t(vid >> 8), uint8_t(pid), uint8_t(pid >> 8),
    0x00, 0x01, 0, 0, 0, 1
};
static constexpr uint8_t configuration[] = {
    9, 2, 18, 0, 1, 1, 0, 0x80, 50,
    9, 4, 0, 0, 0, 0xFF, 0, 0, 0
};

static constinit USB_Device usb;

SysInitStatus StartUsb()
{
    // Call after System::Init() and the application-specific 48 MHz setup.
    return usb.SetUp({{device, sizeof(device)}, {configuration, sizeof(configuration)}});
}

void ProcessUsb()
{
#if defined(USB_DRD_FS)
    usb.Process(); // Call in the main loop.
#endif
}
```

### DMA on OTG FS

To supply TX and RX DMA streams, declare the device as `USB_Device usb(DMA2_Stream6_BASE, DMA2_Stream7_BASE)`. The driver uses DMA2 for data packets whose buffer address and length are word-aligned. The CPU handles EP0 and the other packets. Buffers for DMA must be accessible by DMA2. On F7, give cacheable RX buffers their own cache lines, or select `System::CachePolicy::NonCacheable` and place both buffers in non-cacheable DMA-accessible memory.

The base supports one configuration, alternate setting zero and 64-byte EP0. On PMA, the IN and OUT sides of one endpoint number share its transfer type. The descriptors must fit the hardware packet memory.

## Русский

### Назначение

`USB_Device` выполняет перечисление через EP0 и обменивается отдельными пакетами через bulk и interrupt endpoints. Дескрипторы и буферы IN/OUT предоставляет приложение. На STM32F4/F7 используется OTG FS, на STM32L0/G4 и STM32G0B0/G0B1/G0C1 с USB — PMA.

Для виртуального последовательного порта CDC ACM подключите [модуль USB_CDC](USB_CDC.md).

### Инициализация и обмен

Добавьте `"drivers": ["USB"]` в `project.json` и подключите `usb_device.hpp`. До вызова `SetUp()` приложение запускает SysTick и настраивает точные 48 МГц для USB. Сохраняйте источник USB и его частоту на время работы устройства. У OTG FS PA11 используется для D−, PA12 для D+, PA9 для контроля VBUS.

| API | Условия работы |
|---|---|
| `SetUp(descriptors)` | Проверяет дескрипторы, подготавливает EP0 и подключает устройство. Дескрипторы должны жить до `DeInit()`. |
| `IsConfigured()` | Возвращает true после выбора конфигурации хостом. |
| `Send(ep, data, size)` | Отправляет один IN-пакет до максимального размера endpoint. Размер 0 отправляет ZLP. |
| `Receive(ep, data, capacity)` | Подготавливает приём одного OUT-пакета. Буфер должен вмещать максимальный размер пакета endpoint. |
| `Process()` | Только G0. Вызывайте на каждой итерации основного цикла для завершения отложенных транзакций OUT и SETUP. |
| `OnConfigured(bool)`, `OnSent(ep)`, `OnReceived(ep, length)`, `OnTransferError(ep, in)` | Переопределите нужные уведомления. Они выполняются в IRQ или в `Process()` на G0. Сброс шины или смена конфигурации отменяет текущие операции. |
| `DeInit()` | Отключает устройство, останавливает обмен и освобождает регистрации IRQ и DMA. Вызывается из основного цикла. |

Буфер должен жить до уведомления о завершении или отмены операции. При запуске из основного цикла вызывающий код сериализует вызовы с IRQ USB и настроенных потоков DMA. Для этих IRQ используется одинаковый приоритет.

На G0 SysTick должен работать от частоты ядра. IRQ отмечает момент приёма OUT или SETUP и оставляет пакет в PMA. `Process()` читает его после интервала, требуемого errata. Вызывайте `SetUp()` и `DeInit()` вне обработчиков уведомлений. Для моделей с отдельным доменом питания USB приложение обеспечивает его готовность. [ES0547](https://www.st.com/resource/en/errata_sheet/dm00760231-.pdf#page=17) · [ES0548](https://www.st.com/resource/en/errata_sheet/dm00760234-stm32g0b1xbxcxe-device-errata-stmicroelectronics.pdf#page=22) · [ES0549](https://www.st.com/resource/en/errata_sheet/es0549-stm32g0c1xcxe-device-errata-stmicroelectronics.pdf#page=22)

### Пример перечисления

В [примере выше](#enumeration-example) подставьте свои VID и PID через `APP_USB_VID` и `APP_USB_PID`. Интерфейс использует только EP0.

### DMA на OTG FS

Потоки TX и RX передаются конструктору `USB_Device usb(DMA2_Stream6_BASE, DMA2_Stream7_BASE)`. Для пакетов на endpoints данных с адресом и длиной, кратными четырём байтам, драйвер использует DMA2. EP0 и остальные пакеты обрабатывает CPU. Буферы для DMA должны быть доступны DMA2. На F7 кешируемый RX-буфер должен занимать собственные кеш-линии. При выборе `System::CachePolicy::NonCacheable` оба буфера размещаются в доступной DMA некешируемой памяти.

Основа поддерживает одну конфигурацию, альтернативную настройку 0 и EP0 размером 64 байта. У PMA направления IN и OUT с одним номером endpoint используют общий тип переноса. Дескрипторы должны укладываться в аппаратную память пакетов.
