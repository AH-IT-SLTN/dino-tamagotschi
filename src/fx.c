#include "fx.h"
#include "gfx.h"
#include <math.h>
#include <stdlib.h>

#define MAXP 48
typedef struct { int type; float x, y, vx, vy, life, max, size, rot; } part_t;
static part_t P[MAXP];

void fx_clear(void) { for (int i = 0; i < MAXP; i++) P[i].life = 0; }

void fx_spawn(int type, float x, float y, float vx, float vy, float life, float size) {
    for (int i = 0; i < MAXP; i++) {
        if (P[i].life <= 0) {
            P[i] = (part_t){type, x, y, vx, vy, life, life, size, (float)(rand() % 628) / 100.0f};
            return;
        }
    }
}

void fx_burst(int type, float x, float y, int n, float speed, float size) {
    for (int i = 0; i < n; i++) {
        float a = (float)(rand() % 628) / 100.0f, s = speed * (0.5f + (rand() % 100) / 100.0f);
        fx_spawn(type, x, y, cosf(a) * s, sinf(a) * s - speed * 0.5f, 0.8f + (rand() % 60) / 100.0f, size);
    }
}

void fx_update(float dt) {
    for (int i = 0; i < MAXP; i++) {
        part_t *p = &P[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->rot += dt * 3.0f;
        if (p->type == FX_TEAR || p->type == FX_CRUMB) p->vy += 600.0f * dt;   // gravity
        if (p->type == FX_HEART || p->type == FX_NOTE || p->type == FX_ZZZ) p->x += sinf(p->life * 4.0f) * 20.0f * dt;
        if (p->y > H + 40 || p->y < -60) p->life = 0;
    }
}

void fx_draw(void) {
    for (int i = 0; i < MAXP; i++) {
        part_t *p = &P[i];
        if (p->life <= 0) continue;
        float k = p->life / p->max;              // 1 -> 0
        int s = (int)(p->size * (k < 0.3f ? k / 0.3f : 1.0f));
        int x = (int)p->x, y = (int)p->y;
        switch (p->type) {
        case FX_HEART: heart(x, y, s, rgb(255, 80, 140)); break;
        case FX_STAR: star(x, y, s, p->rot, rgb(255, 215, 50)); break;
        case FX_SPARK: star(x, y, s, p->rot, rgb(255, 255, 255)); break;
        case FX_ZZZ: zzz(x, y, s, rgb(220, 230, 255)); break;
        case FX_NOTE:
            circle(x, y, s / 3 + 1, rgb(255, 255, 255));
            line(x + s / 3, y, x + s / 3, y - s, 4, rgb(255, 255, 255));
            line(x + s / 3, y - s, x + s * 2 / 3, y - s * 2 / 3, 4, rgb(255, 255, 255));
            break;
        case FX_TEAR:
            circle(x, y, s / 2 + 1, rgb(120, 200, 255));
            triangle(x - s / 2, y, x + s / 2, y, x, y - s, rgb(120, 200, 255));
            break;
        case FX_STEAM: circle(x, y, s + (int)((1 - k) * 12), rgb(235, 235, 235)); break;
        case FX_CRUMB: circle(x, y, s / 3 + 1, rgb(200, 150, 80)); break;
        }
    }
}
