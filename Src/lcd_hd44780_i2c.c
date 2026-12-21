/**
 * Copyright Nikita Bulaev 2017
 * Copyright ArtP2000 2026
 *
 * libopencm3 library for LCD displays based on HITACHI HD44780U
 * and the PCF8574 I2C expander.
 *
 * THIS SOFTWARE IS PROVIDED "AS IS"
 * AND ANY EXPRESS, IMPLIED OR STATUTORY WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
 * PARTICULAR PURPOSE AND NON-INFRINGEMENT OF THIRD PARTY INTELLECTUAL PROPERTY
 * RIGHTS ARE DISCLAIMED TO THE FULLEST EXTENT PERMITTED BY LAW. IN NO EVENT
 * SHALL STMICROELECTRONICS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA,
 * OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
 * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * Examples of Cyrillic characters that can be loaded into CGRAM:
 *
 * uint8_t symD[8]   = { 0x07, 0x09, 0x09, 0x09, 0x09, 0x1F, 0x11 }; // Д
 * uint8_t symZH[8]  = { 0x11, 0x15, 0x15, 0x0E, 0x15, 0x15, 0x11 }; // Ж
 * uint8_t symI[8]   = { 0x11, 0x11, 0x13, 0x15, 0x19, 0x11, 0x11 }; // И
 * uint8_t symL[8]   = { 0x0F, 0x09, 0x09, 0x09, 0x09, 0x11, 0x11 }; // Л
 * uint8_t symP[8]   = { 0x1F, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11 }; // П
 * uint8_t symSHi[8] = { 0x10, 0x15, 0x15, 0x15, 0x15, 0x1F, 0x03 }; // Щ
 * uint8_t symJU[8]  = { 0x12, 0x15, 0x15, 0x1D, 0x15, 0x15, 0x12 }; // Ю
 * uint8_t symJA[8]  = { 0x0F, 0x11, 0x11, 0x0F, 0x05, 0x09, 0x11 }; // Я
 */

#include "lcd_hd44780_i2c.h"

#define LCD_I2C_TIMEOUT_MS 20U

#if defined(LIBOPENCM3_I2C_COMMON_V1_H)
#define LCD_I2C_STATUS(i2c)  I2C_SR1(i2c)
#define LCD_I2C_BUSY(i2c)    (I2C_SR2(i2c) & I2C_SR2_BUSY)
#define LCD_I2C_ERRORS      (I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_AF | \
                             I2C_SR1_OVR | I2C_SR1_TIMEOUT)
#elif defined(LIBOPENCM3_I2C_COMMON_V2_H)
#define LCD_I2C_STATUS(i2c)  I2C_ISR(i2c)
#define LCD_I2C_BUSY(i2c)    (I2C_ISR(i2c) & I2C_ISR_BUSY)
#define LCD_I2C_ERRORS      (I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_NACKF | \
                             I2C_ISR_OVR | I2C_ISR_TIMEOUT)
#define LCD_I2C_CLEAR_FLAGS (I2C_ICR_BERRCF | I2C_ICR_ARLOCF | I2C_ICR_NACKCF | \
                             I2C_ICR_OVRCF | I2C_ICR_TIMOUTCF | I2C_ICR_STOPCF)
#else
#error "Unsupported STM32 I2C peripheral"
#endif

static LCDParams lcdParams;
static bool lcdReady;

static void lcdDelayMs(uint32_t ms)
{
    uint32_t start = lcdParams.millis();

    /* One extra tick guarantees the minimum delay even if the first tick
     * arrives immediately after reading the counter.
     */
    while (lcdParams.millis() - start <= ms) {
    }
}

static bool lcdI2cTimedOut(uint32_t start)
{
    return lcdParams.millis() - start >= LCD_I2C_TIMEOUT_MS;
}

static bool lcdI2cWaitIdle(uint32_t start)
{
    while (LCD_I2C_BUSY(lcdParams.i2c)) {
        if (lcdI2cTimedOut(start)) {
            return false;
        }
    }
    return true;
}

