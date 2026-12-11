#include "input.h"
#include "config.h"
#include "audio.h"
#include "drivers/touch.h"
#include "buttons.h"
#include "QMI8658.h"
#include "pico/stdlib.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint32_t now_ms(void) { return to_ms_since_boot(get_absolute_time()); }

// ------------------------------------------------------------ touch
static bool t_down = false;
static int t_sx, t_sy, t_px, t_py;
static uint32_t t_start;
static float t_path;
static bool t_long_fired;
static uint32_t tap_times[4];   // the last few quick taps
static uint32_t last_touch_ms = 0, last_bump_ms = 0;   // touching or knocking makes noise in the mic
static int tap_n = 0;

static void touch_step(input_t *in) {
    int x, y;
    bool now = touch_read(&x, &y);
    in->touching = now;
    in->stroke = 0;
    if (now) {
        if (x < 0) x = 0;
        if (x >= 368) x = 367;
        if (y < 0) y = 0;
        if (y >= 448) y = 447;
        in->tx = x; in->ty = y;
        if (!t_down) {
            t_down = true; t_sx = t_px = x; t_sy = t_py = y;
            t_start = now_ms(); t_path = 0; t_long_fired = false;
        } else {
            float d = sqrtf((float)((x - t_px) * (x - t_px) + (y - t_py) * (y - t_py)));
            if (d < 120) { t_path += d; in->stroke = d; }   // ignore glitches
            t_px = x; t_py = y;
        }
        if (!t_long_fired && t_path < 40 && now_ms() - t_start > 900) {
            in->long_press = true;
            t_long_fired = true;
        }
        in->any = true;
        last_touch_ms = now_ms();
    } else if (t_down) {
        last_touch_ms = now_ms();
        t_down = false;
        uint32_t dur = now_ms() - t_start;
        if (t_path < 30 && dur < 450) {
            in->tap = true; in->tap_x = t_sx; in->tap_y = t_sy;
            uint32_t n = now_ms();
            if (tap_n && n - tap_times[tap_n - 1] > 700) tap_n = 0;
            if (tap_n == 4) { memmove(tap_times, tap_times + 1, 3 * sizeof(tap_times[0])); tap_n = 3; }
            tap_times[tap_n++] = n;   // keep the latest 4, so a quick burst always counts
            if (tap_n == 4 && n - tap_times[0] < 1800) { in->tickle = true; tap_n = 0; }
        }
    }
}

// ------------------------------------------------------------ motion
static float g_lp[3] = {0, -1, 0};
static float shake_e = 0, rock_e = 0;
static bool imu_ok = false;

static void imu_step(input_t *in, float dt) {
    if (!imu_ok) return;
    short ra[3], rg[3];
    QMI8658_read_xyz_raw(ra, rg, NULL);
    const int ax_i[3] = {IMU_AXIS_X, IMU_AXIS_Y, IMU_AXIS_Z};
    const int sg[3] = {IMU_SIGN_X, IMU_SIGN_Y, IMU_SIGN_Z};
    float a[3], gyro = 0;
    for (int i = 0; i < 3; i++) {
        a[i] = sg[i] * ra[ax_i[i]] / 4096.0f;      // +-8 g range
        float gv = rg[i] / 64.0f;                   // +-512 dps range
        gyro += gv * gv;
    }
    gyro = sqrtf(gyro);
    float dyn = 0;
    for (int i = 0; i < 3; i++) {
        g_lp[i] += (a[i] - g_lp[i]) * (dt * 6.0f > 1 ? 1 : dt * 6.0f);
        float d = a[i] - g_lp[i];
        dyn += d * d;
    }
    dyn = sqrtf(dyn);
    float thr = 0.55f * SHAKE_SENSITIVITY_X10 / 10.0f;
    if (dyn > thr) shake_e += (dyn - thr) * 2.0f;
    shake_e *= expf(-dt * 1.5f);
    if (shake_e > 3) shake_e = 3;
    in->shake_level = shake_e / 3.0f;
    in->shake = shake_e > 1.6f;

    if (gyro > 12 && gyro < 160 && dyn < thr) rock_e += dt * 0.6f;
    else rock_e -= dt * 0.4f;
    if (rock_e < 0) rock_e = 0;
    if (rock_e > 1) rock_e = 1;
    in->rock = rock_e;

    in->gx = g_lp[0]; in->gy = g_lp[1]; in->gz = g_lp[2];
    in->face_down = g_lp[2] < -0.75f;
    in->upside_down = g_lp[1] > 0.65f;
    if (dyn > 0.25f || gyro > 25) in->any = true;
    if (dyn > 0.6f) last_bump_ms = now_ms();

#if DEBUG_SERIAL
    static int cnt = 0;
    if (++cnt % 25 == 0)
        printf("imu g=(%.2f %.2f %.2f) dyn=%.2f gyro=%.0f shake=%.2f rock=%.2f\n",
               g_lp[0], g_lp[1], g_lp[2], dyn, gyro, shake_e, rock_e);
#endif
}

