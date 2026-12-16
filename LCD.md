# LCD — STM32L0

*[English](#english) · [Русский](#русский)*

---

## English

[Controller](#1-segment-lcd) · [Memory](#2-display-memory) · [Digits and mask](#21-deriving-the-digit-table-and-mask-from-lcd1) · [Frame rate](#3-frame-timing) · [FCR](#4-lcd_fcr-settings) · [Example](#5-example) · [Interrupts](#6-interrupts) · [References](#references)

## 1. Segment LCD

On STM32L0 the LCD block is present on STM32L053, L063, L073 and L083. CMSIS uses the name `LCD` for the register pointer.

Add `"LCD"` to the `drivers` array in `project.json` and include `lcd.hpp`. The current base device map includes L053, L063 and L073. The L083 CMSIS selector works when the platform supplies it.

List the COM and SEG pins in `inline constexpr PIN lcd_signals[]` at file scope. Use `GPIOx_BASE` for constant initialization. Construct a [PinArray](GPIO.md#7-pinarrayn--a-parallel-bus) with one entry per line and pass it by reference to `LCD_Module<lcd_pins>`. For four COM and eight SEG lines, use `PinArray<12>`. The example below uses eight pins for two digits.

`PinArray` stores the bindings. The LCD driver calls `Pins.SetUpAll(PIN::TYPE::AF_PushPull, 1)` once. The application controls the backlight and needs no separate display object or GPIO setup for these lines.

Call `Display::SetUp<lcd_config>()` once from main after System and clock initialization. The driver checks the shared RTC/LCD clock, clears PWR ULP and configures each listed pin as AF1 push-pull at low speed. All pin lists refer to one controller. A second setup after success returns `InitError` before touching GPIO.

`SetUp()` enables backup domain writes (`PWR_CR_DBP`) before checking the clock, even if the selected oscillator is already running. **Write access stays enabled after successful setup.** If clock setup fails, the driver restores the previous access setting.

After writing LCD_FCR, the driver sets LCDEN and returns immediately. It does not poll FCRSR, ENS or RDY. Keep SysTick running for the startup timeouts of 1 s for backup domain access, 1 s for LSI and 5 s for LSE.

- `Clock::LSI` and `Clock::LSE` start the selected oscillator. A conflicting RTCSEL causes `InitError` without resetting the calendar or backup registers.
- `Clock::Existing` (default) requires a source already selected and ready. For divided HSE the application prepares the divider and clock. Keep the shared source running while displaying data.
- `InitOK` means the driver has set LCDEN. The internal VLCD converter may still be starting. Repeated setup, a missing clock or a clock setup timeout returns `InitError`. Invalid field codes fail at compile time. Use `external_vlcd` only with the corresponding board supply. `mux_seg` enables SEG remapping on category 5 parts.

The controller drives a passive glass. Each visible element is the intersection of one common line (COM) and one segment line (SEG). The glass wiring determines which bits draw a digit, a letter or an icon. Keep this table in the application.

## 2. Display memory

Each COM uses two 32-bit words. For COM `c` and SEG `s`, the bit is `1u << (s % 32)` in `LCD->RAM[2*c + s/32]`. For example, COM3/SEG4 is bit 4 of RAM[6]. Check the device, package, duty and multiplexing before selecting a pin. In 1/8 duty, four segment outputs become COM4…COM7.

Write every change for one frame, then request one update through UDR. LCD RAM is write-protected until UDR clears. The transfer to the visible buffer can take up to two frame periods. UDD reports completion. FCRSR is a separate flag for synchronizing the frame control register to LCDCLK.

### 2.1. Deriving the digit table and mask from LCD1

**Step 1. Read the pin labels.** LCD1 has four digit positions numbered from left to right. For example, `3A` is the top bar of the third position. A through G label the seven bars of a digit. P denotes a separate indicator in the diagrams below.

```text
     A
   ─────
 F │   │ B
   ──G──
 E │   │ C
   ─────  • P
     D
```

Pins 1 through 4 on the glass are labeled COM1 through COM4. The board connects them to **LCD_COM0 through LCD_COM3** on the STM32. The first entry in each SEG pin label therefore corresponds to COM0 in the code.

Pins 5 through 12 connect to LCD_SEG0 through LCD_SEG7. Read the two labels for the first digit in COM order.

- Pin 5, SEG0, controls A, F, E and P of the first position.
- Pin 6, SEG1, controls B, G, C and D of the first position.

The other three pairs follow the same pattern. Arranging the entries by COM gives all 32 intersections.

| LCD1 | STM32 | SEG0 | SEG1 | SEG2 | SEG3 | SEG4 | SEG5 | SEG6 | SEG7 |
|---|---|---|---|---|---|---|---|---|---|
| COM1 | COM0 · RAM[0] | 1A | 1B | 2A | 2B | 3A | 3B | 4A | 4B |
| COM2 | COM1 · RAM[2] | 1F | 1G | 2F | 2G | 3F | 3G | 4F | 4G |
| COM3 | COM2 · RAM[4] | 1E | 1C | 2E | 2C | 3E | 3C | 4E | 4C |
| COM4 | COM3 · RAM[6] | P₁ | 1D | P₂ | 2D | P₃ | 3D | P₄ | 4D |

The drawing shows decimal points and a colon. To draw digits, we only need to know which bits to preserve. The mask below leaves all four P positions unchanged.

**Step 2. Encode the digit 2.** Light A, B, G, E and D. The four bytes in `LCD_Digits[2]` correspond to the four STM32 COM lines. Only two bits of each byte are used. The first SEG line in the pair supplies **bit 0** (weight 1), the second supplies **bit 1** (weight 2). Bit 0 is on the right in binary, so for COM0 read the bits as B then A.

| COM | Bit 0 | Bit 1 | Lit for 2 | Byte |
|---|---|---|---|---|
| COM0 | A | B | A and B | `0b11` = 3 |
| COM1 | F | G | G | `0b10` = 2 |
| COM2 | E | C | E | `0b01` = 1 |
| COM3 | P | D | D | `0b10` = 2 |

This gives the row `{3, 2, 1, 2}` for `LCD_Digits[2]`. The example below uses hexadecimal for the same values. Repeat with the lit bars of each digit. Each column heading lists bit 1 first and bit 0 second.

| Digit | Lit bars | COM0 · BA | COM1 · GF | COM2 · CE | COM3 · DP |
|---|---|---|---|---|---|
| 0 | A B C D E F | `11` | `01` | `11` | `10` |
| 1 | B C         | `10` | `00` | `10` | `00` |
| 2 | A B D E G   | `11` | `10` | `01` | `10` |
| 3 | A B C D G   | `11` | `10` | `10` | `10` |
| 4 | B C F G     | `10` | `11` | `10` | `00` |
| 5 | A C D F G   | `01` | `11` | `10` | `10` |
| 6 | A C D E F G | `01` | `11` | `11` | `10` |
| 7 | A B C       | `11` | `00` | `10` | `00` |
| 8 | A B C D E F G | `11` | `11` | `11` | `10` |
| 9 | A B C D F G | `11` | `11` | `10` | `10` |

**Step 3. Decide which bits may change.** A one in the glyph lights a bar. A one in `masks` allows a write. Changing 8 to 1 must turn off A, D, E, F and G. The mask must therefore allow writes to all seven bars, including the ones that are off in the new digit.

```cpp
constexpr uint8_t masks[] = {
    0b11, // COM0: A + B
    0b11, // COM1: F + G
    0b11, // COM2: E + C
    0b10  // COM3: D
};
```

This gives `{3, 3, 3, 2}`. Bit 0 of COM3 controls P, so its mask bit is zero. Suppose COM3 contains `0b11` (D and P lit). Writing the digit 1 applies `0b00` through the mask `0b10`, leaving `0b01`. D goes dark and P stays lit. A mask of `0b11` would turn both off.

**Step 4. Select a position.** The first argument of `SetDigits` is the starting STM32 SEG number. Pass `0`, `2`, `4` or `6` from left to right. All pairs share the same wiring pattern, so they use the same glyph table and mask. The order of entries in `lcd_pins` has no effect on SEG numbering.

For example, configure SEG4 and SEG5 to use the third position. Calling `Display::SetDigits(4, LCD_Digits[2], masks)` shifts both the values and the masks left by four bits. The driver writes `0x30, 0x20, 0x10, 0x20` under masks `0x30, 0x30, 0x30, 0x20` in RAM[0], RAM[2], RAM[4] and RAM[6]. Bit 4 in RAM[6] retains the state of P₃. Call `Display::Update()` once after writing all positions.

For a different glass, start with its COM × SEG map and the board connections. Swapping the two SEG lines swaps the bit weights. Changing the COM connections changes the byte order.

## 3. Frame timing

The glass determines DUTY (number of COM lines) and BIAS (voltage levels). For example, a 1/4-duty, 1/3-bias glass uses four COMs. Use the actual LCDCLK frequency from the shared RTC/LCD source. The RTC calendar prescalers do not divide the LCD input.

```text
ck_ps   = LCDCLK / 2^PS
ck_div  = ck_ps / (16 + DIV)
f_frame = ck_div / COM_count
```

With a 32,768 Hz LSE, PS = 3 and DIV = 0 give 4096 Hz at ck_ps, 256 Hz at ck_div and **64 Hz** on four COMs. With a 1/8-duty glass the same settings give 32 Hz. For LSI, use its measured frequency to predict the actual refresh rate.

Start with the frequency range in the glass datasheet. ST gives roughly 30…100 Hz as a guide. Lower rates save power but may flicker. Verify both the active segments and the background at the expected temperature extremes. If the background is visible, check DUTY and BIAS before changing the voltage. When PS changes, check PON and the blink frequency again.

For example, with LSI measured at 37 kHz, PS = 3, DIV = 2 and four COMs give 37000 / (8 × 18 × 4) ≈ 64.24 Hz. A raw PS value of 50 overflows the four-bit field, leaving code 2 and setting reserved bits.

## 4. LCD_FCR settings

| Field | Code | Effect and selection |
|---|---|---|
| `PS` | 0…15 | Divides LCDCLK by 2^PS. Choose the coarse range first. Code 3 divides by 8. |
| `DIV` | 0…15 | Further divides by 16…31. Increase the code to lower the rate in small steps. |
| `CC` | 0…7 | Selects internal VLCD0…VLCD7. Match the MCU datasheet voltages to the glass rating. The board sets external VLCD. |
| `DEAD` | 0…7 | Holds COM and SEG at VSS for the selected number of phase periods. Reduces contrast at the same frame rate. Start at 0 and increase if contrast is excessive. |
| `PON` | 0…7 | High-drive pulse length in ck_ps ticks at phase transitions. With HD = 0, code 0 disables the pulse. Longer pulses help charge high-capacitance or resistive glass at a higher energy cost. |
| `HD` | 0 / 1 | Forces the low-resistance divider on when set. Try HD = 0 and tune PON first. With HD = 1, use PON = 1. |
| `BLINK` | 0…3 | 0 disables blinking, 1 selects COM0/SEG0, 2 selects SEG0 on all active COMs, 3 selects the whole display. Other icons need software control. |
| `BLINKF` | 0…7 | Blink frequency is ck_div / 2^(BLINKF + 3). At ck_div = 256 Hz, code 5 gives 1 Hz. |
| `SOFIE` | 0 / 1 | Interrupt at the start of a frame. Leave at 0 for ordinary display updates. Clear SOF by writing SOFC to LCD_CLR. |
| `UDDIE` | 0 / 1 | Interrupt when the display has received the new data. Clear UDD by writing UDDC to LCD_CLR. Leave at 0 when polling UDR. |

## 5. Example

STM32L073RB, AF1, four COMs. Adjust the pin list, bias, VLCD and masks for the actual glass. This example configures the first two positions on SEG0…1 and SEG2…3. One `Update()` displays both digits and the point P₁.

```cpp
#include "lcd.hpp"

inline constexpr PIN lcd_signals[] = {
    PIN(GPIOA_BASE, 8), PIN(GPIOA_BASE, 9), PIN(GPIOA_BASE, 10), PIN(GPIOB_BASE, 9),
    PIN(GPIOA_BASE, 1), PIN(GPIOA_BASE, 2), PIN(GPIOA_BASE, 3), PIN(GPIOA_BASE, 6)
};
inline constinit PinArray<8> lcd_pins(lcd_signals);

using Display = LCD_Module<lcd_pins>;
constexpr Display::Config lcd_config{
    .clock = Display::Clock::LSI,
    .duty = Display::Duty::Quarter,
    .bias = Display::Bias::Third,
    .ps = 3, .div = 2,
    .cc = 2, .dead = 3, .pon = 7
};
constexpr uint8_t LCD_Digits[10][4] = {
    // RAM0 RAM2 RAM4 RAM6
    {0x03, 0x01, 0x03, 0x02}, // 0
    {0x02, 0x00, 0x02, 0x00}, // 1
    {0x03, 0x02, 0x01, 0x02}, // 2
    {0x03, 0x02, 0x02, 0x02}, // 3
    {0x02, 0x03, 0x02, 0x00}, // 4
    {0x01, 0x03, 0x02, 0x02}, // 5
    {0x01, 0x03, 0x03, 0x02}, // 6
    {0x03, 0x00, 0x02, 0x00}, // 7
    {0x03, 0x03, 0x03, 0x02}, // 8
    {0x03, 0x03, 0x02, 0x02}  // 9
};
constexpr uint8_t masks[] = {0b11, 0b11, 0b11, 0b10};

int main()
{
    if (System::Init() != SysInitStatus::InitOK) return 1;
    if (Display::SetUp<lcd_config>() != SysInitStatus::InitOK) return 1;

    if (Display::SetDigits(0, LCD_Digits[1], masks) != SysStatus::OK) return 1;
    if (Display::SetDigits(2, LCD_Digits[2], masks) != SysStatus::OK) return 1;
    if (Display::SetSegment(3, 0, true) != SysStatus::OK) return 1;
    if (Display::Update() != SysStatus::OK) return 1;
    for (;;) {}
}
```

`SetDigits(first_seg, glyph, masks)` changes one digit. Both arrays have one byte per active COM. Bit b in masks[i] selects SEG(first_seg + b) on COMi. A selected zero in the glyph clears that pixel. A zero in the mask leaves the pixel untouched. A byte may span SEG31 and SEG32. Use the same function for letters or icons.

`SetSegment(com, seg, on)` changes one bit in LCD RAM. Use the zero-based STM32 COM and SEG numbers from the wiring table. On LCD1, P₁…P₄ use COM3 and SEG0, 2, 4 and 6 respectively. To turn off P₁ later, call `Display::SetSegment(3, 0, false)` followed by `Display::Update()`. The digit masks above preserve these points.

`SetDigits`, `SetSegment` and `Update` return `NotInit` before setup or `Busy` while UDR is set. Retry the busy operation from main. Invalid COM or SEG numbers, row counts or masks outside the display range return `Error` before any write. `OK` from `Update` confirms acceptance. Keep writes in one context.

## 6. Interrupts

At 64 Hz, SOF occurs every 15.625 ms even when the image is unchanged. For example, count 32 frames to toggle a specific icon twice per second in main. UDD signals the completion of a requested transfer. It is useful for scheduling the next image or waking the CPU in Sleep. **UDD cannot generate an interrupt in Stop without PCLK** (RM0367 §17.7.3).

For a reading refreshed every 500 ms, leave both interrupt enables at their default false values. To use interrupts, register an application handler for `LCD_IRQn` via [IRQ_Registry](IRQ_Registry.md) and enable the NVIC vector before enabling the sources. Acknowledge only the enabled events in LCD_CLR. Use a flag to notify main and keep display writes outside IRQ.

## References

- [STM32L0x3 · RM0367, §17](https://www.st.com/resource/en/reference_manual/rm0367-ultralowpower-stm32l0x3-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=386)
- [STM32L073RB · AF, VLCD, LSI](https://www.st.com/resource/en/datasheet/stm32l073rb.pdf)

---

## Русский

[Контроллер](#1-сегментный-жки) · [Память](#2-память-дисплея) · [Цифры и маска](#21-как-получить-таблицу-цифр-и-маску-по-схеме-lcd1) · [Частота](#3-частота-кадров) · [FCR](#4-настройки-lcd_fcr) · [Пример](#5-пример) · [Прерывания](#6-прерывания) · [Источники](#источники)

## 1. Сегментный ЖКИ

В STM32L0 блок LCD есть у STM32L053, L063, L073 и L083. В CMSIS имя `LCD` занято указателем на регистры.

Добавьте `"LCD"` в массив `drivers` в `project.json` и подключите `lcd.hpp`. В текущей карте базы есть L053, L063 и L073. Для L083 драйвер можно собрать с соответствующим заголовком CMSIS отдельно от базы.

Перечислите линии COM и SEG в массиве `inline constexpr PIN lcd_signals[]` вне функций. Для инициализации при компиляции используйте `GPIOx_BASE`. Создайте [PinArray](GPIO.md#7-pinarrayn--параллельная-шина) по числу линий и передайте его по ссылке в `LCD_Module<lcd_pins>`. Для четырёх COM и восьми SEG нужен `PinArray<12>`. В примере ниже для двух разрядов используются восемь выводов.

Привязки хранятся в `PinArray`. Драйвер LCD один раз вызывает `Pins.SetUpAll(PIN::TYPE::AF_PushPull, 1)`. Создавать объект дисплея и отдельно настраивать эти выводы в приложении не нужно. Подсветкой управляет приложение.

Вызовите `Display::SetUp<lcd_config>()` один раз из main после инициализации System и настройки тактирования. Драйвер проверяет общий источник RTC/LCD, сбрасывает ULP в PWR и настраивает каждый пин из массива в режиме AF1, push-pull, с низкой скоростью. Все списки пинов относятся к одному контроллеру. После успешной настройки повторный вызов вернёт `InitError` до изменения GPIO.

`SetUp()` разрешает запись в резервный домен (`PWR_CR_DBP`) до проверки тактирования, даже если выбранный генератор уже работает. **После успешной настройки доступ на запись остаётся открытым.** При ошибке настройки тактирования драйвер восстанавливает прежнее состояние защиты.

Сразу после записи LCD_FCR драйвер устанавливает LCDEN и возвращает управление без ожидания FCRSR, ENS и RDY. Для таймаутов нужен работающий SysTick. На открытие доступа к резервному домену и запуск LSI отводится по 1 с, на запуск LSE — 5 с.

- `Clock::LSI` и `Clock::LSE` запускают соответствующий генератор. При конфликте с уже выбранным RTCSEL возвращается `InitError`. Время и резервные регистры сохраняются.
- `Clock::Existing` (по умолчанию) требует уже выбранного и готового источника. Для HSE с делителем приложение заранее настраивает делитель и запускает HSE. Пока работает экран, общий источник должен оставаться включённым.
- `InitOK` означает, что драйвер установил LCDEN. Внутренний преобразователь VLCD в этот момент ещё может запускаться. Повторный запуск, отсутствие тактирования или таймаут при его настройке возвращают `InitError`. Неверные коды полей выявляются при компиляции. Выбирайте `external_vlcd` только при внешнем питании VLCD. Поле `mux_seg` разрешает переназначение SEG на МК категории 5.

Контроллер управляет пассивным стеклом. Каждый элемент находится на пересечении общей линии COM и сегментной линии SEG. Какие биты образуют цифру, букву или значок, определяет разводка стекла. Таблица символов хранится в приложении.

## 2. Память дисплея

На каждую COM приходится два 32-битных слова. Для COM `c` и SEG `s` используется бит `1u << (s % 32)` в `LCD->RAM[2*c + s/32]`. Например, COM3/SEG4 соответствует биту 4 в RAM[6]. Проверьте доступность линий по модели, корпусу, DUTY и мультиплексированию. В режиме 1/8 четыре выхода SEG используются для COM4…COM7.

Сначала внесите все изменения кадра, затем один раз установите UDR. До сброса UDR аппаратно заблокирована запись в память LCD. Перенос в отображаемый буфер может занять до двух периодов кадра. Флаг UDD сообщает о завершении переноса. Отдельный флаг FCRSR показывает, что настройки регистра FCR синхронизированы с тактом LCDCLK.

### 2.1. Как получить таблицу цифр и маску по схеме LCD1

**Шаг 1. Прочитайте подписи выводов.** У индикатора LCD1 четыре разряда. Цифра перед буквой обозначает номер разряда слева направо. Например, `3A` — верхняя черта третьего разряда. Буквы A…G соответствуют семи штрихам цифры. Буквой P ниже обозначен отдельный элемент индикации.

```text
     A
   ─────
 F │   │ B
   ──G──
 E │   │ C
   ─────  • P
     D
```

Выводы 1…4 индикатора подписаны COM1…COM4. На схеме они подключены к **LCD_COM0…LCD_COM3** микроконтроллера. Поэтому первая позиция в подписи каждого вывода SEG соответствует COM0 в коде.

Выводы 5…12 подключены к LCD_SEG0…LCD_SEG7. Прочитаем две подписи первого разряда сверху вниз по порядку COM.

- Вывод 5, SEG0, управляет A, F, E и P первого разряда.
- Вывод 6, SEG1, управляет B, G, C и D первого разряда.

Остальные три пары устроены так же. Если разнести подписи по строкам COM, получится карта всех 32 пересечений.

| LCD1 | STM32 | SEG0 | SEG1 | SEG2 | SEG3 | SEG4 | SEG5 | SEG6 | SEG7 |
|---|---|---|---|---|---|---|---|---|---|
| COM1 | COM0 · RAM[0] | 1A | 1B | 2A | 2B | 3A | 3B | 4A | 4B |
| COM2 | COM1 · RAM[2] | 1F | 1G | 2F | 2G | 3F | 3G | 4F | 4G |
| COM3 | COM2 · RAM[4] | 1E | 1C | 2E | 2C | 3E | 3C | 4E | 4C |
| COM4 | COM3 · RAM[6] | P₁ | 1D | P₂ | 2D | P₃ | 3D | P₄ | 4D |

На схеме видны точки и двоеточие. Для записи цифр достаточно знать, какие биты им отведены. Маска ниже оставляет все четыре позиции P без изменений.

**Шаг 2. Соберите строку для цифры 2.** Нужны штрихи A, B, G, E и D. В `LCD_Digits[2]` четыре байта, по одному на каждую COM микроконтроллера. В каждом байте используются два младших бита. Первая линия пары SEG даёт **бит 0** (вес 1), вторая — **бит 1** (вес 2). В двоичной записи бит 0 стоит справа, поэтому для COM0 слева читаем B, справа A.

| COM | Бит 0 | Бит 1 | Что включить для 2 | Байт |
|---|---|---|---|---|
| COM0 | A | B | A и B | `0b11` = 3 |
| COM1 | F | G | G | `0b10` = 2 |
| COM2 | E | C | E | `0b01` = 1 |
| COM3 | P | D | D | `0b10` = 2 |

Получаем строку `{3, 2, 1, 2}` для `LCD_Digits[2]`. В примере ниже те же значения записаны в шестнадцатеричном виде. Для остальных цифр меняется только набор включённых штрихов. В заголовках столбцов первым указан бит 1, вторым — бит 0.

| Цифра | Включённые штрихи | COM0 · BA | COM1 · GF | COM2 · CE | COM3 · DP |
|---|---|---|---|---|---|
| 0 | A B C D E F | `11` | `01` | `11` | `10` |
| 1 | B C         | `10` | `00` | `10` | `00` |
| 2 | A B D E G   | `11` | `10` | `01` | `10` |
| 3 | A B C D G   | `11` | `10` | `10` | `10` |
| 4 | B C F G     | `10` | `11` | `10` | `00` |
| 5 | A C D F G   | `01` | `11` | `10` | `10` |
| 6 | A C D E F G | `01` | `11` | `11` | `10` |
| 7 | A B C       | `11` | `00` | `10` | `00` |
| 8 | A B C D E F G | `11` | `11` | `11` | `10` |
| 9 | A B C D F G | `11` | `11` | `10` | `10` |

**Шаг 3. Определите, что разрешено менять.** В строке цифры единицы обозначают горящие штрихи. В `masks` единицы разрешают запись. Чтобы при смене 8 на 1 погасли A, D, E, F и G, маска должна разрешать запись во все семь штрихов, включая те, которые у единицы выключены.

```cpp
constexpr uint8_t masks[] = {
    0b11, // COM0: A + B
    0b11, // COM1: F + G
    0b11, // COM2: E + C
    0b10  // COM3: D
};
```

Так получается `{3, 3, 3, 2}`. На COM3 бит 0 отвечает за P, поэтому он равен нулю в маске. Например, если до вывода единицы на COM3 было `0b11` (D и P включены), запись `0b00` по маске `0b10` даст `0b01`. D погаснет, P останется включённым. При маске `0b11` погасли бы оба.

**Шаг 4. Выберите разряд.** Первый аргумент `SetDigits` — номер начальной линии SEG микроконтроллера. Для разрядов слева направо передавайте `0`, `2`, `4`, `6`. Каждая пара имеет одинаковую разводку, поэтому таблица и маска общие. Порядок элементов в `lcd_pins` на номера SEG не влияет.

Например, для третьего разряда нужны настроенные SEG4 и SEG5. Вызов `Display::SetDigits(4, LCD_Digits[2], masks)` сдвинет значения и маски на четыре бита. В RAM[0], RAM[2], RAM[4], RAM[6] под масками `0x30, 0x30, 0x30, 0x20` будут записаны `0x30, 0x20, 0x10, 0x20`. Бит 4 в RAM[6] сохранит состояние P₃. После записи всех разрядов вызовите `Display::Update()` один раз.

Для другого индикатора сначала составьте его карту COM × SEG по схеме платы. Если поменять местами две линии SEG, поменяются и веса штрихов. Если иначе подключены COM, изменится порядок байтов.

## 3. Частота кадров

DUTY (число линий COM) и BIAS (промежуточные уровни напряжения) выбирают по паспорту индикатора. Например, стекло с 1/4 duty и 1/3 bias использует четыре COM. Для расчёта нужна частота LCDCLK от общего источника RTC/LCD. Предделители календаря RTC на неё не влияют.

```text
ck_ps   = LCDCLK / 2^PS
ck_div  = ck_ps / (16 + DIV)
f_frame = ck_div / число_COM
```

При LSE 32 768 Гц, PS = 3 и DIV = 0 получаем ck_ps = 4096 Гц, ck_div = 256 Гц и **64 Гц** на четырёх COM. При 1/8 duty те же настройки дадут 32 Гц. Для LSI подставьте измеренную частоту генератора.

Ориентируйтесь на диапазон частот в паспорте стекла. ST указывает примерный диапазон 30…100 Гц. Низкая частота экономит ток, но может появиться мерцание. Проверьте активные и погашенные сегменты при крайних рабочих температурах. Если виден фон, сначала проверьте DUTY и BIAS, затем напряжение. При изменении PS проверьте длительность PON и частоту мигания.

Например, при измеренной частоте LSI 37 кГц, PS = 3, DIV = 2 и четырёх COM получится 37000 / (8 × 18 × 4) ≈ 64,24 Гц. Запись `50 << LCD_FCR_PS_Pos` выходит за границы четырёхбитного поля. В PS попадает код 2, а старшие биты попадают в зарезервированную область.

## 4. Настройки LCD_FCR

| Поле | Код | Действие и выбор |
|---|---|---|
| `PS` | 0…15 | Делит LCDCLK на 2 в степени PS. Сначала подберите порядок частоты. Например, код 3 даёт деление на 8. |
| `DIV` | 0…15 | Делит результат ещё на 16…31. Увеличение кода на единицу снижает частоту. |
| `CC` | 0…7 | Уровень внутреннего преобразователя VLCD0…VLCD7. Сверьте напряжение с таблицей в даташите МК и допустимым напряжением индикатора. При внешнем VLCD напряжение задаёт плата. |
| `DEAD` | 0…7 | Длительность паузы в периодах фазы. Во время паузы COM и SEG находятся на VSS. Это снижает контраст без изменения частоты кадров. Начинайте с 0, увеличивайте при избыточном контрасте. |
| `PON` | 0…7 | Длительность усиленной зарядки при переключении фазы в тактах ck_ps. При HD = 0 код 0 отключает импульс. Более длинный импульс помогает при большой ёмкости или сопротивлении стекла и увеличивает расход энергии. |
| `HD` | 0 / 1 | Постоянно подключает низкоомный делитель при 1. Сначала попробуйте HD = 0 и подберите PON. Для HD = 1 требуется PON = 1. |
| `BLINK` | 0…3 | 0 выключает мигание, 1 выбирает пиксель COM0/SEG0, 2 выбирает SEG0 на всех активных COM, 3 выбирает весь экран. Произвольный значок аппаратно выбрать нельзя. |
| `BLINKF` | 0…7 | Частота мигания равна ck_div / 2^(BLINKF + 3). При ck_div = 256 Гц и коде 5 получится 1 Гц. |
| `SOFIE` | 0 / 1 | Прерывание в начале кадра. Для обычного вывода оставьте 0. Флаг SOF сбрасывается записью SOFC в LCD_CLR. |
| `UDDIE` | 0 / 1 | Прерывание после переноса данных в отображаемый буфер. Флаг UDD сбрасывается записью UDDC в LCD_CLR. При опросе UDR оставьте 0. |

## 5. Пример

STM32L073RB, AF1, четыре COM. Проверьте пины, BIAS, VLCD и маски для своего стекла. В примере настроены два первых разряда на SEG0…1 и SEG2…3. Один вызов `Update()` выводит обе цифры и точку P₁.

```cpp
#include "lcd.hpp"

inline constexpr PIN lcd_signals[] = {
    PIN(GPIOA_BASE, 8), PIN(GPIOA_BASE, 9), PIN(GPIOA_BASE, 10), PIN(GPIOB_BASE, 9),
    PIN(GPIOA_BASE, 1), PIN(GPIOA_BASE, 2), PIN(GPIOA_BASE, 3), PIN(GPIOA_BASE, 6)
};
inline constinit PinArray<8> lcd_pins(lcd_signals);

using Display = LCD_Module<lcd_pins>;
constexpr Display::Config lcd_config{
    .clock = Display::Clock::LSI,
    .duty = Display::Duty::Quarter,
    .bias = Display::Bias::Third,
    .ps = 3, .div = 2,
    .cc = 2, .dead = 3, .pon = 7
};
constexpr uint8_t LCD_Digits[10][4] = {
    // RAM0 RAM2 RAM4 RAM6
    {0x03, 0x01, 0x03, 0x02}, // 0
    {0x02, 0x00, 0x02, 0x00}, // 1
    {0x03, 0x02, 0x01, 0x02}, // 2
    {0x03, 0x02, 0x02, 0x02}, // 3
    {0x02, 0x03, 0x02, 0x00}, // 4
    {0x01, 0x03, 0x02, 0x02}, // 5
    {0x01, 0x03, 0x03, 0x02}, // 6
    {0x03, 0x00, 0x02, 0x00}, // 7
    {0x03, 0x03, 0x03, 0x02}, // 8
    {0x03, 0x03, 0x02, 0x02}  // 9
};
constexpr uint8_t masks[] = {0b11, 0b11, 0b11, 0b10};

int main()
{
    if (System::Init() != SysInitStatus::InitOK) return 1;
    if (Display::SetUp<lcd_config>() != SysInitStatus::InitOK) return 1;

    if (Display::SetDigits(0, LCD_Digits[1], masks) != SysStatus::OK) return 1;
    if (Display::SetDigits(2, LCD_Digits[2], masks) != SysStatus::OK) return 1;
    if (Display::SetSegment(3, 0, true) != SysStatus::OK) return 1;
    if (Display::Update() != SysStatus::OK) return 1;
    for (;;) {}
}
```

`SetDigits(first_seg, glyph, masks)` меняет один разряд. В обоих массивах по одному байту на каждую активную COM. Бит b в masks[i] выбирает SEG(first_seg + b) на COMi. Ноль в выбранном бите символа гасит сегмент. Ноль в маске сохраняет его состояние. Разряд может пересекать границу SEG31 и SEG32. Так же можно выводить буквы и значки.

`SetSegment(com, seg, on)` меняет один бит в LCD RAM. Используйте номера COM и SEG микроконтроллера из таблицы разводки, начиная с нуля. На LCD1 позиции P₁…P₄ находятся на COM3 и линиях SEG0, 2, 4 и 6 соответственно. Чтобы потом погасить P₁, вызовите `Display::SetSegment(3, 0, false)`, затем `Display::Update()`. Маски цифр из примера сохраняют состояние точек.

`SetDigits`, `SetSegment` и `Update` возвращают `NotInit` до настройки и `Busy`, пока установлен UDR. При занятости повторите операцию в основном цикле. При неверном номере COM или SEG, несовпадении числа строк или выходе маски за границы дисплея драйвер вернёт `Error` до записи в память. `OK` у `Update` подтверждает приём запроса. Записывайте данные из одного контекста.

## 6. Прерывания

При 64 Гц SOF возникает каждые 15,625 мс даже при неизменном изображении. Можно отсчитывать 32 кадра и по флагу в основном цикле дважды в секунду переключать отдельный значок. UDD сообщает о завершении запрошенного переноса данных. По нему можно подготовить следующий кадр или разбудить ядро в Sleep. **В режиме Stop без PCLK прерывание UDD не возникает** (RM0367, §17.7.3).

Для обновления показаний каждые 500 мс оставьте оба разрешения прерываний выключенными по умолчанию. Если прерывания нужны, зарегистрируйте обработчик приложения для `LCD_IRQn` через [IRQ_Registry](IRQ_Registry.md) и включите вектор в NVIC до включения источников. В обработчике подтверждайте только разрешённые события через LCD_CLR. Передайте флаг в основной цикл и там меняйте изображение.

## Источники

- [STM32L0x3 · RM0367, §17](https://www.st.com/resource/en/reference_manual/rm0367-ultralowpower-stm32l0x3-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=386)
- [STM32L073RB · AF, VLCD, LSI](https://www.st.com/resource/en/datasheet/stm32l073rb.pdf)
