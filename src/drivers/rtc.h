#ifndef RTC_H
#define RTC_H
#include <stdbool.h>
#include <stdint.h>

// The clock chip keeps UTC. "epoch" values are seconds since 2000-01-01 00:00 UTC
// (valid 2000..2099); "local" values are the same count shifted to local time.
typedef struct {
    uint16_t year;
    uint8_t month, day, hour, minute, second;
} rtc_time_t;

bool rtc_init(void);                    // sets the clock from the build time if it was never set
bool rtc_get(rtc_time_t *t);            // UTC; false if the clock chip is missing or not set
void rtc_set(const rtc_time_t *t);      // UTC
uint32_t rtc_epoch(const rtc_time_t *t);
void rtc_from_epoch(uint32_t epoch, rtc_time_t *t);

uint32_t rtc_local_from_utc(uint32_t utc);   // applies UTC_OFFSET_MINUTES and summer time
uint32_t rtc_utc_from_local(uint32_t local);
bool rtc_set_local(const rtc_time_t *local); // set the clock from a local date and time

#endif