// ------------------------------------------------------------ microphone
// Speech: a "burst" is a stretch of 10 ms blocks above the threshold; each burst is a syllable.
// Claps are found separately: a very steep rise (x3 within one block) that dies away again
// within 150 ms. That also works when claps follow so fast that their echoes overlap.
static float floor_lvl = 60;
static int above_run = 0, quiet_run = 0, burst_len = 0;
static bool in_burst = false, burst_has_clap = false;
static int syllables = 0, claps = 0;
static uint32_t last_burst_end = 0, last_clap = 0;
static bool utter_open = false;
static int busy_hold = 0;
static float prev1 = 1e9f, prev2 = 1e9f;   // the two blocks before this one
static int clap_cand = -1;                  // blocks since a possible clap started, -1 = none
static float clap_cand_peak = 0;
static uint32_t last_onset = 0;

#define CLAP_DECAY_BLOCKS 10   // a clap has to fade within 100 ms
#define CLAP_SEQ_END_MS 1100   // a clap sequence ends after this much time without a clap

static void mic_step(input_t *in) {
    uint16_t blk[64];
    int n = audio_mic_blocks(blk, 64);
    bool busy = audio_busy();
    if (busy) busy_hold = 20;
    float loud = 0;
    for (int i = 0; i < n; i++) {
        float lv = blk[i];
        if (busy || busy_hold > 0) {      // do not listen to ourselves
            if (busy_hold > 0) busy_hold--;
            in_burst = false; above_run = quiet_run = 0;
            clap_cand = -1; prev1 = prev2 = 1e9f;   // no clap can start from our own sound
            continue;
        }
        float thr = floor_lvl * MIC_SENSITIVITY_X10 / 10.0f + 40.0f;
        if (lv < floor_lvl * 1.6f) floor_lvl += 0.02f * (lv - floor_lvl);
        else floor_lvl += 0.0008f * (lv - floor_lvl);
        if (floor_lvl < 15) floor_lvl = 15;
        float rel = lv / thr;
        if (rel > loud) loud = rel;
        uint32_t t_ms = now_ms();

        // ---- claps
        float base = prev1 < prev2 ? prev1 : prev2;
        bool quiet_hands = t_ms - last_touch_ms > 300 && t_ms - last_bump_ms > 300;
        if (clap_cand < 0 && quiet_hands && lv > thr * CLAP_SENSITIVITY_X10 / 10.0f &&
            lv > 3.0f * base && t_ms - last_onset > 100) {
            clap_cand = 0; clap_cand_peak = lv; last_onset = t_ms;
        } else if (clap_cand >= 0) {
            clap_cand++;
            bool rising_late = lv > clap_cand_peak && clap_cand > 2;   // a clap is loudest at once
            if (lv > clap_cand_peak) clap_cand_peak = lv;
            if (rising_late) {
#if DEBUG_SERIAL
                printf("mic: not a clap (gets louder)\n");
#endif
                clap_cand = -1;
                if (in_burst && !utter_open && !claps) in->heard = true;
            } else if (lv < clap_cand_peak * 0.3f) {        // died away quickly: a clap
                claps++; last_clap = t_ms; clap_cand = -1;
                if (in_burst) burst_has_clap = true;
                if (claps == 1 && !utter_open) in->heard = true;
#if DEBUG_SERIAL
                printf("mic: clap %d (peak %.0f, threshold %.0f)\n", claps, clap_cand_peak, thr);
#endif
            } else if (clap_cand > CLAP_DECAY_BLOCKS) {   // still loud: speech or music
#if DEBUG_SERIAL
                printf("mic: not a clap (too long)\n");
#endif
                clap_cand = -1;
                if (in_burst && !utter_open && !claps) in->heard = true;   // it was someone talking
            }
        }
        prev2 = prev1; prev1 = lv;

        // ---- speech
        if (!in_burst) {
            if (lv > thr) {
                if (++above_run >= 3) {
                    in_burst = true; burst_len = above_run; quiet_run = 0;
                    burst_has_clap = claps > 0 && t_ms - last_clap < 200;
                    if (!utter_open && !claps && clap_cand < 0) in->heard = true;
                }
            } else above_run = 0;
        } else {
            burst_len++;
            if (lv < thr * 0.7f) {
                if (++quiet_run >= 8) {
                    in_burst = false; above_run = 0;
                    if (!burst_has_clap) { syllables++; utter_open = true; }
                    last_burst_end = t_ms;
                }
            } else quiet_run = 0;
        }
    }
    in->loudness = loud > 1.5f ? 1.0f : loud / 1.5f;
    in->mic_muted = busy || busy_hold > 0;
#if DEBUG_SERIAL
    // microphone check: background level, threshold and loudest block, once a second
    static float dbg_peak = 0;
    static uint32_t dbg_next = 0;
    for (int i = 0; i < n; i++) if (blk[i] > dbg_peak) dbg_peak = blk[i];
    if (now_ms() >= dbg_next) {
        dbg_next = now_ms() + 1000;
        printf("mic floor=%.0f threshold=%.0f clap>%.0f peak=%.0f%s\n", floor_lvl,
               floor_lvl * MIC_SENSITIVITY_X10 / 10.0f + 40.0f,
               (floor_lvl * MIC_SENSITIVITY_X10 / 10.0f + 40.0f) * CLAP_SENSITIVITY_X10 / 10.0f,
               dbg_peak, in->mic_muted ? " (muted)" : "");
        dbg_peak = 0;
    }
#endif
    uint32_t t = now_ms();
    bool clapping = claps > 0 || clap_cand >= 0;
    // talking: answer after a pause, but not in the middle of a clap sequence
    if (utter_open && !clapping && !in_burst && t - last_burst_end > 700) {
        in->utterance = syllables;
        syllables = 0; utter_open = false; in->any = true;
    }
    if (claps && clap_cand < 0 && t - last_clap > CLAP_SEQ_END_MS) {
        if (claps == 1) in->loud_bang = true;
        else in->claps = claps;
#if DEBUG_SERIAL
        printf("mic: %d clap(s) -> %s\n", claps, claps >= 3 ? "dance" : claps == 2 ? "giggle" : "surprise");
#endif
        claps = 0; in->any = true;
        syllables = 0; utter_open = false;   // echoes of the claps are not talking
    }
    if (in->heard) in->any = true;
}

void input_init(void) {
    imu_ok = QMI8658_init() != 0;
    buttons_init();
}

void input_update(input_t *in, float dt) {
    bool keep_touch = in->touching;
    memset(in, 0, sizeof(*in));
    in->touching = keep_touch;
    touch_step(in);
    imu_step(in, dt);
    mic_step(in);
    in->volume_key = buttons_poll();
}