static bool lcdI2cWaitFlag(uint32_t flag, uint32_t start)
{
    for (;;) {
        uint32_t status = LCD_I2C_STATUS(lcdParams.i2c);
        if (status & LCD_I2C_ERRORS) {
            return false;
        }
        if (status & flag) {
            return true;
        }
        if (lcdI2cTimedOut(start)) {
            return false;
        }
    }
}

/* Bounded, synchronous master writes. libopencm3's i2c_transfer7() does not
 * provide a timeout or return an error status.
 */
#if defined(LIBOPENCM3_I2C_COMMON_V1_H)

static bool lcdI2cTransfer(const uint8_t *data, size_t length)
{
    uint32_t i2c = lcdParams.i2c;
    uint32_t start = lcdParams.millis();

    if (!lcdI2cWaitIdle(start)) {
        return false;
    }

    I2C_SR1(i2c) &= ~LCD_I2C_ERRORS;

    i2c_send_start(i2c);
    if (!lcdI2cWaitFlag(I2C_SR1_SB, start)) {
        goto error;
    }

    i2c_send_7bit_address(i2c, lcdParams.address, I2C_WRITE);
    if (!lcdI2cWaitFlag(I2C_SR1_ADDR, start)) {
        goto error;
    }

    /* Read SR2 after SR1 to clear ADDR. */
    (void)I2C_SR2(i2c);

    for (size_t i = 0; i < length; ++i) {
        if (!lcdI2cWaitFlag(I2C_SR1_TxE, start)) {
            goto error;
        }
        i2c_send_data(i2c, data[i]);
        if (!lcdI2cWaitFlag(I2C_SR1_BTF, start)) {
            goto error;
        }
    }

    i2c_send_stop(i2c);
    return lcdI2cWaitIdle(start);

error:
    if (I2C_SR2(i2c) & I2C_SR2_MSL) {
        i2c_send_stop(i2c);
    }
    I2C_SR1(i2c) &= ~LCD_I2C_ERRORS;
    return false;
}

#elif defined(LIBOPENCM3_I2C_COMMON_V2_H)

static bool lcdI2cTransfer(const uint8_t *data, size_t length)
{
    uint32_t i2c = lcdParams.i2c;
    uint32_t start = lcdParams.millis();

    if (!lcdI2cWaitIdle(start)) {
        return false;
    }

    I2C_ICR(i2c) = LCD_I2C_CLEAR_FLAGS;

    i2c_set_7bit_addr_mode(i2c);
    i2c_set_7bit_address(i2c, lcdParams.address);
    i2c_set_write_transfer_dir(i2c);
    i2c_set_bytes_to_transfer(i2c, length);
    I2C_CR2(i2c) &= ~I2C_CR2_RELOAD;
    i2c_enable_autoend(i2c);
    i2c_send_start(i2c);

    for (size_t i = 0; i < length; ++i) {
        if (!lcdI2cWaitFlag(I2C_ISR_TXIS, start)) {
            goto error;
        }
        i2c_send_data(i2c, data[i]);
    }

    if (!lcdI2cWaitFlag(I2C_ISR_STOPF, start)) {
        goto error;
    }

    I2C_ICR(i2c) = I2C_ICR_STOPCF;
    return lcdI2cWaitIdle(start);

error: {
        uint32_t status = I2C_ISR(i2c);
        /* NACK in AUTOEND mode generates STOP automatically. If arbitration
         * was lost, the peripheral must not issue STOP on another master's bus.
         */
        if ((status & I2C_ISR_BUSY) &&
            !(status & (I2C_ISR_ARLO | I2C_ISR_NACKF | I2C_ISR_STOPF))) {
            i2c_send_stop(i2c);
        }
        I2C_ICR(i2c) = LCD_I2C_CLEAR_FLAGS;
        return false;
    }
}

#endif

