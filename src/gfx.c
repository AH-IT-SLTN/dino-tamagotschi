#include "gfx.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

uint16_t *fb;
static int OX = 0, OY = 0;

void gfx_init(void) {
    fb = (uint16_t *)malloc(W * H * 2);
    while (!fb) { }   // not enough RAM: should never happen (needs 330 KB of 520 KB)
    memset(fb, 0, W * H * 2);
}

void gfx_offset(int ox, int oy) { OX = ox; OY = oy; }

color_t mix(color_t a, color_t b, int t) {
    if (t <= 0) return a;
    if (t >= 255) return b;
    uint16_t A = (uint16_t)((a >> 8) | (a << 8)), B = (uint16_t)((b >> 8) | (b << 8));
    int ar = A >> 11, ag = (A >> 5) & 63, ab = A & 31;
    int br = B >> 11, bg = (B >> 5) & 63, bb = B & 31;
    int r = ar + (br - ar) * t / 255, g = ag + (bg - ag) * t / 255, bl = ab + (bb - ab) * t / 255;
    uint16_t c = (uint16_t)((r << 11) | (g << 5) | bl);
    return (color_t)((c >> 8) | (c << 8));
}

static inline void hspan(int y, int x0, int x1, color_t c) {
    y += OY;
    if (y < 0 || y >= H) return;
    x0 += OX;
    x1 += OX;
    if (x0 < 0) x0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (x0 > x1) return;
    uint16_t *p = fb + y * W + x0;
    int n = x1 - x0 + 1;
    while (n--) *p++ = c;
}

void span(int y, int x0, int x1, color_t c) { hspan(y, x0, x1, c); }

void fill(color_t c) {
    uint32_t v = ((uint32_t)c << 16) | c;
    uint32_t *p = (uint32_t *)fb;
    for (int i = 0; i < W * H / 2; i++) p[i] = v;
}

// vertical gradient with 4x4 ordered dithering (avoids RGB565 banding)
void fill_vgradient(color_t top, color_t bottom) {
    static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    uint16_t A = (uint16_t)((top >> 8) | (top << 8)), B = (uint16_t)((bottom >> 8) | (bottom << 8));
    float ar = (A >> 11) * 8.22f, ag = ((A >> 5) & 63) * 4.05f, ab = (A & 31) * 8.22f;
    float br = (B >> 11) * 8.22f, bg = ((B >> 5) & 63) * 4.05f, bb = (B & 31) * 8.22f;
    for (int y = 0; y < H; y++) {
        float k = (float)y / (H - 1);
        float r = ar + (br - ar) * k, g = ag + (bg - ag) * k, b = ab + (bb - ab) * k;
        uint16_t pat[4];
        for (int i = 0; i < 4; i++) {
            float t = (bayer[y & 3][i] + 0.5f) / 16.0f;
            int r5 = (int)(r / 8.0f + t), g6 = (int)(g / 4.0f + t), b5 = (int)(b / 8.0f + t);
            if (r5 > 31) r5 = 31;
            if (g6 > 63) g6 = 63;
            if (b5 > 31) b5 = 31;
            uint16_t c = (uint16_t)((r5 << 11) | (g6 << 5) | b5);
            pat[i] = (uint16_t)((c >> 8) | (c << 8));
        }
        uint32_t w0 = pat[0] | ((uint32_t)pat[1] << 16), w1 = pat[2] | ((uint32_t)pat[3] << 16);
        uint32_t *p = (uint32_t *)(fb + y * W);
        for (int x = 0; x < W / 2; x += 2) { p[x] = w0; p[x + 1] = w1; }
    }
}

void rect(int x, int y, int w, int h, color_t c) {
    for (int j = 0; j < h; j++) hspan(y + j, x, x + w - 1, c);
}

void ellipse(int cx, int cy, int rx, int ry, color_t c) {
    if (rx <= 0 || ry <= 0) return;
    for (int dy = -ry; dy <= ry; dy++) {
        float f = 1.0f - (float)(dy * dy) / (float)(ry * ry);
        if (f < 0) continue;
        int dx = (int)(rx * sqrtf(f) + 0.5f);
        hspan(cy + dy, cx - dx, cx + dx, c);
    }
}

void circle(int cx, int cy, int r, color_t c) { ellipse(cx, cy, r, r, c); }

