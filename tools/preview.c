// Host-side preview: renders dino faces into PPM images.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "gfx.h"
#include "face.h"
#include "fx.h"
static void save(const char *name) {
    FILE *f = fopen(name, "wb");
    fprintf(f, "P6 %d %d 255\n", W, H);
    for (int i = 0; i < W * H; i++) {
        uint16_t c = fb[i]; c = (uint16_t)((c >> 8) | (c << 8));
        unsigned char px[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3)};
        fwrite(px, 1, 3, f);
    }
    fclose(f);
}
static face_t base(void) { face_t f; memset(&f, 0, sizeof f); f.eye_open = 1; f.eye_scale = 1; f.pupil = 1; f.smile = 0.55f; f.look_y = 0.1f; return f; }
int main(void) {
    gfx_init();
    char n[64];
    for (int stage = 1; stage <= 3; stage++) {
        face_colors(stage);
        face_t f = base(); face_draw(&f, stage, 1.0f); sprintf(n, "s%d_idle.ppm", stage); save(n);
    }
    face_colors(2);
    face_t f;
    f = base(); f.eye_style = EYE_HAPPY; f.smile = 1; f.blush = 1; f.mouth_open = 0.5f; face_draw(&f, 2, 1); heart(80,90,18,rgb(255,80,140)); heart(300,120,14,rgb(255,80,140)); save("petted.ppm");
    f = base(); f.lid_angle = 0.9f; f.brow = 1; f.red = 0.8f; f.smile = -0.7f; f.eye_open = 0.85f; f.pupil = 0.8f; face_draw(&f, 2, 1); save("angry.ppm");
    f = base(); f.eye_style = EYE_SPIRAL; f.spiral_rot = 2; f.mouth_style = MOUTH_WAVY; face_draw(&f, 2, 1); save("dizzy.ppm");
    f = base(); f.lid_angle = -0.5f; f.smile = -0.3f; f.look_x = 0.7f; f.look_y = -0.7f; face_draw(&f, 2, 1); bubble_draw(282, 54, FOOD_APPLE, 0); save("hungry.ppm");
    f = base(); f.eye_style = EYE_HAPPY; f.mouth_open = 0.5f; f.smile = 0.6f; f.blush = 0.5f; face_draw(&f, 2, 1); save("eat.ppm");
    f = base(); f.cross = 1; f.smile = 0.8f; face_draw(&f, 2, 1); save("boop.ppm");
    f = base(); f.eye_style = EYE_SLEEP; f.smile = 0.35f; face_draw(&f, 2, 1); zzz(300, 120, 26, rgb(220,230,255)); save("sleep.ppm");
    f = base(); f.eye_scale = 1.25f; f.pupil = 0.6f; f.mouth_style = MOUTH_O; f.mouth_open = 0.8f; f.smile = 0; face_draw(&f, 2, 1); save("surprise.ppm");
    f = base(); f.eye_open = 0.45f; face_draw(&f, 2, 1); save("halfblink.ppm");
    f = base(); f.eye_style = EYE_HEART; f.smile = 1; f.blush = 1; face_draw(&f, 3, 1); save("hug_big.ppm");
    f = base(); f.eye_style = EYE_STAR; f.smile = 1; f.mouth_open = 0.4f; face_draw(&f, 1, 1); save("dance_baby.ppm");
    f = base(); f.tongue = 1; face_draw(&f, 2, 1); save("blep.ppm");
    egg_draw(0.06f, 0.8f, 1.0f, 1); save("egg.ppm");
    f = base(); face_draw(&f, 2, 1); icon_mic(14, 46, 0.9f, 1, 0); icon_volume(W / 2, 14, 2); save("icons.ppm");
    f = base(); face_draw(&f, 2, 1); icon_mic(14, 46, 0.4f, 0, 0); icon_volume(W / 2, 14, 0); save("icons_off.ppm");
    return 0;
}
