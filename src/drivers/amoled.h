#ifndef DRIVERS_AMOLED_H
#define DRIVERS_AMOLED_H
#include <stdint.h>

#define AMOLED_W 368
#define AMOLED_H 448

void amoled_init(int revision);          // 1 = SH8601, 2 = CO5300
void amoled_brightness(uint8_t percent);
void amoled_push(const uint16_t *fb);    // fb holds byte-swapped RGB565

#endif
