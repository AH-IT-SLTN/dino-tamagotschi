#ifndef FACE_H
#define FACE_H
#include "gfx.h"

enum { EYE_NORMAL, EYE_HAPPY, EYE_SLEEP, EYE_SPIRAL, EYE_STAR, EYE_HEART };
enum { MOUTH_NORMAL, MOUTH_WAVY, MOUTH_O };
enum { STAGE_EGG, STAGE_BABY, STAGE_KID, STAGE_BIG };
enum { FOOD_LEAF, FOOD_APPLE, FOOD_BERRIES, FOOD_FISH, FOOD_COOKIE, FOOD_COUNT };

typedef struct {
    float eye_open;    // 1 open .. 0 closed (eyelid)
    float eye_scale;   // >1 = big surprised eyes
    float look_x;      // -1 .. 1
    float look_y;      // -1 .. 1
    float pupil;       // pupil size factor
    float lid_angle;   // >0 angry, <0 sad / worried
    float squint;      // lower lid up (happy squint) 0..1
    float brow;        // eyebrow strength 0..1
    float mouth_open;  // 0..1
    float smile;       // -1 frown .. 1 big smile
    float tongue;      // 0..1
    float blush;       // 0..1
    float red;         // anger tint 0..1
    float bounce;      // vertical offset in px
    float shift_x;     // horizontal offset in px
    float spiral_rot;  // for dizzy eyes
    float cross;       // cross-eyed (looking at the own nose) 0..1
    int eye_style;
    int mouth_style;
} face_t;

void face_lerp(face_t *cur, const face_t *target, float k);
void face_draw(const face_t *f, int stage, float t_sec);
void egg_draw(float wobble, float hatch, float t_sec, int peek);
void food_draw(int type, int x, int y, int s);
void bubble_draw(int x, int y, int food, float t_sec);
void icon_battery(int x, int y, int percent);
void icon_bolt(int x, int y);
void icon_volume(int cx, int y, int step);                       // step 0..3, 0 = off
void icon_mic(int x, int y, float level, int heard, int muted);  // level 0..1

extern color_t SKIN, SKIN_DARK, SKIN_LIGHT;
void face_colors(int stage);

#endif
