// Touch controller access for FT3168 (board V1) and CST820 (board V2).
// Register layout follows Waveshare's FT3168.c / CST820.c examples (Apache-2.0).
#include "touch.h"
#include "DEV_Config.h"
#include "hardware/i2c.h"

#define FT3168_ADDR 0x38
#define CST820_ADDR 0x15

static int s_chip = 0;   // 1 = FT3168, 2 = CST820

static bool probe(uint8_t addr) {
    uint8_t dummy;
    return i2c_read_timeout_us(I2C_PORT, addr, &dummy, 1, false, 2000) == 1;
}

static void reset_chip(void) {
    gpio_put(Touch_RST_PIN, 1);
    sleep_ms(20);
    gpio_put(Touch_RST_PIN, 0);
    sleep_ms(20);
    gpio_put(Touch_RST_PIN, 1);
    sleep_ms(80);
}

int touch_detect(void) {
    reset_chip();
    if (probe(CST820_ADDR)) return 2;
    if (probe(FT3168_ADDR)) return 1;
    return 0;
}

void touch_init(int chip) {
    s_chip = chip;
    if (chip == 1) {
        DEV_I2C_Write_Byte(FT3168_ADDR, 0xA5, 0x01);   // power mode: monitor off, active
    } else if (chip == 2) {
        DEV_I2C_Write_Byte(CST820_ADDR, 0x15, 0x01);
        sleep_ms(50);
        DEV_I2C_Write_Byte(CST820_ADDR, 0xFE, 0xFF);   // disable auto sleep
        DEV_I2C_Write_Byte(CST820_ADDR, 0x00, 0x00);
        DEV_I2C_Write_Byte(CST820_ADDR, 0xFA, 0x60);   // point mode
    }
}

// Reads n registers; false (and no touch) if the controller did not answer.
static bool read_regs(uint8_t addr, uint8_t reg, uint8_t *buf, int n) {
    if (i2c_write_timeout_us(I2C_PORT, addr, &reg, 1, true, 2000) != 1) return false;
    return i2c_read_timeout_us(I2C_PORT, addr, buf, (size_t)n, false, 2000) == n;
}

bool touch_read(int *x, int *y) {
    uint8_t buf[6] = {0};
    if (s_chip == 1) {
        if (!read_regs(FT3168_ADDR, 0x02, buf, 5)) return false;
        if ((buf[0] & 0x0F) == 0 || (buf[0] & 0x0F) > 2) return false;
        *x = ((buf[1] & 0x0F) << 8) | buf[2];
        *y = ((buf[3] & 0x0F) << 8) | buf[4];
        return true;
    }
    if (s_chip == 2) {
        if (!read_regs(CST820_ADDR, 0x01, buf, 6)) return false;
        if ((buf[1] & 0x0F) == 0) return false;
        *x = ((buf[2] & 0x0F) << 8) | buf[3];
        *y = ((buf[4] & 0x0F) << 8) | buf[5];
        return true;
    }
    return false;
}
