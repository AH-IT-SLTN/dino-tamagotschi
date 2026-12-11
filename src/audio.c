#include "audio.h"
#include <math.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/flash.h"
#include "pico/sync.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "DEV_Config.h"
#include "es8311.h"
#include "audio_pio.pio.h"

#define SR 24000
#define PA_CTRL_PIN 19

// ------------------------------------------------------------ shared state
static critical_section_t s_lock;
static sound_t s_pending;
static float s_pending_pitch = 1.0f;
static volatile uint32_t s_req_seq = 0;
static volatile uint32_t s_busy_until_ms = 0;
static volatile bool s_playing = false;

#define MIC_RING 128
static volatile uint16_t s_mic_ring[MIC_RING];
static volatile uint32_t s_mic_w = 0;
static uint32_t s_mic_r = 0;

// ------------------------------------------------------------ builder
void snd_clear(sound_t *s) { s->n = 0; }

static seg_t *add(sound_t *s) {
    if (s->n >= SND_MAX_SEGS) return NULL;
    seg_t *g = &s->s[s->n++];
    memset(g, 0, sizeof(*g));
    return g;
}

void snd_tone(sound_t *s, int wave, int ms, int f0, int f1, int vol) {
    seg_t *g = add(s);
    if (!g) return;
    g->wave = (uint8_t)wave; g->ms = (uint16_t)ms; g->f0 = (uint16_t)f0; g->f1 = (uint16_t)f1;
    g->vol = (uint8_t)(vol > 255 ? 255 : vol);
}
void snd_vib(sound_t *s, int depth, int hz) { if (s->n) { s->s[s->n - 1].vib = (uint8_t)depth; s->s[s->n - 1].vib_hz = (uint8_t)hz; } }
void snd_am(sound_t *s, int depth, int hz) { if (s->n) { s->s[s->n - 1].am_depth = (uint8_t)depth; s->s[s->n - 1].am_hz = (uint8_t)hz; } }
void snd_noise(sound_t *s, int ms, int bright, int vol) { snd_tone(s, W_NOISE, ms, bright, bright, vol); }
void snd_rest(sound_t *s, int ms) { snd_tone(s, W_REST, ms, 0, 0, 0); }

// ------------------------------------------------------------ API (core 0)
void audio_play(const sound_t *s, float pitch) {
    critical_section_enter_blocking(&s_lock);
    memcpy(&s_pending, s, sizeof(sound_t));
    s_pending_pitch = pitch;
    s_req_seq++;
    critical_section_exit(&s_lock);
}

bool audio_busy(void) {
    return s_playing || (to_ms_since_boot(get_absolute_time()) < s_busy_until_ms);
}

int audio_mic_blocks(uint16_t *dst, int max) {
    uint32_t w = s_mic_w;
    if (w - s_mic_r > MIC_RING) s_mic_r = w - MIC_RING;
    int n = 0;
    while (s_mic_r != w && n < max) dst[n++] = s_mic_ring[(s_mic_r++) % MIC_RING];
    return n;
}

void audio_set_volume(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    es8311_voice_volume_set(percent);
}

// ------------------------------------------------------------ synthesis (core 1)
static float s_sine[1024];

// PolyBLEP: smooths the jumps of square and saw waves so their overtones do not
// fold back below 12 kHz as harsh, unrelated tones (aliasing).
static inline float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

static inline float wave_at(int wave, float ph, float dt) {
    switch (wave) {
    case W_SINE: return s_sine[(int)(ph * 1024.0f) & 1023];
    case W_TRI: return ph < 0.5f ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph);
    case W_SQUARE: {
        float ph2 = ph + 0.5f; if (ph2 >= 1.0f) ph2 -= 1.0f;
        float v = (ph < 0.5f ? 1.0f : -1.0f) + blep(ph, dt) - blep(ph2, dt);
        return v * 0.6f;
    }
    case W_SAW: return (2.0f * ph - 1.0f - blep(ph, dt)) * 0.7f;
    default: return 0.0f;
    }
}

static uint32_t s_rng = 0x12345678u;
static inline float noise(void) {
    s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5;
    return (float)(int32_t)s_rng * (1.0f / 2147483648.0f);
}

