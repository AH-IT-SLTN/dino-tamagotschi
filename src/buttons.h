// The two hardware buttons: PWR (via the power chip) and BOOT.
#ifndef BUTTONS_H
#define BUTTONS_H
#include <stdbool.h>

void buttons_init(void);
// Call every frame. Returns +1 for a PWR short press, -1 for a BOOT press, else 0.
int buttons_poll(void);

#endif
