// Tiny drawing library for a 368x448 RGB565 framebuffer.
#ifndef GFX_H
#define GFX_H
#include <stdint.h>
#include "drivers/amoled.h"

#define W AMOLED_W
#define H AMOLED_H

typedef uint16_t color_t;   // stored byte-swapped for the panel

static inline color_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    uint16_t c = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    return (color_t)((c >> 8) | (c << 8));
}
color_t mix(color_t a, color_t b, int t255);   // t=0 -> a, t=255 -> b

extern uint16_t *fb;
void gfx_init(void);
void gfx_offset(int ox, int oy);                 // shift all following drawing

void span(int y, int x0, int x1, color_t c);   // one horizontal line
void fill(color_t c);
void fill_vgradient(color_t top, color_t bottom);
void rect(int x, int y, int w, int h, color_t c);
void circle(int cx, int cy, int r, color_t c);
void ellipse(int cx, int cy, int rx, int ry, color_t c);
// part of an ellipse on one side of the line y = cy + cut_dy + slope*(x-cx)
// keep_below=1 keeps the lower part, 0 keeps the upper part
void ellipse_cut(int cx, int cy, int rx, int ry, int cut_dy, float slope, int keep_below, color_t c);
void triangle(int x0, int y0, int x1, int y1, int x2, int y2, color_t c);
void line(int x0, int y0, int x1, int y1, int thick, color_t c);   // round caps
void arc(int cx, int cy, int rx, int ry, float a0, float a1, int thick, color_t c);
void heart(int cx, int cy, int s, color_t c);
void star(int cx, int cy, int r, float rot, color_t c);
void zzz(int x, int y, int s, color_t c);

#endif
