#ifndef RTC_H
#define RTC_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t year;
    uint8_t month, day, hour, minute, second;
} rtc_time_t;

bool rtc_init(void);                    // sets the clock from the build time if it was never set
bool rtc_get(rtc_time_t *t);
void rtc_set(const rtc_time_t *t);
uint32_t rtc_epoch(const rtc_time_t *t);   // seconds since 2000-01-01

#endif
