#include "input.h"
#include "config.h"
#include "audio.h"
#include "drivers/touch.h"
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
    } else if (t_down) {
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

#if DEBUG_SERIAL
    static int cnt = 0;
    if (++cnt % 25 == 0)
        printf("imu g=(%.2f %.2f %.2f) dyn=%.2f gyro=%.0f shake=%.2f rock=%.2f\n",
               g_lp[0], g_lp[1], g_lp[2], dyn, gyro, shake_e, rock_e);
#endif
}

// ------------------------------------------------------------ microphone
static float floor_lvl = 60;
static int above_run = 0, quiet_run = 0, burst_len = 0;
static bool in_burst = false;
static float burst_peak = 0;
static int syllables = 0, claps = 0;
static uint32_t last_burst_end = 0, last_clap = 0;
static bool utter_open = false;
static int busy_hold = 0;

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
            continue;
        }
        float thr = floor_lvl * MIC_SENSITIVITY_X10 / 10.0f + 40.0f;
        if (lv < floor_lvl * 1.6f) floor_lvl += 0.02f * (lv - floor_lvl);
        else floor_lvl += 0.0008f * (lv - floor_lvl);
        if (floor_lvl < 15) floor_lvl = 15;
        float rel = lv / thr;
        if (rel > loud) loud = rel;

        if (!in_burst) {
            if (lv > thr) {
                if (++above_run >= 3) {
                    in_burst = true; burst_len = above_run; burst_peak = lv; quiet_run = 0;
                    if (!utter_open && now_ms() - last_clap > 900) in->heard = true;
                }
            } else above_run = 0;
        } else {
            burst_len++;
            if (lv > burst_peak) burst_peak = lv;
            if (lv < thr * 0.7f) {
                if (++quiet_run >= 8) {
                    in_burst = false; above_run = 0;
                    int len = burst_len - quiet_run;
                    if (len <= 14 && burst_peak > thr * 3.0f) {
                        claps++; last_clap = now_ms();
                    } else {
                        syllables++; utter_open = true;
                    }
                    last_burst_end = now_ms();
                }
            } else quiet_run = 0;
        }
    }
    in->loudness = loud > 1.5f ? 1.0f : loud / 1.5f;
    uint32_t t = now_ms();
    if (utter_open && !in_burst && t - last_burst_end > 700) {
        in->utterance = syllables;
        syllables = 0; utter_open = false; in->any = true;
    }
    if (claps && !in_burst && t - last_clap > 900) {
        if (claps == 1 && !utter_open) in->loud_bang = true;
        else in->claps = claps;
        claps = 0; in->any = true;
    }
    if (in->heard) in->any = true;
}

void input_init(void) {
    imu_ok = QMI8658_init() != 0;
}

void input_update(input_t *in, float dt) {
    bool keep_touch = in->touching;
    memset(in, 0, sizeof(*in));
    in->touching = keep_touch;
    touch_step(in);
    imu_step(in, dt);
    mic_step(in);
}
