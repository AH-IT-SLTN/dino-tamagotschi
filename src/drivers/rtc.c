// Minimal PCF85063A real-time clock driver (I2C address 0x51).
#include "rtc.h"
#include "DEV_Config.h"
#include "hardware/i2c.h"
#include <string.h>

#define RTC_ADDR 0x51

static uint8_t bcd2bin(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

static bool s_ok = false;

static const char *MONTHS = "JanFebMarAprMayJunJulAugSepOctNovDec";

static void build_time(rtc_time_t *t) {
    const char *d = __DATE__;   // "Mmm dd yyyy"
    const char *tm = __TIME__;  // "hh:mm:ss"
    char m[4] = {d[0], d[1], d[2], 0};
    const char *p = strstr(MONTHS, m);
    t->month = p ? (uint8_t)((p - MONTHS) / 3 + 1) : 1;
    t->day = (uint8_t)((d[4] == ' ' ? 0 : d[4] - '0') * 10 + (d[5] - '0'));
    t->year = (uint16_t)((d[7] - '0') * 1000 + (d[8] - '0') * 100 + (d[9] - '0') * 10 + (d[10] - '0'));
    t->hour = (uint8_t)((tm[0] - '0') * 10 + (tm[1] - '0'));
    t->minute = (uint8_t)((tm[3] - '0') * 10 + (tm[4] - '0'));
    t->second = (uint8_t)((tm[6] - '0') * 10 + (tm[7] - '0'));
}

bool rtc_get(rtc_time_t *t) {
    uint8_t reg = 0x04, b[7];
    if (i2c_write_timeout_us(I2C_PORT, RTC_ADDR, &reg, 1, true, 3000) != 1) return false;
    if (i2c_read_timeout_us(I2C_PORT, RTC_ADDR, b, 7, false, 3000) != 7) return false;
    t->second = bcd2bin(b[0] & 0x7F);
    t->minute = bcd2bin(b[1] & 0x7F);
    t->hour = bcd2bin(b[2] & 0x3F);
    t->day = bcd2bin(b[3] & 0x3F);
    t->month = bcd2bin(b[5] & 0x1F);
    t->year = (uint16_t)(2000 + bcd2bin(b[6]));
    return (b[0] & 0x80) == 0;   // OS flag clear = time valid
}

void rtc_set(const rtc_time_t *t) {
    uint8_t b[8] = {0x04, bin2bcd(t->second), bin2bcd(t->minute), bin2bcd(t->hour),
                    bin2bcd(t->day), 0, bin2bcd(t->month), bin2bcd((uint8_t)(t->year - 2000))};
    i2c_write_timeout_us(I2C_PORT, RTC_ADDR, b, 8, false, 3000);
}

bool rtc_init(void) {
    rtc_time_t t;
    uint8_t ctrl[2] = {0x00, 0x00};     // normal mode, 24h, clock running
    s_ok = i2c_write_timeout_us(I2C_PORT, RTC_ADDR, ctrl, 2, false, 3000) == 2;
    if (!s_ok) return false;
    if (!rtc_get(&t) || t.year < 2025) {
        build_time(&t);
        rtc_set(&t);
    }
    return true;
}

// Days since 2000-01-01 (simple, valid 2000..2099).
static uint32_t days_from_civil(uint16_t y, uint8_t m, uint8_t d) {
    static const uint16_t cum[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    uint32_t yy = y - 2000;
    uint32_t days = yy * 365 + (yy + 3) / 4;
    days += cum[m - 1] + d - 1;
    if (m > 2 && (y % 4) == 0) days++;
    return days;
}

uint32_t rtc_epoch(const rtc_time_t *t) {
    return days_from_civil(t->year, t->month, t->day) * 86400u +
           t->hour * 3600u + t->minute * 60u + t->second;
}
