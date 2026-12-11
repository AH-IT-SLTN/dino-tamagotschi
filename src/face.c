#include "face.h"
#include "config.h"
#include <math.h>

#define PI 3.14159265f

color_t SKIN, SKIN_DARK, SKIN_LIGHT;
static color_t INK, WHITE_, MOUTH_IN, TONGUE, PINK, YELLOW;

typedef struct { int ex, ey, erx, ery, pr, mw, my, teeth; float base_brow; } geo_t;
static const geo_t GEO[4] = {
    {92, 185, 70, 80, 34, 46, 352, 0, 0.0f},   // egg (unused)
    {92, 185, 70, 80, 34, 46, 352, 0, 0.0f},   // baby: huge eyes, tiny mouth
    {96, 180, 64, 72, 30, 60, 356, 2, 0.0f},   // kid: two little fangs
    {100, 176, 58, 64, 26, 78, 360, 4, 0.25f}, // big: brows and more teeth
};

void face_colors(int stage) {
    color_t base = rgb(SKIN_R, SKIN_G, SKIN_B);
    if (stage <= STAGE_BABY) base = mix(base, rgb(255, 255, 255), 45);
    if (stage == STAGE_BIG) base = mix(base, rgb(0, 0, 0), 30);
    SKIN = base;
    SKIN_DARK = mix(base, rgb(10, 20, 60), 90);
    SKIN_LIGHT = mix(base, rgb(255, 255, 255), 95);
    INK = rgb(22, 24, 40);
    WHITE_ = rgb(255, 255, 255);
    MOUTH_IN = rgb(110, 20, 40);
    TONGUE = rgb(255, 120, 150);
    PINK = rgb(255, 120, 170);
    YELLOW = rgb(255, 210, 40);
}

static float lerpf(float a, float b, float k) { return a + (b - a) * k; }

void face_lerp(face_t *c, const face_t *t, float k) {
    c->eye_open = lerpf(c->eye_open, t->eye_open, k * 1.6f > 1 ? 1 : k * 1.6f);
    c->eye_scale = lerpf(c->eye_scale, t->eye_scale, k);
    c->look_x = lerpf(c->look_x, t->look_x, k);
    c->look_y = lerpf(c->look_y, t->look_y, k);
    c->pupil = lerpf(c->pupil, t->pupil, k);
    c->lid_angle = lerpf(c->lid_angle, t->lid_angle, k);
    c->squint = lerpf(c->squint, t->squint, k);
    c->brow = lerpf(c->brow, t->brow, k);
    c->mouth_open = lerpf(c->mouth_open, t->mouth_open, k * 1.5f > 1 ? 1 : k * 1.5f);
    c->smile = lerpf(c->smile, t->smile, k);
    c->tongue = lerpf(c->tongue, t->tongue, k);
    c->blush = lerpf(c->blush, t->blush, k * 0.6f);
    c->red = lerpf(c->red, t->red, k * 0.5f);
    c->bounce = lerpf(c->bounce, t->bounce, k * 1.5f > 1 ? 1 : k * 1.5f);
    c->shift_x = lerpf(c->shift_x, t->shift_x, k);
    c->cross = lerpf(c->cross, t->cross, k);
    c->spiral_rot = t->spiral_rot;
    c->eye_style = t->eye_style;
    c->mouth_style = t->mouth_style;
}

