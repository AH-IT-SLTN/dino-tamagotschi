// Commands (one line each, over USB serial at any baud rate):
//   T 2026-12-11 14:30:00   set the clock to this local date and time
//   T                       show the clock
#include "console.h"
#include "drivers/rtc.h"
#include "pico/stdlib.h"
#include <stdio.h>
#include <string.h>

static char s_line[48];
static int s_len = 0;

static void show_clock(void) {
    rtc_time_t t;
    if (!rtc_get(&t)) { printf("clock: not available\n"); return; }
    rtc_time_t l;
    rtc_from_epoch(rtc_local_from_utc(rtc_epoch(&t)), &l);
    printf("clock: %04u-%02u-%02u %02u:%02u:%02u local\n", l.year, l.month, l.day, l.hour, l.minute, l.second);
}

static bool run(const char *s) {
    while (*s == ' ') s++;
    if (s[0] != 'T' && s[0] != 't') {
        if (*s) printf("unknown command. Use: T YYYY-MM-DD HH:MM:SS\n");
        return false;
    }
    unsigned y, mo, d, h, mi, se = 0;
    int n = sscanf(s + 1, " %u-%u-%u %u:%u:%u", &y, &mo, &d, &h, &mi, &se);
    if (n <= 0) { show_clock(); return false; }
    if (n < 5) { printf("use: T YYYY-MM-DD HH:MM:SS\n"); return false; }
    rtc_time_t t = {(uint16_t)y, (uint8_t)mo, (uint8_t)d, (uint8_t)h, (uint8_t)mi, (uint8_t)se};
    if (y > 2099 || mo > 255 || d > 255 || h > 255 || mi > 255 || se > 255 || !rtc_set_local(&t)) {
        printf("invalid date/time\n");
        return false;
    }
    show_clock();
    return true;
}

bool console_poll(void) {
    bool changed = false;
    int c;
    while ((c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) {
        if (c == '\r' || c == '\n') {
            if (s_len) {
                s_line[s_len] = 0;
                changed |= run(s_line);
                s_len = 0;
            }
        } else if (s_len < (int)sizeof(s_line) - 1) {
            s_line[s_len++] = (char)c;
        }
    }
    return changed;
}