static void pio_setup(void) {
    PIO p1 = pico_audio.pio_1, p2 = pico_audio.pio_2;
    // MCLK
    pio_sm_claim(p1, PICO_AUDIO_SM_MCLK);
    uint off = pio_add_program(p1, &mclk_pio_program);
    mclk_pio_program_init(p1, PICO_AUDIO_SM_MCLK, off, PICO_AUDIO_MCLK);
    // 5 PIO cycles per MCLK period; a whole-number divider keeps MCLK free of jitter
    uint32_t sys = clock_get_hz(clk_sys), per = (uint32_t)PICO_MCLK_FREQ * 5u;
    if (sys % per == 0) pio_sm_set_clkdiv_int_frac(p1, PICO_AUDIO_SM_MCLK, (uint16_t)(sys / per), 0);
    else pio_sm_set_clkdiv(p1, PICO_AUDIO_SM_MCLK, (float)sys / (float)per);   // fallback
    pio_sm_set_enabled(p1, PICO_AUDIO_SM_MCLK, true);
    // mic in
    pio_sm_claim(p1, PICO_AUDIO_SM_DIN);
    off = pio_add_program(p1, &read_pio_program);
    read_pio_program_init(p1, PICO_AUDIO_SM_DIN, off, PICO_AUDIO_DIN, PICO_AUDIO_LRCLK);
    pio_sm_set_clkdiv(p1, PICO_AUDIO_SM_DIN, 1.0f);
    pio_sm_set_enabled(p1, PICO_AUDIO_SM_DIN, true);
    // speaker out
    pio_sm_claim(p2, PICO_AUDIO_SM_DOUT);
    off = pio_add_program(p2, &audio_pio_program);
    audio_pio_program_init(p2, PICO_AUDIO_SM_DOUT, off, PICO_AUDIO_DOUT, PICO_AUDIO_LRCLK);
    pio_sm_set_clkdiv(p2, PICO_AUDIO_SM_DOUT, 1.0f);
    pio_sm_set_enabled(p2, PICO_AUDIO_SM_DOUT, true);
}

