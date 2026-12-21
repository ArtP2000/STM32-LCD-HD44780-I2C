# STM32 LCD HD44780 I2C library for libopencm3

This is a libopencm3 port of [STM32-LCD-HD44780-I2C](https://github.com/firebull/STM32-LCD-HD44780-I2C) by Nikita Bulaev. The library controls LCD modules based on the HD44780 controller and a PCF8574 or PCF8574A I2C expander.

## Features

- C99, using the STM32 libopencm3 I2C API.
- Synchronous I2C writes at 100 kHz, with timeouts and NACK detection.
- The application provides the configured I2C peripheral and a millisecond counter. GPIO, clock and timer configuration remain under application control.
- STM32 I2C v1 and v2 peripherals.
- Display, backlight, cursor, scrolling and custom CGRAM character functions from the original library.

## Usage

Add `Src/lcd_hd44780_i2c.c` to your project, add `Inc` to its include search paths, and link against libopencm3 for the target STM32 family.

Configure the I2C bus at 100 kHz and provide a function returning an advancing millisecond count. Initialize the display with

```c
lcdInit(I2C1, 0x27, 2, 16, millis);
```

The address is a 7-bit value without a left shift. The arguments after the address specify lines, columns and the millisecond counter function.

- [English documentation](docs/README.md)
- [Документация на русском](docs/README.RU.md)

## License

MIT. See [LICENSE](LICENSE). Original library copyright (c) 2017 Nikita Bulaev.