void ellipse_cut(int cx, int cy, int rx, int ry, int cut_dy, float slope, int keep_below, color_t c) {
    if (rx <= 0 || ry <= 0) return;
    for (int dy = -ry; dy <= ry; dy++) {
        float f = 1.0f - (float)(dy * dy) / (float)(ry * ry);
        if (f < 0) continue;
        int dx = (int)(rx * sqrtf(f) + 0.5f);
        int x0 = cx - dx, x1 = cx + dx;
        // line: y_line(x) = cut_dy + slope*(x-cx); keep_below keeps dy >= y_line
        if (fabsf(slope) < 1e-4f) {
            if (keep_below ? (dy < cut_dy) : (dy > cut_dy)) continue;
        } else {
            float xs = cx + (dy - cut_dy) / slope;   // x where the line crosses this row
            int below_is_left = (slope > 0);          // for slope>0, dy>=line holds for x<=xs
            if (keep_below == below_is_left) { if (xs < x1) x1 = (int)xs; }
            else { if (xs > x0) x0 = (int)xs; }
            if (x0 > x1) continue;
        }
        hspan(cy + dy, x0, x1, c);
    }
}

void triangle(int x0, int y0, int x1, int y1, int x2, int y2, color_t c) {
    int t;
    if (y0 > y1) { t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
    if (y1 > y2) { t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
    if (y0 > y1) { t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
    if (y2 == y0) return;
    for (int y = y0; y <= y2; y++) {
        float xa = x0 + (float)(x2 - x0) * (y - y0) / (float)(y2 - y0);
        float xb;
        if (y < y1) xb = (y1 == y0) ? x1 : x0 + (float)(x1 - x0) * (y - y0) / (float)(y1 - y0);
        else xb = (y2 == y1) ? x1 : x1 + (float)(x2 - x1) * (y - y1) / (float)(y2 - y1);
        if (xa > xb) { float s = xa; xa = xb; xb = s; }
        hspan(y, (int)(xa + 0.5f), (int)(xb + 0.5f), c);
    }
}

void line(int x0, int y0, int x1, int y1, int thick, color_t c) {
    float dx = (float)(x1 - x0), dy = (float)(y1 - y0);
    float len = sqrtf(dx * dx + dy * dy);
    float r = thick * 0.5f;
    if (len > 0.5f) {
        float nx = -dy / len * r, ny = dx / len * r;
        triangle((int)(x0 + nx), (int)(y0 + ny), (int)(x1 + nx), (int)(y1 + ny), (int)(x1 - nx), (int)(y1 - ny), c);
        triangle((int)(x0 + nx), (int)(y0 + ny), (int)(x1 - nx), (int)(y1 - ny), (int)(x0 - nx), (int)(y0 - ny), c);
    }
    circle(x0, y0, (int)r, c);
    circle(x1, y1, (int)r, c);
}

void arc(int cx, int cy, int rx, int ry, float a0, float a1, int thick, color_t c) {
    int steps = 14;
    int px = cx + (int)(rx * cosf(a0)), py = cy + (int)(ry * sinf(a0));
    for (int i = 1; i <= steps; i++) {
        float a = a0 + (a1 - a0) * i / steps;
        int x = cx + (int)(rx * cosf(a)), y = cy + (int)(ry * sinf(a));
        line(px, py, x, y, thick, c);
        px = x;
        py = y;
    }
}

void heart(int cx, int cy, int s, color_t c) {
    circle(cx - s / 2, cy - s / 4, s / 2 + 1, c);
    circle(cx + s / 2, cy - s / 4, s / 2 + 1, c);
    triangle(cx - s - 1, cy - s / 8, cx + s + 1, cy - s / 8, cx, cy + s, c);
}

void star(int cx, int cy, int r, float rot, color_t c) {
    float ri = r * 0.45f;
    for (int i = 0; i < 5; i++) {
        float a = rot + i * 2.0f * (float)M_PI / 5.0f - (float)M_PI / 2;
        float b1 = a - (float)M_PI / 5.0f, b2 = a + (float)M_PI / 5.0f;
        triangle(cx + (int)(r * cosf(a)), cy + (int)(r * sinf(a)),
                 cx + (int)(ri * cosf(b1)), cy + (int)(ri * sinf(b1)),
                 cx + (int)(ri * cosf(b2)), cy + (int)(ri * sinf(b2)), c);
    }
    circle(cx, cy, (int)(ri + 1), c);
}

void zzz(int x, int y, int s, color_t c) {
    int t = s / 5 + 2;
    line(x, y, x + s, y, t, c);
    line(x + s, y, x, y + s, t, c);
    line(x, y + s, x + s, y + s, t, c);
}