// ------------------------------------------------------------ eyes
static void eye(const face_t *f, const geo_t *g, int side, float stage_brow, float t) {
    int cx = W / 2 + side * g->ex;
    int cy = g->ey;
    int rx = (int)(g->erx * f->eye_scale), ry = (int)(g->ery * f->eye_scale);
    int pr = (int)(g->pr * f->pupil * f->eye_scale);

    if (f->eye_style == EYE_HAPPY) {
        arc(cx, cy + ry / 4, (int)(rx * 0.75f), (int)(ry * 0.55f), PI * 1.12f, PI * 1.88f, 13, INK);
    } else if (f->eye_style == EYE_SLEEP) {
        arc(cx, cy - ry / 6, (int)(rx * 0.7f), (int)(ry * 0.35f), PI * 0.15f, PI * 0.85f, 11, INK);
    } else {
        ellipse(cx, cy, rx + 5, ry + 5, INK);
        ellipse(cx, cy, rx, ry, WHITE_);
        float lx = f->look_x - side * f->cross * 0.9f, ly = f->look_y + f->cross * 0.6f;
        if (lx > 1) lx = 1;
        if (lx < -1) lx = -1;
        if (ly > 1) ly = 1;
        if (ly < -1) ly = -1;
        float px = lx * (rx - pr) * 0.78f, py = ly * (ry - pr) * 0.72f;
        int ix = cx + (int)px, iy = cy + (int)py;
        if (f->eye_style == EYE_STAR) {
            star(ix, iy, (int)(pr * 1.35f), t * 2.0f, YELLOW);
        } else if (f->eye_style == EYE_HEART) {
            heart(ix, iy, (int)(pr * 0.95f), PINK);
        } else if (f->eye_style == EYE_SPIRAL) {
            int lx = cx, ly = cy;
            for (int i = 1; i < 40; i++) {
                float a = f->spiral_rot * side + i * 0.45f, r = i * (rx * 0.7f) / 40.0f;
                int x = cx + (int)(r * cosf(a)), y = cy + (int)(r * sinf(a) * ry / rx);
                line(lx, ly, x, y, 6, INK);
                lx = x; ly = y;
            }
        } else {
            circle(ix, iy, pr, INK);
            circle(ix - pr * 35 / 100, iy - pr * 40 / 100, pr * 30 / 100 + 1, WHITE_);
            circle(ix + pr * 32 / 100, iy + pr * 30 / 100, pr * 12 / 100 + 1, WHITE_);
        }
        // upper eyelid (closes for blinks, slants for angry / sad)
        float slope = f->lid_angle * 0.75f * (float)(-side);
        int R = ry + 6;
        int cut = (int)(-R + 2.0f * R * (1.0f - f->eye_open) + fabsf(f->lid_angle) * ry * 0.35f);
        if (cut > -R || fabsf(slope) > 0.01f) ellipse_cut(cx, cy, rx + 6, R, cut, slope, 0, SKIN_DARK);
        // lower lid (happy squint)
        if (f->squint > 0.02f) {
            int cut2 = (int)(R - 2.0f * R * f->squint * 0.45f);
            ellipse_cut(cx, cy, rx + 6, R, cut2, 0, 1, SKIN);
        }
    }
    // eyebrows
    float b = f->brow > stage_brow ? f->brow : stage_brow;
    if (b > 0.04f) {
        int inner_x = cx - side * (int)(rx * 0.8f), outer_x = cx + side * (int)(rx * 0.8f);
        int inner_y = cy - ry - 18 + (int)(f->lid_angle * 30.0f);
        int outer_y = cy - ry - 26 - (int)(f->lid_angle * 10.0f);
        line(inner_x, inner_y, outer_x, outer_y, 8 + (int)(b * 8), mix(SKIN, INK, (int)(b * 230)));
    }
}

