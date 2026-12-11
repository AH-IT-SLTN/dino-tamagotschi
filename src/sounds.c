// All dino sounds are synthesised - no sound files needed.
#include "sounds.h"
#include "audio.h"
#include <stdlib.h>

static float s_pitch = 1.0f;
static sound_t S;

void sfx_set_pitch(float p) { s_pitch = p; }

static int rnd(int a, int b) { return a + rand() % (b - a + 1); }

// musical note helper (MIDI number -> Hz)
static int note(int midi) {
    static const float base[12] = {261.63f, 277.18f, 293.66f, 311.13f, 329.63f, 349.23f,
                                   369.99f, 392.00f, 415.30f, 440.00f, 466.16f, 493.88f};
    int o = midi / 12 - 5;
    float f = base[midi % 12];
    while (o > 0) { f *= 2; o--; }
    while (o < 0) { f /= 2; o++; }
    return (int)f;
}

static void melody(const signed char *notes, const unsigned char *beats, int n, int beat_ms, int wave, int vol) {
    for (int i = 0; i < n; i++) {
        if (notes[i] < 0) { snd_rest(&S, beats[i] * beat_ms); continue; }
        int f = note(notes[i]);
        snd_tone(&S, wave, beats[i] * beat_ms - 25, f, f, vol);
        snd_rest(&S, 25);
    }
}

static void chirp(int ms, int f0, int f1, int vol) {
    snd_tone(&S, W_TRI, ms, f0, f1, vol);
    snd_vib(&S, 3, 18);
}

void sfx_talk(int syl) {
    snd_clear(&S);
    if (syl < 1) syl = 1;
    if (syl > 8) syl = 8;
    int base = rnd(480, 620);
    for (int i = 0; i < syl; i++) {
        int f0 = base + rnd(-120, 160), f1 = f0 + rnd(-200, 220);
        chirp(rnd(110, 190), f0, f1, 200);
        snd_rest(&S, rnd(50, 110));
    }
    if (rand() & 1) chirp(220, base + 100, base + 400, 190);   // a happy question at the end
    audio_play(&S, s_pitch);
}

