// Tiny USB-serial command line (for parents): set the clock.
#ifndef CONSOLE_H
#define CONSOLE_H
#include <stdbool.h>

// Call often. Returns true when the clock was just set.
bool console_poll(void);

#endif
