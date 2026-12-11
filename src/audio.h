// Sound engine (runs on core 1): synthesised dino voice + microphone level meter.
#ifndef AUDIO_H
#define AUDIO_H
#include <stdbool.h>
#include <stdint.h>

enum { W_SINE, W_TRI, W_SQUARE, W_SAW, W_NOISE, W_REST };

typedef struct {
    uint8_t wave;
    uint16_t ms;
    uint16_t f0, f1;     // start/end frequency in Hz (noise: brightness)
    uint8_t vol;         // 0..255
    uint8_t vib;         // vibrato depth in percent
    uint8_t vib_hz;
    uint8_t am_hz;       // tremolo (purr / growl)
    uint8_t am_depth;    // percent
} seg_t;

#define SND_MAX_SEGS 64
typedef struct {
    seg_t s[SND_MAX_SEGS];
    int n;
} sound_t;

void audio_init(void);              // codec + core 1
void audio_set_volume(int percent); // codec output volume
void audio_play(const sound_t *s, float pitch);   // replaces what is playing
bool audio_busy(void);              // playing, or just finished (mic would hear itself)

// Microphone: 10 ms blocks of average level. Returns number of new blocks copied.
int audio_mic_blocks(uint16_t *dst, int max);

// sound builder helpers
void snd_clear(sound_t *s);
void snd_tone(sound_t *s, int wave, int ms, int f0, int f1, int vol);
void snd_vib(sound_t *s, int depth_pct, int hz);      // applies to the last segment
void snd_am(sound_t *s, int depth_pct, int hz);       // applies to the last segment
void snd_noise(sound_t *s, int ms, int bright_hz, int vol);
void snd_rest(sound_t *s, int ms);

#endif