static void core1_main(void) {
    flash_safe_execute_core_init();   // allow core 0 to pause us while writing flash
    for (int i = 0; i < 1024; i++) s_sine[i] = sinf(2.0f * (float)M_PI * i / 1024.0f);
    pio_setup();

    PIO pin = pico_audio.pio_1, pout = pico_audio.pio_2;
    sound_t cur;
    float pitch = 1.0f;
    int seg = 0, seg_n = 0;          // index / number of segments
    uint32_t seq_seen = 0;
    uint32_t t = 0, T = 0;           // samples in current segment
    float ph = 0, vph = 0, aph = 0, lp = 0, noise_a = 0.3f;
    uint32_t preroll = 0;
    uint32_t pa_off_countdown = 0;
    bool active = false;

    float dc_l = 0, dc_r = 0;
    uint32_t acc_l = 0, acc_r = 0, nblk = 0;

    while (true) {
        // new request?
        if (s_req_seq != seq_seen) {
            critical_section_enter_blocking(&s_lock);
            memcpy(&cur, &s_pending, sizeof(sound_t));
            pitch = s_pending_pitch;
            seq_seen = s_req_seq;
            critical_section_exit(&s_lock);
            seg = 0; seg_n = cur.n; t = 0;
            T = seg_n ? (uint32_t)cur.s[0].ms * (SR / 1000) : 0;
            if (!gpio_get(PA_CTRL_PIN)) { gpio_put(PA_CTRL_PIN, 1); preroll = SR / 30; }
            active = seg_n > 0;
            s_playing = active;
        }

        float out = 0.0f;
        if (preroll) {
            preroll--;
        } else if (active) {
            const seg_t *g = &cur.s[seg];
            float x = (float)t / (float)(T ? T : 1);
            if (g->wave != W_REST) {
                float f = ((float)g->f0 + ((float)g->f1 - (float)g->f0) * x) * pitch;
                if (g->vib) {
                    vph += (float)g->vib_hz / SR; if (vph >= 1.0f) vph -= 1.0f;
                    f *= 1.0f + (float)g->vib * 0.01f * s_sine[(int)(vph * 1024.0f) & 1023];
                }
                float v;
                if (g->wave == W_NOISE) {
                    if (t == 0) noise_a = 1.0f - expf(-2.0f * (float)M_PI * f / SR);
                    lp += noise_a * (noise() - lp);
                    v = lp * 1.6f;
                } else {
                    float dt = f / SR;
                    if (dt > 0.45f) dt = 0.45f;
                    ph += dt; if (ph >= 1.0f) ph -= (int)ph;
                    v = wave_at(g->wave, ph, dt);
                }
                // envelope: short attack / release so segments do not click
                uint32_t att = SR / 200, rel = SR / 60;
                if (rel > T / 3) rel = T / 3;
                if (att > T / 3) att = T / 3;
                float env = 1.0f;
                if (t < att) env = (float)t / (float)(att ? att : 1);
                else if (T - t < rel) env = (float)(T - t) / (float)(rel ? rel : 1);
                if (g->am_depth) {
                    aph += (float)g->am_hz / SR; if (aph >= 1.0f) aph -= 1.0f;
                    env *= 1.0f - (float)g->am_depth * 0.01f * (0.5f + 0.5f * s_sine[(int)(aph * 1024.0f) & 1023]);
                }
                out = v * env * (float)g->vol * (1.0f / 255.0f);
            }
            if (++t >= T) {
                t = 0;
                if (++seg >= seg_n) {
                    active = false;
                    s_playing = false;
                    s_busy_until_ms = to_ms_since_boot(get_absolute_time()) + 250;
                    pa_off_countdown = SR;   // amplifier off after 1 s of silence
                } else {
                    T = (uint32_t)cur.s[seg].ms * (SR / 1000);
                }
            }
        } else if (pa_off_countdown) {
            if (--pa_off_countdown == 0) gpio_put(PA_CTRL_PIN, 0);
        }

        int32_t smp = (int32_t)(out * 26000.0f);
        if (smp > 32767) smp = 32767;
        if (smp < -32768) smp = -32768;
        uint32_t word = ((uint32_t)(uint16_t)smp << 16) | (uint16_t)smp;
        // The TX FIFO holds 8 frames, so we stay up to 8 samples ahead of the codec and a
        // slow sample never makes the PIO start a frame late (which garbles the sound).
        pio_sm_put_blocking(pout, PICO_AUDIO_SM_DOUT, word);

        // microphone: take whatever has arrived, never wait for it
        while (!pio_sm_is_rx_fifo_empty(pin, PICO_AUDIO_SM_DIN)) {
            uint32_t in = pio_sm_get(pin, PICO_AUDIO_SM_DIN);
            float l = (float)(int16_t)(in >> 16), r = (float)(int16_t)(in & 0xFFFF);
            dc_l += 0.002f * (l - dc_l);
            dc_r += 0.002f * (r - dc_r);
            acc_l += (uint32_t)fabsf(l - dc_l);
            acc_r += (uint32_t)fabsf(r - dc_r);
            if (++nblk >= SR / 100) {
                uint32_t m = (acc_l > acc_r ? acc_l : acc_r) / nblk;
                s_mic_ring[s_mic_w % MIC_RING] = (uint16_t)(m > 65535 ? 65535 : m);
                s_mic_w++;
                acc_l = acc_r = 0;
                nblk = 0;
            }
        }
    }
}

void audio_init(void) {
    critical_section_init(&s_lock);
    gpio_init(PA_CTRL_PIN);
    gpio_set_dir(PA_CTRL_PIN, GPIO_OUT);
    gpio_put(PA_CTRL_PIN, 0);

    es8311_init(pico_audio);
    es8311_sample_frequency_config(pico_audio.mclk_freq, pico_audio.sample_freq);
    es8311_microphone_config();
    es8311_voice_volume_set(pico_audio.volume);
    es8311_microphone_gain_set(pico_audio.mic_gain);
    multicore_launch_core1(core1_main);
}