void sfx_play(sfx_t id) {
    snd_clear(&S);
    switch (id) {
    case SFX_HELLO:
        chirp(120, 500, 800, 200); snd_rest(&S, 40); chirp(200, 650, 1100, 210);
        break;
    case SFX_HAPPY:
        chirp(90, 700, 1000, 200); snd_rest(&S, 30); chirp(90, 800, 1200, 200); snd_rest(&S, 30);
        chirp(160, 900, 1400, 210);
        break;
    case SFX_COO:
        snd_tone(&S, W_SINE, 380, 520, 420, 190); snd_vib(&S, 4, 6);
        snd_tone(&S, W_SINE, 300, 420, 560, 170);
        break;
    case SFX_SURPRISE:
        chirp(70, 500, 520, 160); chirp(220, 520, 1300, 220);
        break;
    case SFX_HUNGRY:   // "mmm mmm" plus a rumbling tummy
        snd_tone(&S, W_TRI, 260, 330, 300, 180); snd_vib(&S, 6, 7); snd_rest(&S, 80);
        snd_tone(&S, W_TRI, 360, 340, 280, 180); snd_vib(&S, 6, 7); snd_rest(&S, 120);
        snd_noise(&S, 500, 140, 220); snd_am(&S, 70, 9);
        break;
    case SFX_CHOMP:
        for (int i = 0; i < 3; i++) { snd_noise(&S, 70, 2500, 230); snd_tone(&S, W_SQUARE, 40, 180, 120, 120); snd_rest(&S, 110); }
        break;
    case SFX_YUMMY:
        snd_tone(&S, W_SINE, 450, 380, 640, 210); snd_vib(&S, 6, 8);
        chirp(220, 700, 1050, 200);
        break;
    case SFX_BURP:
        snd_tone(&S, W_SAW, 420, 130, 85, 230); snd_am(&S, 45, 22);
        snd_noise(&S, 120, 400, 120);
        break;
    case SFX_NO_THANKS:
        chirp(170, 520, 420, 190); snd_rest(&S, 60); chirp(240, 460, 330, 190);
        break;
    case SFX_PURR:
        snd_tone(&S, W_SAW, 1400, 95, 90, 170); snd_am(&S, 85, 24);
        snd_tone(&S, W_SAW, 900, 92, 98, 150); snd_am(&S, 85, 24);
        break;
    case SFX_GIGGLE:
        for (int i = 0; i < 6; i++) { int f = 1100 - i * 70; chirp(70, f, f + 180, 200); snd_rest(&S, 45); }
        break;
    case SFX_SNEEZE:
        chirp(260, 420, 620, 170); snd_rest(&S, 120); chirp(320, 450, 760, 180); snd_rest(&S, 90);
        snd_noise(&S, 260, 5000, 255); snd_tone(&S, W_TRI, 140, 700, 300, 150);
        break;
    case SFX_GROWL:   // cartoon "grrr", not scary
        snd_tone(&S, W_SAW, 900, 150, 120, 200); snd_am(&S, 60, 28);
        snd_rest(&S, 80);
        snd_tone(&S, W_SAW, 400, 170, 110, 190); snd_am(&S, 60, 30);
        break;
    case SFX_DIZZY:
        snd_tone(&S, W_SINE, 1200, 600, 400, 190); snd_vib(&S, 25, 5);
        break;
    case SFX_YAWN:
        snd_tone(&S, W_SINE, 700, 300, 520, 170); snd_vib(&S, 2, 5);
        snd_tone(&S, W_SINE, 900, 520, 240, 160);
        snd_noise(&S, 300, 900, 70);
        break;
    case SFX_SNORE:
        snd_noise(&S, 900, 220, 70); snd_am(&S, 50, 3); snd_rest(&S, 500);
        snd_tone(&S, W_SINE, 700, 260, 300, 50);
        break;
    case SFX_LEVEL_UP: {
        static const signed char n[] = {60, 64, 67, 72, -1, 67, 72};
        static const unsigned char b[] = {1, 1, 1, 2, 1, 1, 4};
        melody(n, b, 7, 110, W_SQUARE, 150);
        break;
    }
    case SFX_CRACK:
        snd_noise(&S, 60, 6000, 230); snd_rest(&S, 70); snd_noise(&S, 40, 6000, 200);
        break;
    case SFX_HATCH:
        snd_noise(&S, 120, 6000, 240); snd_rest(&S, 160);
        chirp(160, 900, 1300, 200); snd_rest(&S, 60); chirp(260, 1000, 1600, 210);
        break;
    case SFX_PEEKABOO:
        chirp(120, 500, 600, 170); snd_rest(&S, 60); chirp(380, 450, 1200, 230);
        snd_rest(&S, 60); for (int i = 0; i < 4; i++) { chirp(60, 1000 - i * 60, 1150 - i * 60, 190); snd_rest(&S, 40); }
        break;
    case SFX_WHERE:
        chirp(200, 600, 500, 160); snd_rest(&S, 120); chirp(260, 500, 700, 160);
        break;
    case SFX_DANCE: {
        static const signed char n[] = {67, 71, 74, 71, 72, 69, 67, -1, 67, 71, 74, 79, 78, 74, 76};
        static const unsigned char b[] = {1, 1, 1, 1, 2, 1, 2, 1, 1, 1, 1, 1, 1, 1, 3};
        melody(n, b, 15, 140, W_SQUARE, 120);
        break;
    }
    case SFX_LULLABY: {   // Brahms' lullaby (public domain), soft
        static const signed char n[] = {64, 64, 67, 64, 64, 67, 64, 67, 72, 71, 69, 69, 67,
                                        62, 64, 65, 62, 62, 64, 65, 62, 65, 71, 69, 67, 71, 72};
        static const unsigned char b[] = {1, 1, 4, 1, 1, 4, 1, 1, 2, 2, 2, 2, 4,
                                          1, 1, 2, 2, 1, 1, 4, 1, 1, 1, 1, 2, 2, 6};
        melody(n, b, 27, 260, W_SINE, 120);
        break;
    }
    case SFX_CALL:
        chirp(140, 600, 900, 200); snd_rest(&S, 90); chirp(140, 600, 900, 200); snd_rest(&S, 90);
        chirp(260, 650, 1150, 210);
        break;
    case SFX_WHEE:
        chirp(500, 500, 1500, 210);
        break;
    case SFX_HMM:
        snd_tone(&S, W_SINE, 380, 300, 340, 160); snd_vib(&S, 3, 6);
        break;
    case SFX_BOOP:
        chirp(110, 900, 1300, 190);
        break;
    case SFX_OUCH:
        chirp(110, 1100, 700, 200); snd_rest(&S, 40); chirp(160, 800, 500, 180);
        break;
    case SFX_CALM:
        snd_tone(&S, W_SINE, 500, 500, 380, 150); snd_vib(&S, 3, 5);
        break;
    }
    audio_play(&S, s_pitch);
}
