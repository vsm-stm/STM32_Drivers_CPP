# LCD — STM32L0

*[English](#english) · [Русский](#русский)*

---

## English

[Controller](#1-segment-lcd) · [Memory](#2-display-memory) · [Frame rate](#3-frame-timing) · [FCR](#4-lcd_fcr-settings) · [Example](#5-example) · [Interrupts](#6-interrupts) · [References](#references)

## 1. Segment LCD

On STM32L0 the LCD block is present on STM32L053, L063, L073 and L083. CMSIS uses the name `LCD` for the register pointer.

Add `"LCD"` to the `drivers` array in `project.json` and include `lcd.hpp`. The current base device map includes L053, L063 and L073. The L083 CMSIS selector works when the platform supplies it.

Declare the COM and SEG pins in an `inline constinit PIN lcd_pins[]` array at file scope. Bind it by reference with `using Display = LCD_Module<lcd_pins>;`. The driver uses the array directly. No display object is needed. The application selects the pins for its board and controls the backlight.

Call `Display::SetUp<lcd_config>()` once from main after System and clock initialization. The driver checks the shared RTC/LCD clock, clears PWR ULP and configures each listed pin as AF1 push-pull at low speed. All pin lists refer to one controller. A second setup after success returns `InitError` before touching GPIO.

The driver enables LCD and waits for FCR synchronization, ENS and, for internal VLCD, RDY. A running SysTick is required. The LSE startup timeout is 5 s, the other waits allow 1 s each.

- `Clock::LSI` and `Clock::LSE` start the selected oscillator. A conflicting RTCSEL causes `InitError` without resetting the calendar or backup registers.
- `Clock::Existing` (default) requires a source already selected and ready. For divided HSE the application prepares the divider and clock. Keep the shared source running while displaying data.
- `InitOK` means the controller is enabled. Repeated setup, missing clock or hardware timeout returns `InitError`. Invalid field codes fail at compile time. Use `external_vlcd` only with the corresponding board supply. `mux_seg` enables SEG remapping on category 5 parts.

The controller drives a passive glass. Each visible element is the intersection of one common line (COM) and one segment line (SEG). The glass wiring determines which bits draw a digit, a letter or an icon. Keep this table in the application.

## 2. Display memory

Each COM uses two 32-bit words. For COM `c` and SEG `s`, the bit is `1u << (s % 32)` in `LCD->RAM[2*c + s/32]`. For example, COM3/SEG4 is bit 4 of RAM[6]. Check the device, package, duty and multiplexing before selecting a pin. In 1/8 duty, four segment outputs become COM4…COM7.

Write every change for one frame, then request one update through UDR. LCD RAM is write-protected until UDR clears. The transfer to the visible buffer can take up to two frame periods. UDD reports completion. FCRSR is a separate flag for synchronizing the frame control register to LCDCLK.

For a glass using two SEG lines per digit and four COMs, the digit 2 in the example below uses row values `{3, 2, 1, 2}`. At SEG4 the bits in RAM[0], RAM[2], RAM[4] and RAM[6] are `0x30`, `0x20`, `0x10` and `0x20`. Only bit 5 of RAM[6] belongs to this digit. Bit 4 can control an independent icon.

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

STM32L073RB, AF1, four COMs. Adjust the pin list, bias, VLCD and masks for the actual glass. The two digits use SEG0…1 and SEG2…3. One `Update()` publishes both.

```cpp
#include "lcd.hpp"

inline constinit PIN lcd_pins[] = {
    PIN(GPIOA_BASE, 8), PIN(GPIOA_BASE, 9), PIN(GPIOA_BASE, 10), PIN(GPIOB_BASE, 9),
    PIN(GPIOA_BASE, 1), PIN(GPIOA_BASE, 2), PIN(GPIOA_BASE, 3), PIN(GPIOA_BASE, 6)
};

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
constexpr uint8_t masks[] = {3, 3, 3, 2};

int main()
{
    if (System::Init() != SysInitStatus::InitOK) return 1;
    if (Display::SetUp<lcd_config>() != SysInitStatus::InitOK) return 1;

    if (Display::SetDigits(0, LCD_Digits[1], masks) != SysStatus::OK) return 1;
    if (Display::SetDigits(2, LCD_Digits[2], masks) != SysStatus::OK) return 1;
    if (Display::Update() != SysStatus::OK) return 1;
    for (;;) {}
}
```

`SetDigits(first_seg, glyph, masks)` changes one digit. Both arrays have one byte per active COM. Bit b in masks[i] selects SEG(first_seg + b) on COMi. A selected zero in the glyph clears that pixel. A zero in the mask leaves the pixel untouched. A byte may span SEG31 and SEG32. Use the same function for letters or icons.

Both methods return `NotInit` before setup or `Busy` while UDR is set. Retry a busy update from main. `SetDigits` returns `Error` if the row count or selected segment is out of range, before writing any row. `OK` from `Update` confirms acceptance. Keep writes in one context.

## 6. Interrupts

At 64 Hz, SOF occurs every 15.625 ms even when the image is unchanged. For example, count 32 frames to toggle a specific icon twice per second in main. UDD signals the completion of a requested transfer. It is useful for scheduling the next image or waking the CPU in Sleep. **UDD cannot generate an interrupt in Stop without PCLK** (RM0367 §17.7.3).

For a reading refreshed every 500 ms, leave both interrupt enables at their default false values. To use interrupts, register an application handler for `LCD_IRQn` via [IRQ_Registry](IRQ_Registry.md) and enable the NVIC vector before enabling the sources. Acknowledge only the enabled events in LCD_CLR. Use a flag to notify main and keep display writes outside IRQ.

## References

- [STM32L0x3 · RM0367, §17](https://www.st.com/resource/en/reference_manual/rm0367-ultralowpower-stm32l0x3-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=386)
- [STM32L073RB · AF, VLCD, LSI](https://www.st.com/resource/en/datasheet/stm32l073rb.pdf)

---

## Русский

[Контроллер](#1-сегментный-жки) · [Память](#2-память-дисплея) · [Частота](#3-частота-кадров) · [FCR](#4-настройки-lcd_fcr) · [Пример](#5-пример) · [Прерывания](#6-прерывания) · [Источники](#источники)

## 1. Сегментный ЖКИ

В STM32L0 блок LCD есть у STM32L053, L063, L073 и L083. В CMSIS имя `LCD` занято указателем на регистры.

Добавьте `"LCD"` в массив `drivers` в `project.json` и подключите `lcd.hpp`. В текущей карте базы есть L053, L063 и L073. Для L083 драйвер можно собрать с соответствующим заголовком CMSIS отдельно от базы.

Объявите массив линий COM и SEG `inline constinit PIN lcd_pins[]` вне функций. Привяжите его по ссылке через `using Display = LCD_Module<lcd_pins>;`. Драйвер работает с исходным массивом без копирования. Создавать объект дисплея не нужно. Приложение выбирает пины по схеме платы и управляет подсветкой.

Вызовите `Display::SetUp<lcd_config>()` один раз из main после инициализации System и настройки тактирования. Драйвер проверяет общий источник RTC/LCD, сбрасывает ULP в PWR и настраивает каждый пин из массива в режиме AF1, push-pull, с низкой скоростью. Все списки пинов относятся к одному контроллеру. После успешной настройки повторный вызов вернёт `InitError` до изменения GPIO.

Драйвер включает LCD и ждёт синхронизации FCR, установки ENS и готовности RDY при внутреннем VLCD. Для ожиданий нужен работающий SysTick. Запуск LSE ограничен 5 с, каждое другое ожидание — 1 с.

- `Clock::LSI` и `Clock::LSE` запускают соответствующий генератор. При конфликте с уже выбранным RTCSEL возвращается `InitError`. Время и резервные регистры сохраняются.
- `Clock::Existing` (по умолчанию) требует уже выбранного и готового источника. Для HSE с делителем приложение заранее настраивает делитель и запускает HSE. Пока работает экран, общий источник должен оставаться включённым.
- `InitOK` означает, что контроллер включён. Повторный запуск, отсутствие тактирования или таймаут возвращают `InitError`. Неверные коды полей выявляются при компиляции. Выбирайте `external_vlcd` только при внешнем питании VLCD. Поле `mux_seg` разрешает переназначение SEG на МК категории 5.

Контроллер управляет пассивным стеклом. Каждый элемент находится на пересечении общей линии COM и сегментной линии SEG. Какие биты образуют цифру, букву или значок, определяет разводка стекла. Таблица символов хранится в приложении.

## 2. Память дисплея

На каждую COM приходится два 32-битных слова. Для COM `c` и SEG `s` используется бит `1u << (s % 32)` в `LCD->RAM[2*c + s/32]`. Например, COM3/SEG4 соответствует биту 4 в RAM[6]. Проверьте доступность линий по модели, корпусу, DUTY и мультиплексированию. В режиме 1/8 четыре выхода SEG используются для COM4…COM7.

Сначала внесите все изменения кадра, затем один раз установите UDR. До сброса UDR аппаратно заблокирована запись в память LCD. Перенос в отображаемый буфер может занять до двух периодов кадра. Флаг UDD сообщает о завершении переноса. Отдельный флаг FCRSR показывает, что настройки регистра FCR синхронизированы с тактом LCDCLK.

Если разряд занимает две линии SEG и четыре COM, цифра 2 из примера ниже кодируется строкой `{3, 2, 1, 2}`. Начиная с SEG4, получаем `0x30`, `0x20`, `0x10` и `0x20` в RAM[0], RAM[2], RAM[4] и RAM[6]. В RAM[6] разряду принадлежит только бит 5. Бит 4 может управлять отдельным значком.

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

STM32L073RB, AF1, четыре COM. Проверьте пины, BIAS, VLCD и маски для своего стекла. Первый разряд использует SEG0…1, второй — SEG2…3. Один вызов `Update()` выводит оба разряда одновременно.

```cpp
#include "lcd.hpp"

inline constinit PIN lcd_pins[] = {
    PIN(GPIOA_BASE, 8), PIN(GPIOA_BASE, 9), PIN(GPIOA_BASE, 10), PIN(GPIOB_BASE, 9),
    PIN(GPIOA_BASE, 1), PIN(GPIOA_BASE, 2), PIN(GPIOA_BASE, 3), PIN(GPIOA_BASE, 6)
};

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
constexpr uint8_t masks[] = {3, 3, 3, 2};

int main()
{
    if (System::Init() != SysInitStatus::InitOK) return 1;
    if (Display::SetUp<lcd_config>() != SysInitStatus::InitOK) return 1;

    if (Display::SetDigits(0, LCD_Digits[1], masks) != SysStatus::OK) return 1;
    if (Display::SetDigits(2, LCD_Digits[2], masks) != SysStatus::OK) return 1;
    if (Display::Update() != SysStatus::OK) return 1;
    for (;;) {}
}
```

`SetDigits(first_seg, glyph, masks)` меняет один разряд. В обоих массивах по одному байту на каждую активную COM. Бит b в masks[i] выбирает SEG(first_seg + b) на COMi. Ноль в выбранном бите символа гасит сегмент. Ноль в маске сохраняет его состояние. Разряд может пересекать границу SEG31 и SEG32. Так же можно выводить буквы и значки.

Оба метода возвращают `NotInit` до настройки и `Busy`, пока установлен UDR. При занятости повторите попытку в основном цикле. Если число строк не совпало с числом COM или маска выходит за пределы SEG, `SetDigits` вернёт `Error` до записи первой строки. `OK` у `Update` подтверждает приём запроса. Записывайте данные из одного контекста.

## 6. Прерывания

При 64 Гц SOF возникает каждые 15,625 мс даже при неизменном изображении. Можно отсчитывать 32 кадра и по флагу в основном цикле дважды в секунду переключать отдельный значок. UDD сообщает о завершении запрошенного переноса данных. По нему можно подготовить следующий кадр или разбудить ядро в Sleep. **В режиме Stop без PCLK прерывание UDD не возникает** (RM0367, §17.7.3).

Для обновления показаний каждые 500 мс оставьте оба разрешения прерываний выключенными по умолчанию. Если прерывания нужны, зарегистрируйте обработчик приложения для `LCD_IRQn` через [IRQ_Registry](IRQ_Registry.md) и включите вектор в NVIC до включения источников. В обработчике подтверждайте только разрешённые события через LCD_CLR. Передайте флаг в основной цикл и там меняйте изображение.

## Источники

- [STM32L0x3 · RM0367, §17](https://www.st.com/resource/en/reference_manual/rm0367-ultralowpower-stm32l0x3-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=386)
- [STM32L073RB · AF, VLCD, LSI](https://www.st.com/resource/en/datasheet/stm32l073rb.pdf)
