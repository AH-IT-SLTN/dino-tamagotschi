#ifndef TOUCH_H
#define TOUCH_H
#include <stdbool.h>

int  touch_detect(void);          // 0 = none, 1 = FT3168 (V1), 2 = CST820 (V2)
void touch_init(int chip);
bool touch_read(int *x, int *y);  // true while a finger is down

#endif
