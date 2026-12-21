Language: **English** | [Русский](README.RU.md)

# STM32 HD44780 I2C library for libopencm3

A libopencm3 port of [Nikita Bulaev's original library](https://github.com/firebull/STM32-LCD-HD44780-I2C) for HD44780-based displays with a PCF8574 or PCF8574A backpack.

## Integration

1. Add `Src/lcd_hd44780_i2c.c` to your build and `Inc` to the include search paths.
2. Select your STM32 family for libopencm3 and link its library.
3. Configure and enable an I2C peripheral in standard mode (100 kHz).
4. Provide a function that returns a continuously advancing `uint32_t` millisecond counter. It must keep advancing during library calls. An existing SysTick millisecond counter is suitable.
5. Call `lcdInit(i2c, address, lines, columns, millis)` and check the returned value.

The driver supports STM32 I2C v1 and v2 peripherals, using blocking writes with a 20 ms transaction timeout. Calls must be serialized if other code uses the same bus. The application owns peripheral initialization, interrupt configuration and the timing source.

## Connection

The library uses the original backpack mapping: P0=RS, P1=RW, P2=E, P3=backlight, P4–P7=D4–D7. Connect SCL and SDA to the I2C peripheral selected in your application, and use a common GND.

The PCF8574 supports standard-mode I2C at 100 kHz. Use open-drain pins and external pull-up resistors appropriate for the supply levels and bus capacitance (many backpacks already have pull-ups). Check the electrical limits of both the STM32 and expander. See the [PCF8574 datasheet](https://www.nxp.com/docs/en/data-sheet/PCF8574_PCF8574A.pdf).

The common unshifted 7-bit addresses are `0x27` and `0x3F`. The actual address depends on the expander variant and its address pins.

## Example for STM32F103C8 (Blue Pill)

This example assumes an 8 MHz HSE crystal, I2C1 on PB6 (SCL) and PB7 (SDA), and a 16x2 display at address 0x27. It uses SysTick at 1 kHz as the application's millisecond counter. For a 20x4 display, use `lcdInit(I2C1, 0x27, 4, 20, millis)`.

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

For STM32F103, ST documents a possible analog-filter BUSY lock in I2C. If it occurs, apply the GPIO/SWRST workaround in [ES096, section 2.8.7](https://www.st.com/resource/en/errata_sheet/CD00190234-.pdf) in the application's I2C initialization.

## API

| Function | Description |
| --- | --- |
| `lcdInit(i2c, address, lines, columns, millis)` | Initialize a display. Supply the libopencm3 peripheral constant such as `I2C1`, the unshifted address, dimensions and millisecond callback. |
| `lcdSetCursorPosition(column, line)` | Move the cursor to a zero-based column and line. |
| `lcdPrintStr(data, length)` | Write exactly `length` LCD character codes. |
| `lcdPrintChar(data)` | Write one LCD character code. |
| `lcdLoadCustomChar(cell, charMap)` | Load an 8-row, 5-pixel-wide custom character into CGRAM slot 0–7. |
| `lcdDisplayClear()`, `lcdCursorHome()` | Clear the screen or move the cursor home. |
| `lcdDisplayOn()`, `lcdDisplayOff()` | Control the display. |
| `lcdBacklightOn()`, `lcdBacklightOff()` | Control the backlight. |
| `lcdCursorOn()`, `lcdCursorOff()`, `lcdBlinkOn()`, `lcdBlinkOff()` | Control cursor visibility and blinking. |
| `lcdCursorDirToLeft()`, `lcdCursorDirToRight()` | Set the cursor increment direction. |
| `lcdAutoscrollOn()`, `lcdAutoscrollOff()` | Configure display shifting on character writes. |
| `lcdCommand(command, action)` | Send a command using the original enumeration interface. |

The functions return `true` on success and `false` on invalid arguments or I2C failure. After a failed I2C transfer, call `lcdInit()` again before sending more data. If a hardware fault prevents recovery, recover the I2C bus in the application first.

The character-writing functions accept the display's character codes. The controller's CGRAM can hold eight custom characters simultaneously. After loading a character, select a screen position with `lcdSetCursorPosition()` before printing its slot number using `lcdPrintChar()`.

The driver stores the parameters of one initialized display. Use the supported dimensions of a single HD44780 controller, up to 40 columns for one or two lines and up to 20 columns for three or four lines.