static bool lcdI2cWrite(const uint8_t *data, size_t length)
{
    if (!lcdReady) {
        return false;
    }

    /* A failed transfer can leave the HD44780 between two nibbles.
     * Require lcdInit() again before sending further commands.
     */
    lcdReady = lcdI2cTransfer(data, length);
    return lcdReady;
}

/* PCF8574 mapping: P0=RS, P1=RW, P2=E, P3=backlight, P4..P7=D4..D7.
 * Write the data with E low, pulse E high, then return E low.
 */
static void lcdEncodeNibble(uint8_t data, uint8_t rsRwBits, uint8_t buffer[3])
{
    buffer[0] = rsRwBits | lcdParams.backlight | (data & 0xF0);
    buffer[1] = buffer[0] | LCD_BIT_E;
    buffer[2] = buffer[0];
}

/* Used for the initial 4-bit interface setup. */
static bool lcdWriteNibble(uint8_t nibble)
{
    uint8_t buffer[3];
    lcdEncodeNibble(nibble << 4, 0, buffer);
    return lcdI2cWrite(buffer, sizeof(buffer));
}

static bool lcdWriteByte(uint8_t rsRwBits, uint8_t data)
{
    uint8_t lcdCommandBuffer[6];

    /* Higher 4 bits, then lower 4 bits. */
    lcdEncodeNibble(data, rsRwBits, &lcdCommandBuffer[0]);
    lcdEncodeNibble(data << 4, rsRwBits, &lcdCommandBuffer[3]);

    return lcdI2cWrite(lcdCommandBuffer, sizeof(lcdCommandBuffer));
}

/**
 * @brief Initialize the display in 4-bit mode.
 * @param i2c     Enabled libopencm3 I2C peripheral configured for 100 kHz.
 * @param address Unshifted 7-bit I2C address.
 * @param lines   Number of display lines (1 to 4).
 * @param columns Number of display columns (up to 40 for 1-2 lines,
 *                or 20 for 3-4 lines).
 * @param millis  Function returning a continuously advancing millisecond count.
 * @return true on success.
 */
bool lcdInit(uint32_t i2c, uint8_t address, uint8_t lines, uint8_t columns,
             LCDMillis millis)
{
    lcdReady = false;

    if (i2c == 0 || millis == NULL || address > 0x7F ||
        lines == 0 || lines > 4 || columns == 0 || columns > 40 ||
        (lines > 2 && columns > 20)) {
        return false;
    }

    lcdParams = (LCDParams){
        .i2c = i2c,
        .millis = millis,
        .address = address,
        .lines = lines,
        .columns = columns,
        .backlight = LCD_BIT_BACKLIGHT_ON
    };

    lcdReady = true;

    /* Allow the LCD power-on reset to settle and put the expander at E=0. */
    lcdDelayMs(50);
    if (!lcdBacklightOn()) {
        return false;
    }

    /* First three steps of the HD44780 initialization sequence. */
    for (uint8_t i = 0; i < 3; ++i) {
        if (!lcdWriteNibble(0x03)) {
            return false;
        }
        lcdDelayMs(i == 0 ? 5 : 1);
    }

    if (!lcdWriteNibble(LCD_MODE_4BITS)) {
        return false;
    }
    lcdDelayMs(1);

    uint8_t lcdData = (LCD_MODE_4BITS << 4) | LCD_BIT_5x8DOTS;
    if (lines > 1) {
        lcdData |= LCD_BIT_2LINE;
    }

    return lcdWriteByte(0, lcdData) &&
           lcdDisplayOff() &&
           lcdDisplayClear() &&
           lcdCursorDirToRight() &&
           lcdDisplayOn();
}

static bool lcdUpdateControl(uint8_t *bits, uint8_t command, uint8_t mask, bool set)
{
    uint8_t updated = set ? (*bits | mask) : (*bits & ~mask);
    if (!lcdWriteByte(0, command | updated)) {
        return false;
    }
    *bits = updated;
    return true;
}

/**
 * @brief Send a command to the display.
 */
