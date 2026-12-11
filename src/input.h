// Turns raw touch, motion and microphone data into events the dino understands.
#ifndef INPUT_H
#define INPUT_H
#include <stdbool.h>

typedef struct {
    // touch
    bool touching;
    int tx, ty;            // current finger position
    bool tap;              // short tap released this frame
    int tap_x, tap_y;
    bool tickle;           // 4+ quick taps
    float stroke;          // pixels the finger moved this frame (petting)
    bool long_press;       // finger held still > 0.9 s (fires once)
    // motion (in g, screen coordinates: +x right, +y down, +z out of screen)
    float gx, gy, gz;      // smoothed gravity direction
    bool shake;            // strong shaking right now
    float shake_level;     // 0..1
    float rock;            // gentle rocking / carrying 0..1
    bool face_down, upside_down;
    // sound
    bool heard;            // a new sound started
    float loudness;        // 0..1 relative to the threshold
    int utterance;         // >0: someone finished talking, number of syllables
    int claps;             // >0: a clap sequence ended, number of claps
    bool loud_bang;        // single very loud short sound
    bool mic_muted;        // not listening right now (the dino itself is making a sound)
    // buttons
    int volume_key;        // +1 PWR short press, -1 BOOT press
    // any interaction this frame (for boredom / dimming)
    bool any;
} input_t;

void input_init(void);
void input_update(input_t *in, float dt);

#endif