// ------------------------------------------------------------ mouth
static void mouth(const face_t *f, const geo_t *g, int stage) {
    int cx = W / 2, my = g->my, mw = g->mw;
    if (f->mouth_style == MOUTH_O) {
        int r = 14 + (int)(f->mouth_open * 26);
        ellipse(cx, my + 8, r + 5, r + 9, INK);
        ellipse(cx, my + 8, r, r + 4, MOUTH_IN);
        return;
    }
    if (f->mouth_style == MOUTH_WAVY) {
        int lx = cx - mw, ly = my;
        for (int x = -mw + 6; x <= mw; x += 6) {
            int y = my + (int)(7 * sinf(x * 0.16f));
            line(lx, ly, cx + x, y, 7, INK);
            lx = cx + x; ly = y;
        }
        return;
    }
    float d = f->smile * 28.0f;
    float open = f->mouth_open;
    if (open > 0.04f) {
        for (int x = -mw; x <= mw; x++) {
            float u = 1.0f - (float)(x * x) / (float)(mw * mw);
            int yt = my + (int)(d * u);
            int yb = yt + (int)(open * 72.0f * sqrtf(u));
            if (yb > yt) rect(cx + x, yt, 1, yb - yt, MOUTH_IN);
        }
        if (open > 0.25f) {
            int ty = my + (int)(d * 0.9f) + (int)(open * 72.0f) - (int)(open * 16);
            ellipse(cx, ty, (int)(mw * 0.42f), (int)(open * 16) + 2, TONGUE);
        }
    }
    // teeth hang from the lip line
    int n = g->teeth;
    for (int i = 0; i < n; i++) {
        float fx = n == 2 ? (i == 0 ? -0.45f : 0.45f) : (-0.6f + i * 0.4f);
        int x = cx + (int)(fx * mw);
        float u = 1.0f - fx * fx;
        int y = my + (int)(d * u);
        int ts = stage == STAGE_BIG ? 13 : 10;
        triangle(x - ts / 2 - 1, y, x + ts / 2 + 1, y, x, y + ts + 2, WHITE_);
    }
    // lip line
    int lx = cx - mw, ly = my;
    for (int x = -mw + 8; x <= mw; x += 8) {
        float u = 1.0f - (float)(x * x) / (float)(mw * mw);
        int y = my + (int)(d * u);
        line(lx, ly, cx + x, y, 7, INK);
        lx = cx + x; ly = y;
    }
    if (f->tongue > 0.05f && open < 0.2f) {   // cheeky "blep"
        int tx = cx + mw / 4;
        int ty = my + (int)(d * 0.9f) + 4;
        ellipse(tx, ty + (int)(f->tongue * 10), 16, 6 + (int)(f->tongue * 12), TONGUE);
    }
}

void face_draw(const face_t *f, int stage, float t) {
    const geo_t *g = &GEO[stage < 1 ? 1 : stage];
    color_t top = SKIN_DARK, bottom = SKIN;
    if (f->red > 0.02f) {
        color_t angry = rgb(220, 60, 60);
        top = mix(top, angry, (int)(f->red * 110));
        bottom = mix(bottom, angry, (int)(f->red * 90));
    }
    gfx_offset(0, 0);
    fill_vgradient(top, bottom);
    gfx_offset((int)f->shift_x, (int)f->bounce);
    // forehead spots (more as the dino grows)
    color_t spot = mix(SKIN, SKIN_DARK, 170);
    circle(70, 46, 16, spot);
    circle(300, 40, 20, spot);
    if (stage >= STAGE_KID) { circle(140, 20, 11, spot); circle(232, 26, 13, spot); circle(28, 100, 9, spot); }
    if (stage >= STAGE_BIG) { circle(344, 110, 12, spot); circle(186, 52, 9, spot); }
    // snout
    ellipse(W / 2, 452, 178, 156, SKIN_LIGHT);
    // nostrils
    int nr = stage == STAGE_BIG ? 11 : 8;
    ellipse(W / 2 - 30, 302, nr, nr * 2 / 3, mix(SKIN_LIGHT, INK, 150));
    ellipse(W / 2 + 30, 302, nr, nr * 2 / 3, mix(SKIN_LIGHT, INK, 150));
    // cheeks
    if (f->blush > 0.03f) {
        color_t bl = mix(SKIN_LIGHT, PINK, (int)(f->blush * 200));
        ellipse(W / 2 - 128, g->ey + g->ery + 34, 34, 20, bl);
        ellipse(W / 2 + 128, g->ey + g->ery + 34, 34, 20, bl);
    }
    eye(f, g, -1, g->base_brow, t);
    eye(f, g, +1, g->base_brow, t);
    mouth(f, g, stage);
    gfx_offset(0, 0);
}