bool lcdCommand(LCDCommands command, LCDParamsActions action)
{
    if (action != LCD_PARAM_SET && action != LCD_PARAM_UNSET) {
        return false;
    }

    bool set = action == LCD_PARAM_SET;

    switch (command) {
        case LCD_BACKLIGHT:
            return lcdBacklight(set ? LCD_BIT_BACKLIGHT_ON : LCD_BIT_BACKLIGHT_OFF);

        case LCD_CLEAR:
        case LCD_CURSOR_HOME:
            if (!set || !lcdWriteByte(0, command == LCD_CLEAR ?
                                          LCD_BIT_DISP_CLEAR : LCD_BIT_CURSOR_HOME)) {
                return false;
            }
            lcdDelayMs(2);
            return true;

        case LCD_DISPLAY:
            return lcdUpdateControl(&lcdParams.modeBits, LCD_BIT_DISPLAY_CONTROL,
                                    LCD_BIT_DISPLAY_ON, set);
        case LCD_CURSOR:
            return lcdUpdateControl(&lcdParams.modeBits, LCD_BIT_DISPLAY_CONTROL,
                                    LCD_BIT_CURSOR_ON, set);
        case LCD_CURSOR_BLINK:
            return lcdUpdateControl(&lcdParams.modeBits, LCD_BIT_DISPLAY_CONTROL,
                                    LCD_BIT_BLINK_ON, set);

        case LCD_CURSOR_DIR_RIGHT:
        case LCD_CURSOR_DIR_LEFT:
            return lcdUpdateControl(&lcdParams.entryBits, LCD_BIT_ENTRY_MODE,
                                    LCD_BIT_CURSOR_DIR_RIGHT,
                                    (command == LCD_CURSOR_DIR_RIGHT) == set);
        case LCD_DISPLAY_SHIFT:
            return lcdUpdateControl(&lcdParams.entryBits, LCD_BIT_ENTRY_MODE,
                                    LCD_BIT_DISPLAY_SHIFT, set);

        default:
            return false;
    }
}

/**
 * @brief Turn the display backlight on or off.
 */
bool lcdBacklight(uint8_t command)
{
    if (command != LCD_BIT_BACKLIGHT_ON && command != LCD_BIT_BACKLIGHT_OFF) {
        return false;
    }
    if (!lcdI2cWrite(&command, 1)) {
        return false;
    }
    lcdParams.backlight = command;
    return true;
}

/**
 * @brief Set cursor position. Column and line are zero-based.
 */
bool lcdSetCursorPosition(uint8_t column, uint8_t line)
{
    if (line >= lcdParams.lines || column >= lcdParams.columns) {
        return false;
    }

    /* Standard layouts include 16x2, 16x4 and 20x4. */
    const uint8_t lineOffsets[4] = {0, 0x40, lcdParams.columns, 0x40 + lcdParams.columns};
    return lcdWriteByte(0, LCD_BIT_SETDDRAMADDR | (column + lineOffsets[line]));
}

/**
 * @brief Print a series of display character codes from the cursor position.
 */
bool lcdPrintStr(const uint8_t *data, size_t length)
{
    if (data == NULL && length != 0) {
        return false;
    }

    for (size_t i = 0; i < length; ++i) {
        if (!lcdPrintChar(data[i])) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Print a single display character code.
 */
bool lcdPrintChar(uint8_t data)
{
    return lcdWriteByte(LCD_BIT_RS, data);
}

/**
 * @brief Load a custom 5x8 character into CGRAM.
 * @param cell    CGRAM slot (0 to 7).
 * @param charMap Eight rows, each using its five least significant bits.
 */
bool lcdLoadCustomChar(uint8_t cell, const uint8_t charMap[8])
{
    if (cell >= 8 || charMap == NULL) {
        return false;
    }

    return lcdWriteByte(0, LCD_BIT_SETCGRAMADDR | (cell << 3)) &&
           lcdPrintStr(charMap, 8);
}
