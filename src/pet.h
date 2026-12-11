#ifndef PET_H
#define PET_H
#include "input.h"

void pet_init(void);
void pet_update(const input_t *in, float dt);
void pet_draw(void);
int  pet_brightness(void);   // percent the screen should have right now
int  pet_frame_ms(void);     // how often to redraw (slower while asleep)
void pet_clock_changed(void); // the clock was set by hand

#endif