// ------------------------------------------------------------ egg
void egg_draw(float wobble, float hatch, float t, int peek) {
    fill_vgradient(rgb(10, 14, 40), rgb(40, 40, 90));
    // a few stars in the sky
    for (int i = 0; i < 9; i++) {
        int x = (i * 97 + 31) % W, y = (i * 53 + 17) % 170;
        float tw = 0.5f + 0.5f * sinf(t * 2.0f + i);
        circle(x, y, 2 + (int)(tw * 2), rgb(255, 250, 200));
    }
    // nest
    ellipse(W / 2, 410, 170, 60, rgb(120, 80, 40));
    for (int i = 0; i < 12; i++) {
        int x = 30 + i * 28;
        line(x, 380 + (i % 3) * 8, x + 40, 400 - (i % 2) * 10, 4, rgb(170, 120, 60));
    }
    int cx = W / 2, cy = 270, ry = 125, R = 100;
    color_t shell = rgb(246, 236, 210);
    color_t sp = mix(shell, rgb(SKIN_R, SKIN_G, SKIN_B), 150);
    for (int dy = -ry; dy <= ry; dy++) {
        float u = (float)dy / ry;
        float rx = R * sqrtf(1.0f - u * u) * (1.0f + 0.12f * u);
        int sx = cx + (int)(wobble * dy);
        span(cy + dy, sx - (int)rx, sx + (int)rx, shell);
    }
    const int spots[5][3] = {{-40, -60, 16}, {30, -20, 22}, {-20, 40, 14}, {45, 60, 12}, {-55, 10, 10}};
    for (int i = 0; i < 5; i++)
        circle(cx + spots[i][0] + (int)(wobble * spots[i][1]), cy + spots[i][1], spots[i][2], sp);
    // cracks appear as it gets ready to hatch
    color_t ink = rgb(60, 50, 40);
    if (hatch > 0.3f) {
        int pts[6][2] = {{-60, -30}, {-35, -12}, {-15, -34}, {8, -10}, {30, -30}, {58, -12}};
        int n = hatch > 0.6f ? 6 : 4;
        for (int i = 0; i < n - 1; i++)
            line(cx + pts[i][0] + (int)(wobble * pts[i][1]), cy + pts[i][1],
                 cx + pts[i + 1][0] + (int)(wobble * pts[i + 1][1]), cy + pts[i + 1][1], 4, ink);
    }
    if (peek) {   // little eyes peeking out of the crack
        ellipse(cx + (int)(wobble * -22), cy - 22, 50, 16, rgb(20, 20, 30));
        int blink = ((int)(t * 1.3f) % 4) == 0 && fmodf(t * 1.3f, 1.0f) < 0.15f;
        if (!blink) {
            circle(cx - 18 + (int)(wobble * -22), cy - 22, 6, rgb(255, 255, 255));
            circle(cx + 18 + (int)(wobble * -22), cy - 22, 6, rgb(255, 255, 255));
        }
    }
}

// ------------------------------------------------------------ food & bubbles
void food_draw(int type, int x, int y, int s) {
    switch (type) {
    case FOOD_LEAF:
        ellipse(x, y, s * 45 / 100, s * 80 / 100, rgb(80, 190, 70));
        line(x, y - s * 70 / 100, x, y + s, 4, rgb(40, 120, 40));
        line(x, y, x - s / 3, y - s / 3, 3, rgb(40, 120, 40));
        line(x, y + s / 4, x + s / 3, y - s / 8, 3, rgb(40, 120, 40));
        break;
    case FOOD_APPLE:
        circle(x - s / 4, y, s * 6 / 10, rgb(230, 40, 50));
        circle(x + s / 4, y, s * 6 / 10, rgb(230, 40, 50));
        line(x, y - s * 6 / 10, x + s / 8, y - s, 5, rgb(110, 70, 30));
        ellipse(x + s / 3, y - s * 85 / 100, s / 4, s / 8, rgb(80, 190, 70));
        circle(x - s / 3, y - s / 4, s / 8, rgb(255, 170, 170));
        break;
    case FOOD_BERRIES:
        circle(x - s / 3, y + s / 5, s * 4 / 10, rgb(120, 60, 200));
        circle(x + s / 3, y + s / 5, s * 4 / 10, rgb(120, 60, 200));
        circle(x, y - s / 4, s * 4 / 10, rgb(140, 70, 220));
        ellipse(x, y - s * 7 / 10, s / 3, s / 8, rgb(80, 190, 70));
        break;
    case FOOD_FISH:
        ellipse(x, y, s * 8 / 10, s / 2, rgb(255, 150, 40));
        triangle(x + s * 7 / 10, y, x + s * 13 / 10, y - s / 2, x + s * 13 / 10, y + s / 2, rgb(255, 120, 30));
        circle(x - s / 2, y - s / 8, s / 9 + 1, rgb(30, 30, 30));
        break;
    case FOOD_COOKIE:
        circle(x, y, s * 8 / 10, rgb(210, 160, 90));
        circle(x - s / 3, y - s / 4, s / 8 + 1, rgb(90, 50, 20));
        circle(x + s / 4, y - s / 3, s / 9 + 1, rgb(90, 50, 20));
        circle(x + s / 6, y + s / 4, s / 8 + 1, rgb(90, 50, 20));
        circle(x - s / 5, y + s / 3, s / 10 + 1, rgb(90, 50, 20));
        break;
    }
}

