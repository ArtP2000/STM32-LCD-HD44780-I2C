Language: [English](README.md) | **Русский**

# Библиотека STM32 HD44780 I2C для libopencm3

Порт [исходной библиотеки Никиты Булаева](https://github.com/firebull/STM32-LCD-HD44780-I2C) для дисплеев HD44780 с расширителем PCF8574 или PCF8574A.

## Подключение к проекту

1. Добавьте `Src/lcd_hd44780_i2c.c` в сборку проекта, а `Inc` — в пути поиска заголовочных файлов.
2. Укажите семейство STM32 и подключите соответствующую библиотеку libopencm3.
3. Настройте и включите периферию I2C в стандартном режиме (100 кГц).
4. Предоставьте функцию, возвращающую непрерывно увеличивающийся миллисекундный счётчик типа `uint32_t`. Счётчик должен продолжать работать во время вызовов библиотеки. Подойдёт имеющийся в приложении счётчик SysTick.
5. Вызовите `lcdInit(i2c, address, lines, columns, millis)` и проверьте результат.

Поддерживаются контроллеры STM32 I2C первого и второго поколений. Передача синхронная, тайм-аут одной транзакции составляет 20 мс. При совместном использовании I2C другими устройствами обеспечьте последовательный доступ к шине. Настройкой периферии, прерываний и источника времени управляет приложение.

## Подключение дисплея

Используется исходная разводка расширителя PCF8574 — P0=RS, P1=RW, P2=E, P3=подсветка, P4–P7=D4–D7. Подключите SCL и SDA к выбранному интерфейсу I2C STM32, а также объедините GND.

PCF8574 работает на частоте 100 кГц. Используйте выводы в режиме открытого стока и внешние подтягивающие резисторы с учётом напряжений питания и ёмкости шины. На многих модулях подтяжки уже установлены. Электрические характеристики указаны в [даташите PCF8574](https://www.nxp.com/docs/en/data-sheet/PCF8574_PCF8574A.pdf).

Распространённые семибитные адреса — `0x27` и `0x3F`. Адрес зависит от модификации расширителя и состояния адресных выводов. Передавать его нужно без сдвига влево.

## Пример для STM32F103C8 (Blue Pill)

Используется внешний кварц 8 МГц, I2C1 на PB6 (SCL) и PB7 (SDA), дисплей 1602 с адресом 0x27. Источником миллисекунд служит SysTick с частотой 1 кГц. Для дисплея 2004 укажите `lcdInit(I2C1, 0x27, 4, 20, millis)`.

```c
#include <stdint.h>
#include <libopencm3/cm3/systick.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/i2c.h>
#include "lcd_hd44780_i2c.h"

static volatile uint32_t system_millis;

void sys_tick_handler(void)
{
    ++system_millis;
}

static uint32_t millis(void)
{
    return system_millis;
}

static void i2c_setup(void)
{
    rcc_periph_clock_enable(RCC_GPIOB);
    rcc_periph_clock_enable(RCC_AFIO);
    rcc_periph_clock_enable(RCC_I2C1);
    rcc_periph_reset_pulse(RST_I2C1);

    gpio_set(GPIOB, GPIO6 | GPIO7);
    gpio_set_mode(GPIOB, GPIO_MODE_OUTPUT_50_MHZ,
                  GPIO_CNF_OUTPUT_ALTFN_OPENDRAIN, GPIO6 | GPIO7);

    i2c_peripheral_disable(I2C1);
    i2c_set_speed(I2C1, i2c_speed_sm_100k, rcc_apb1_frequency / 1000000U);
    i2c_set_own_7bit_slave_address(I2C1, 0x00);
    i2c_peripheral_enable(I2C1);
}

int main(void)
{
    rcc_clock_setup_pll(&rcc_hse_configs[RCC_CLOCK_HSE8_72MHZ]);

    systick_set_frequency(1000, rcc_ahb_frequency);
    systick_clear();
    systick_interrupt_enable();
    systick_counter_enable();

    i2c_setup();

    if (lcdInit(I2C1, 0x27, 2, 16, millis)) {
        lcdPrintStr((const uint8_t *)"Hello,", 6);
        lcdSetCursorPosition(0, 1);
        lcdPrintStr((const uint8_t *)"World!", 6);
    }

    for (;;) {
    }
}
```

У STM32F103 возможна блокировка флага BUSY из-за особенностей аналогового фильтра I2C. При её появлении примените в коде настройки I2C последовательность GPIO/SWRST из [ES096, раздел 2.8.7](https://www.st.com/resource/en/errata_sheet/CD00190234-.pdf).

## Интерфейс библиотеки

| Функция | Назначение |
| --- | --- |
| `lcdInit(i2c, address, lines, columns, millis)` | Инициализация. Периферия libopencm3 (например `I2C1`), семибитный адрес, число строк, число столбцов, функция счётчика миллисекунд. |
| `lcdSetCursorPosition(column, line)` | Позиция курсора. Нумерация столбцов и строк начинается с нуля. |
| `lcdPrintStr(data, length)` | Вывести заданное количество кодов символов дисплея. |
| `lcdPrintChar(data)` | Вывести один код символа. |
| `lcdLoadCustomChar(cell, charMap)` | Загрузить пользовательский символ 5×8 в ячейку CGRAM 0–7. |
| `lcdDisplayClear()`, `lcdCursorHome()` | Очистка экрана и возврат курсора в начало. |
| `lcdDisplayOn()`, `lcdDisplayOff()` | Управление дисплеем. |
| `lcdBacklightOn()`, `lcdBacklightOff()` | Управление подсветкой. |
| `lcdCursorOn()`, `lcdCursorOff()`, `lcdBlinkOn()`, `lcdBlinkOff()` | Управление видимостью и миганием курсора. |
| `lcdCursorDirToLeft()`, `lcdCursorDirToRight()` | Направление перемещения курсора. |
| `lcdAutoscrollOn()`, `lcdAutoscrollOff()` | Сдвиг дисплея при записи символа. |
| `lcdCommand(command, action)` | Отправка команды через исходный интерфейс перечислений. |

Функции возвращают `true` при успехе и `false` при некорректных аргументах или ошибке I2C. После сбоя передачи повторно вызовите `lcdInit()`. Если шина заблокирована аппаратно, сначала восстановите её в приложении.

Функции вывода принимают коды символов контроллера дисплея. В CGRAM одновременно помещаются восемь пользовательских символов. После загрузки символа нужно установить позицию курсора вызовом `lcdSetCursorPosition()`, затем передать номер ячейки в `lcdPrintChar()`.

Библиотека хранит параметры одного инициализированного дисплея. Поддерживаются размеры одного контроллера HD44780 — до 40 столбцов для одной или двух строк, до 20 столбцов для трёх или четырёх строк.
