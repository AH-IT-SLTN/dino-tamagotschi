// Dino Tamagotchi for the Waveshare RP2350-Touch-AMOLED-1.8
#include <stdio.h>
#include "pico/stdlib.h"
#include "config.h"
#include "DEV_Config.h"
#include "AXP2101.h"
#include "drivers/amoled.h"
#include "drivers/touch.h"
#include "drivers/rtc.h"
#include "gfx.h"
#include "audio.h"
#include "input.h"
#include "pet.h"
#include "console.h"

int main(void) {
    DEV_Module_Init();   // clocks, USB serial, I2C, display DMA

    int chip = touch_detect();
    int rev = BOARD_REVISION ? BOARD_REVISION : (chip == 2 ? 2 : 1);
    printf("dino: touch chip %d -> board V%d\n", chip, rev);

    amoled_init(rev);
    gfx_init();
    fill(rgb(0, 0, 0));
    amoled_push(fb);

    touch_init(chip ? chip : rev);
    AXP2101_Init();
    rtc_init();
    input_init();
    audio_init();
    pet_init();
    audio_set_volume(VOLUME_DAY);

    input_t in = {0};
    absolute_time_t last = get_absolute_time();
    int bright_now = 0;
    float fade = 0;

    while (true) {
        absolute_time_t frame_start = get_absolute_time();
        float dt = absolute_time_diff_us(last, frame_start) / 1e6f;
        if (dt > 0.2f) dt = 0.2f;
        last = frame_start;

        if (console_poll()) pet_clock_changed();
        input_update(&in, dt);
        pet_update(&in, dt);
        pet_draw();
        amoled_push(fb);

        // smooth brightness changes (and fade in after power-on)
        int want = pet_brightness();
        fade += dt * 0.8f;
        if (fade < 1.0f) want = (int)(want * fade);
        if (want != bright_now) {
            bright_now += (want > bright_now) ? 1 + (want - bright_now) / 6 : -(1 + (bright_now - want) / 6);
            amoled_brightness((uint8_t)bright_now);
        }

        int64_t spent = absolute_time_diff_us(frame_start, get_absolute_time()) / 1000;
        int wait = pet_frame_ms() - (int)spent;
        if (wait > 0) sleep_ms(wait);
    }
}