void bubble_draw(int x, int y, int food, float t) {
    int bob = (int)(4 * sinf(t * 3.0f));
    color_t c = rgb(255, 255, 255);
    circle(x - 80, y + 52 + bob, 8, c);
    circle(x - 98, y + 70 + bob, 5, c);
    ellipse(x, y + bob, 64, 50, rgb(200, 210, 230));
    ellipse(x, y + bob, 60, 46, c);
    food_draw(food, x, y + bob, 30);
}

void icon_battery(int x, int y, int pct) {
    color_t c = pct < 15 ? rgb(255, 70, 70) : rgb(255, 255, 255);
    rect(x, y, 34, 18, c);
    rect(x + 2, y + 2, 30, 14, rgb(0, 0, 0));
    rect(x + 34, y + 5, 4, 8, c);
    int w = 28 * (pct < 0 ? 0 : pct > 100 ? 100 : pct) / 100;
    rect(x + 3, y + 3, w, 12, c);
}

void icon_bolt(int x, int y) {
    color_t c = rgb(255, 220, 40);
    triangle(x + 10, y, x, y + 16, x + 10, y + 14, c);
    triangle(x + 8, y + 12, x + 18, y + 10, x + 6, y + 28, c);
}

// speaker with 0..3 sound waves (crossed out when off), on a dark rounded plate
void icon_volume(int cx, int y, int step) {
    color_t bg = rgb(20, 24, 40), w = rgb(255, 255, 255);
    rect(cx - 62, y + 8, 124, 48, bg);
    circle(cx - 62, y + 32, 24, bg);
    circle(cx + 62, y + 32, 24, bg);
    int x = cx - 60;
    rect(x, y + 22, 14, 20, w);
    triangle(x + 12, y + 32, x + 32, y + 12, x + 32, y + 52, w);
    rect(x + 12, y + 22, 8, 20, w);
    if (step <= 0) {
        line(x + 40, y + 20, x + 62, y + 44, 6, rgb(255, 80, 80));
        line(x + 40, y + 44, x + 62, y + 20, 6, rgb(255, 80, 80));
    }
    for (int i = 0; i < 3; i++) {   // three bars, lit up to the step
        color_t c = i < step ? w : rgb(70, 75, 95);
        int bh = 12 + i * 10;
        rect(x + 74 + i * 18, y + 46 - bh, 12, bh, c);
    }
}

// microphone; sound waves beside it grow with the level
void icon_mic(int x, int y, float level, int heard, int muted) {
    color_t c = muted ? rgb(90, 90, 100) : heard ? rgb(90, 230, 120) : rgb(170, 175, 190);
    ellipse(x + 10, y + 10, 7, 10, c);                  // capsule
    arc(x + 10, y + 12, 11, 10, 0.0f, 3.14159f, 3, c);   // holder
    line(x + 10, y + 22, x + 10, y + 28, 3, c);
    line(x + 4, y + 28, x + 16, y + 28, 3, c);
    if (muted) { line(x - 2, y + 28, x + 22, y - 2, 3, rgb(255, 90, 90)); return; }
    int n = level > 0.8f ? 3 : level > 0.5f ? 2 : level > 0.2f ? 1 : 0;
    for (int i = 0; i < n; i++)
        arc(x + 10, y + 12, 18 + i * 7, 16 + i * 7, -0.6f, 0.6f, 3, c);
}
