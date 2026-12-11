#ifndef SOUNDS_H
#define SOUNDS_H

typedef enum {
    SFX_HELLO, SFX_HAPPY, SFX_COO, SFX_SURPRISE, SFX_HUNGRY, SFX_CHOMP, SFX_YUMMY,
    SFX_BURP, SFX_NO_THANKS, SFX_PURR, SFX_GIGGLE, SFX_SNEEZE, SFX_GROWL, SFX_DIZZY,
    SFX_YAWN, SFX_SNORE, SFX_LEVEL_UP, SFX_HATCH, SFX_CRACK, SFX_PEEKABOO, SFX_WHERE,
    SFX_DANCE, SFX_LULLABY, SFX_CALL, SFX_WHEE, SFX_HMM, SFX_BOOP, SFX_OUCH, SFX_CALM,
} sfx_t;

void sfx_set_pitch(float p);   // voice changes as the dino grows
void sfx_play(sfx_t id);
void sfx_talk(int syllables);  // dino "answers" with the same number of syllables

#endif
