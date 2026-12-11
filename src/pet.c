// The dino's brain: needs, moods and reactions.
#include "pet.h"
#include "config.h"
#include "face.h"
#include "fx.h"
#include "gfx.h"
#include "save.h"
#include "sounds.h"
#include "audio.h"
#include "drivers/rtc.h"
#include "AXP2101.h"
#include "pico/stdlib.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    ST_EGG, ST_HATCHING, ST_IDLE, ST_LISTEN, ST_TALK, ST_SURPRISE, ST_DANCE, ST_FOOD_FLY, ST_EAT,
    ST_YUM, ST_REFUSE, ST_BURP, ST_PETTED, ST_HUG, ST_GIGGLE, ST_SNEEZE, ST_BOOP, ST_OUCH,
    ST_DIZZY, ST_ANGRY, ST_HIDE, ST_PEEKABOO, ST_UPSIDE, ST_CUDDLE, ST_YAWN, ST_SLEEP, ST_SLEEPY,
    ST_NAP, ST_WAKEUP, ST_CALL, ST_HUNGRY_ASK, ST_LEVELUP, ST_LOOKAROUND, ST_HMPH,
} state_t;

#define MOUTH_Y 360
#define BUBBLE_X 282
#define BUBBLE_Y 54

static save_t S;
static state_t st = ST_EGG;
static float st_time = 0;       // seconds in the current state
static int st_flag = 0;         // per-state helper
static face_t F, T;
static float now_s = 0;         // seconds since boot
static float last_interact = 0;
static bool night = false;
static float anger = 0;
static float next_blink = 2, blink_t = -1;
static float next_look = 1, look_x = 0, look_y = 0;
static float next_idle_act = 40, next_hungry_ask = 60, next_call = 0;
static int calls_made = 0;
static float bubble_until = 0;  // snack offered by tapping the mouth
static int bubble_food = FOOD_LEAF;
static int eat_food = FOOD_LEAF;
static int forced_snacks = 0;
static float pet_recent = 0;    // stroke pixels in the last moments
static float last_stroke = -10, last_purr = -10;
static float egg_wobble = 0, egg_kick = 0;
static float save_timer = 0, rtc_timer = 0, batt_timer = 0;
static bool clock_ok = false;   // the clock chip answered with a valid time
static uint32_t epoch_base = 0;  // UTC seconds since 2000 at epoch_base_s
static float epoch_base_s = 0;
static bool save_pending = false;
static int batt_pct = 100;
static bool charging = false;
static int talk_syllables = 0;
static int level_new_stage = 0;
static float growl_next = 0;
static bool was_face_down = false;
static float tongue_until = 0;
static float vol_icon_until = -10;   // show the volume symbol until then
static float mic_show = 0;           // smoothed microphone level for the symbol
static float mic_heard_until = -10;
static bool mic_muted = false;
static int pwr_presses = 0;          // quick PWR presses in a row (for the reset)
static float pwr_last = -10;
static uint8_t vol_before_presses = VOLUME_STEP_DEFAULT;

static float frand(float a, float b) { return a + (b - a) * (float)(rand() % 1000) / 1000.0f; }
// UTC seconds since 2000, or 0 when there is no working clock
static uint32_t epoch_now(void) { return clock_ok ? epoch_base + (uint32_t)(now_s - epoch_base_s) : 0; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

static void go(state_t s) { st = s; st_time = 0; st_flag = 0; }

static void stage_voice(void) {
    static const float p[4] = {1.5f, 1.45f, 1.15f, 0.82f};
    sfx_set_pitch(p[S.stage]);
}

static bool bubble_visible(void) {
    if (S.stage == STAGE_EGG) return false;
    if (st == ST_SLEEP || st == ST_NAP || st == ST_FOOD_FLY || st == ST_EAT || st == ST_HIDE ||
        st == ST_LEVELUP || st == ST_DIZZY || st == ST_ANGRY) return false;
    return S.hunger >= 35 || now_s < bubble_until;
}

static int volume_percent(void) {
    int v = night ? VOLUME_NIGHT : VOLUME_DAY;
    switch (S.volume_step) {
    case 0: return 0;
    case 1: v -= VOLUME_QUIET_CUT; break;
    case 3: v += VOLUME_LOUD_BOOST; break;
    default: break;
    }
    return v < 1 ? 1 : v > 100 ? 100 : v;
}

static void apply_volume(void) { audio_set_volume(volume_percent()); }

static void pick_bubble_food(void) {
    bubble_food = (rand() % 100 < 15) ? FOOD_COOKIE : rand() % FOOD_COOKIE;
}

// Writing flash pauses the sound core, so saving waits until the dino is quiet.
static void do_save(void) { save_pending = true; }

static void save_now(void) {
    save_pending = false;
    if (clock_ok) S.last_epoch = epoch_now();
    save_store(&S);
}

static void add_xp(int n) { S.xp += n; }
static void add_happy(float n) { S.happy = clampf(S.happy + n, 0, 100); }

static void read_clock(void) {
    rtc_time_t t;
    if (!rtc_get(&t)) return;
    clock_ok = true;
    epoch_base = rtc_epoch(&t);
    epoch_base_s = now_s;
    uint32_t local = rtc_local_from_utc(epoch_base);
    int m = (int)(local % 86400u / 60u);
    int bed = BEDTIME_HOUR * 60 + BEDTIME_MINUTE, wake = WAKEUP_HOUR * 60 + WAKEUP_MINUTE;
    night = bed > wake ? (m >= bed || m < wake) : (m >= bed && m < wake);
    // hatched while the clock was not working: start counting the days now
    if (S.stage != STAGE_EGG && !S.birth_epoch) S.birth_epoch = epoch_base;
    uint32_t day = local / 86400u;
    S.fav_food = (uint8_t)((day * 7 + S.birth_epoch) % FOOD_COOKIE);
}

void pet_clock_changed(void) {
    bool was_night = night;
    read_clock();
    if (!clock_ok) return;
    uint32_t now = epoch_now();
    // the clock went backwards: do not let saved times lie in the future
    if (S.birth_epoch > now) S.birth_epoch = now;
    if (S.last_epoch > now) S.last_epoch = now;
    rtc_timer = 10;
    if (was_night != night) apply_volume();
    do_save();
}

// ------------------------------------------------------------ init
static void new_save(uint8_t volume_step) {
    memset(&S, 0, sizeof(S));
    S.stage = STAGE_EGG;
    S.happy = 70;
    S.hunger = 20;
    S.volume_step = volume_step;
}

// Start over: a fresh egg. The clock and the volume setting stay.
static void reset_to_egg(void) {
    new_save(S.volume_step);
    S.last_epoch = epoch_now();
    read_clock();
    face_colors(S.stage);
    stage_voice();
    fx_clear();
    memset(&F, 0, sizeof(F));
    F.eye_open = 1; F.eye_scale = 1; F.pupil = 1;
    T = F;
    anger = 0; forced_snacks = 0; bubble_until = 0; calls_made = 0;
    egg_kick = 1;
    last_interact = now_s;
    pick_bubble_food();
    go(ST_EGG);
    sfx_play(SFX_COO);
    do_save();
    printf("dino: reset to a new egg\n");
}

void pet_init(void) {
    srand((unsigned)time_us_32());
    bool loaded = save_load(&S);
    if (!loaded) new_save(VOLUME_STEP_DEFAULT);
    if (S.volume_step > 3) S.volume_step = VOLUME_STEP_DEFAULT;   // older save without it
    read_clock();   // after loading: it sets the favourite food from the saved birthday
    if (!loaded) {
        S.last_epoch = epoch_now();
    } else if (clock_ok && S.last_epoch && epoch_now() > S.last_epoch) {
        // time passed while switched off: get a bit hungry, but never starving
        float mins = (float)(epoch_now() - S.last_epoch) / 60.0f;
        float inc = mins / HUNGER_MINUTES_ASLEEP * 60.0f;
        float cap = S.hunger > HUNGER_CAP_WHEN_OFF ? S.hunger : HUNGER_CAP_WHEN_OFF;
        S.hunger = clampf(S.hunger + inc, 0, cap);
    }
    face_colors(S.stage);
    stage_voice();
    apply_volume();
    memset(&F, 0, sizeof(F));
    F.eye_open = 1; F.eye_scale = 1; F.pupil = 1;
    T = F;
    pick_bubble_food();
    go(S.stage == STAGE_EGG ? ST_EGG : (night ? ST_SLEEP : ST_WAKEUP));
    last_interact = 0;
    printf("dino: stage %d hunger %.0f happy %.0f xp %lu night %d\n", S.stage, S.hunger, S.happy,
           (unsigned long)S.xp, night);
}

// ------------------------------------------------------------ face presets
static void base_face(face_t *f) {
    memset(f, 0, sizeof(*f));
    f->eye_open = 1; f->eye_scale = 1; f->pupil = 1;
    f->smile = 0.55f;
    f->look_x = look_x; f->look_y = look_y;
    f->bounce = 3.0f * sinf(now_s * 1.6f);   // breathing
    if (S.hunger >= 60) { f->smile = -0.25f; f->lid_angle = -0.35f; }
    if (S.happy < 25) { f->smile -= 0.2f; }
    f->eye_style = EYE_NORMAL;
    f->mouth_style = MOUTH_NORMAL;
}

static void happy_face(face_t *f) {
    base_face(f);
    f->eye_style = EYE_HAPPY; f->smile = 1; f->blush = 1; f->lid_angle = 0;
}

// ------------------------------------------------------------ interactions
static void feed_start(void) {
    eat_food = bubble_food;
    bubble_until = 0;
    go(ST_FOOD_FLY);
    sfx_play(SFX_SURPRISE);
}

static void on_tap(int x, int y) {
    add_happy(1);
    // the thought bubble with food
    if (bubble_visible() && x > 200 && y < 120) { feed_start(); return; }
    // nose
    if (abs(x - W / 2) < 65 && y > 262 && y < 335) {
        if (rand() % 3 == 0) { go(ST_SNEEZE); sfx_play(SFX_SNEEZE); }
        else { go(ST_BOOP); sfx_play(SFX_BOOP); }
        add_xp(1);
        return;
    }
    // eyes
    for (int s = -1; s <= 1; s += 2) {
        float dx = (x - (W / 2 + s * 96)) / 70.0f, dy = (y - 180) / 78.0f;
        if (dx * dx + dy * dy < 1.0f) { go(ST_OUCH); sfx_play(SFX_OUCH); return; }
    }
    // mouth: offer a snack
    if (abs(x - W / 2) < 100 && y > 330) {
        if (!bubble_visible()) { pick_bubble_food(); bubble_until = now_s + 8; }
        sfx_play(SFX_HMM);
        return;
    }
    // anywhere else: look there and giggle
    look_x = clampf((x - W / 2) / 150.0f, -1, 1);
    look_y = clampf((y - 180) / 180.0f, -1, 1);
    next_look = now_s + 2.5f;
    if (rand() % 2) { go(ST_GIGGLE); sfx_play(SFX_GIGGLE); }
    else { sfx_play(SFX_BOOP); fx_spawn(FX_HEART, (float)x, (float)y, 0, -60, 1.2f, 16); }
    add_xp(1);
}

static bool can_be_interrupted(void) {
    switch (st) {
    case ST_HATCHING: case ST_LEVELUP: case ST_FOOD_FLY: case ST_EAT: case ST_BURP: return false;
    default: return true;
    }
}

static bool asleep(void) { return st == ST_SLEEP || st == ST_NAP; }

// ------------------------------------------------------------ egg
static void egg_update(const input_t *in, float dt) {
    float before = S.hatch;
    if (in->tap) { S.hatch += 6; egg_kick = 1; }
    if (in->stroke > 0) { S.hatch += in->stroke * 0.03f; egg_kick = fmaxf(egg_kick, 0.4f); }
    if (in->heard) { S.hatch += 4; egg_kick = 0.8f; }
    if (in->utterance) S.hatch += 2.0f * in->utterance;
    if (in->rock > 0.2f) { S.hatch += dt * 3; egg_kick = fmaxf(egg_kick, 0.3f); }
    if (in->shake) egg_kick = 1;
    float p0 = before / HATCH_POINTS, p1 = S.hatch / HATCH_POINTS;
    if ((p0 < 0.3f && p1 >= 0.3f) || (p0 < 0.6f && p1 >= 0.6f) || (p0 < 0.85f && p1 >= 0.85f)) sfx_play(SFX_CRACK);
    else if (in->tap && rand() % 3 == 0) sfx_play(SFX_COO);
    egg_kick *= expf(-dt * 2.5f);
    egg_wobble = 0.05f * sinf(now_s * 2.0f) * 0.4f + egg_kick * 0.25f * sinf(now_s * 18.0f);
    if (S.hatch >= HATCH_POINTS) { go(ST_HATCHING); sfx_play(SFX_CRACK); }
}

// ------------------------------------------------------------ main update
void pet_update(const input_t *in, float dt) {
    now_s += dt;
    st_time += dt;

    // housekeeping
    if ((rtc_timer -= dt) <= 0) {
        rtc_timer = 10;
        bool was_night = night;
        read_clock();
        if (was_night != night) apply_volume();
    }
    if ((batt_timer -= dt) <= 0) {
        batt_timer = 30;
        if (AXP2101_IsBatteryConnect()) batt_pct = AXP2101_GetBatteryPercent();
        charging = AXP2101_IsCharging();
    }
    if ((save_timer += dt) > 300) { save_timer = 0; do_save(); }
    if (save_pending && !audio_busy()) save_now();

    // volume buttons: PWR = next step (wraps to off), BOOT = one step quieter
    if (in->volume_key > 0 && RESET_PRESSES > 0) {   // count quick PWR presses for the reset
        if (now_s - pwr_last > 1.0f) { pwr_presses = 0; vol_before_presses = S.volume_step; }
        pwr_presses++;
        pwr_last = now_s;
    }
    if (RESET_PRESSES > 0 && pwr_presses >= RESET_PRESSES) {
        pwr_presses = 0;
        S.volume_step = vol_before_presses;   // the presses also changed the volume: undo that
        apply_volume();
        vol_icon_until = 0;
        reset_to_egg();
    } else if (in->volume_key) {
        if (in->volume_key > 0) S.volume_step = (uint8_t)((S.volume_step + 1) % 4);
        else if (S.volume_step > 0) S.volume_step--;
        apply_volume();
        vol_icon_until = now_s + 1.8f;
        if (S.volume_step) sfx_play(SFX_BOOP);   // let you hear the new level
        do_save();
    }

    // microphone symbol
    mic_show = fmaxf(mic_show * expf(-dt * 4.0f), in->loudness);
    if (in->heard || in->loudness > 0.66f) mic_heard_until = now_s + 0.6f;
    mic_muted = in->mic_muted;

    if (in->any) last_interact = now_s;
    float idle_min = (now_s - last_interact) / 60.0f;

    // needs
    if (S.stage != STAGE_EGG) {
        float rate = 60.0f / ((asleep() ? HUNGER_MINUTES_ASLEEP : HUNGER_MINUTES_AWAKE) * 60.0f);
        S.hunger = clampf(S.hunger + rate * dt, 0, 100);
        S.happy = clampf(S.happy - dt / 180.0f, 0, 100);
    }
    anger = clampf(anger - dt * 6.0f, 0, 100);

    // ---------------- egg stage
    if (st == ST_EGG) { egg_update(in, dt); fx_update(dt); return; }
    if (st == ST_HATCHING) {
        egg_wobble = 0.25f * sinf(now_s * 25.0f);
        if (st_flag == 0 && st_time > 1.0f) { st_flag = 1; sfx_play(SFX_CRACK); }
        if (st_time > 2.4f) {
            S.stage = STAGE_BABY;
            S.birth_epoch = epoch_now();   // 0 without a clock: set once the clock works
            face_colors(S.stage);
            stage_voice();
            fx_burst(FX_SPARK, W / 2, 230, 14, 260, 14);
            fx_burst(FX_HEART, W / 2, 260, 6, 160, 18);
            sfx_play(SFX_HATCH);
            do_save();
            go(ST_PEEKABOO);
        }
        fx_update(dt);
        return;
    }

    // ---------------- strong events that interrupt almost anything
    if (in->shake && can_be_interrupted() && st != ST_DIZZY) {
        go(ST_DIZZY); sfx_play(SFX_DIZZY);
    }
    if (st == ST_DIZZY && in->shake) anger = clampf(anger + dt * 45.0f, 0, 100);

    if (in->face_down && !was_face_down && can_be_interrupted() && !asleep()) go(ST_HIDE);
    if (!in->face_down && was_face_down && st == ST_HIDE) { go(ST_PEEKABOO); sfx_play(SFX_PEEKABOO); add_xp(3); add_happy(5); }
    was_face_down = in->face_down;

    // petting
    if (in->stroke > 0) { pet_recent += in->stroke; last_stroke = now_s; }
    pet_recent *= expf(-dt * 2.0f);

    bool interruptible = can_be_interrupted() && st != ST_DIZZY && st != ST_HIDE;

    if (asleep()) {
        bool poke = in->tap || pet_recent > 80 || in->loud_bang || in->claps || in->long_press;
        if (poke) {
            if (night) { go(ST_SLEEPY); sfx_play(SFX_HMM); }
            else { go(ST_WAKEUP); sfx_play(SFX_YAWN); }
            pet_recent = 0;
        }
    } else if (interruptible) {
        if (pet_recent > 70 && st != ST_PETTED) {
            if (st == ST_ANGRY) sfx_play(SFX_CALM);
            go(ST_PETTED);
        } else if (in->long_press && st != ST_PETTED) {
            go(ST_HUG); sfx_play(SFX_PURR); add_happy(5); add_xp(2);
        } else if (in->tickle) {
            go(ST_GIGGLE); sfx_play(SFX_GIGGLE); add_happy(4); add_xp(2);
        } else if (in->tap && st != ST_PETTED) {
            if (st == ST_ANGRY) { go(ST_HMPH); sfx_play(SFX_GROWL); }
            else on_tap(in->tap_x, in->tap_y);
        } else if (in->upside_down && st != ST_UPSIDE && st != ST_ANGRY) {
            go(ST_UPSIDE); sfx_play(SFX_WHEE);
        } else if (in->claps >= 3 && st != ST_ANGRY) {
            go(ST_DANCE); sfx_play(SFX_DANCE); add_xp(3); add_happy(6);
        } else if (in->claps == 2 && st != ST_ANGRY) {
            go(ST_GIGGLE); sfx_play(SFX_HAPPY);
        } else if (in->loud_bang && st != ST_ANGRY) {
            go(ST_SURPRISE); sfx_play(SFX_SURPRISE);
        } else if (in->utterance && st != ST_ANGRY && st != ST_TALK) {
            talk_syllables = in->utterance;
            go(ST_TALK); sfx_talk(talk_syllables); add_xp(2); add_happy(3);
        } else if (in->heard && (st == ST_IDLE || st == ST_LOOKAROUND || st == ST_CUDDLE)) {
            go(ST_LISTEN);
        } else if (in->rock > 0.45f && (st == ST_IDLE || st == ST_LOOKAROUND)) {
            go(ST_CUDDLE); sfx_play(night ? SFX_CALM : SFX_PURR);
        }
    }

    // ---------------- blinking & looking around
    if (now_s > next_blink && blink_t < 0) { blink_t = 0; next_blink = now_s + frand(2.0f, 5.5f); }
    if (blink_t >= 0) { blink_t += dt; if (blink_t > 0.16f) blink_t = -1; }
    if (now_s > next_look) {
        next_look = now_s + frand(1.2f, 3.8f);
        if (rand() % 3) { look_x = frand(-0.7f, 0.7f); look_y = frand(-0.4f, 0.5f); }
        else { look_x = 0; look_y = 0.1f; }   // look at the child
    }

    // ---------------- state behaviour
    face_t *t = &T;
    base_face(t);
    // tilt: pupils roll toward "down"
    t->look_x = clampf(t->look_x - in->gx * 0.9f, -1, 1);
    t->look_y = clampf(t->look_y - in->gz * 0.7f, -1, 1);
    if (in->touching) {   // follow the finger
        t->look_x = clampf((in->tx - W / 2) / 150.0f, -1, 1);
        t->look_y = clampf((in->ty - 180) / 180.0f, -1, 1);
    }

    switch (st) {
    case ST_IDLE: {
        if (now_s < tongue_until) t->tongue = 1;
        if (S.hunger >= 85 && rand() % 400 == 0) fx_spawn(FX_TEAR, W / 2 - 96 + 40, 240, 0, 20, 1.5f, 14);
        if (night && idle_min > 0.3f) { go(ST_YAWN); sfx_play(SFX_YAWN); break; }
        if (idle_min > NAP_AFTER_MIN) { go(ST_YAWN); sfx_play(SFX_YAWN); st_flag = 2; break; }
        if (!night && S.hunger >= 60 && now_s > next_hungry_ask) {
            next_hungry_ask = now_s + frand(180, 300);
            go(ST_HUNGRY_ASK); sfx_play(SFX_HUNGRY); break;
        }
        if (idle_min > BORED_AFTER_MIN && now_s > next_call && calls_made < 3 && !night) {
            next_call = now_s + frand(90, 150); calls_made++;
            go(ST_CALL); sfx_play(SFX_CALL); break;
        }
        if (idle_min < 0.1f) calls_made = 0;
        if (now_s > next_idle_act) {
            next_idle_act = now_s + frand(35, 80);
            int r = rand() % 3;
            if (r == 0) { go(ST_LOOKAROUND); sfx_play(SFX_HMM); }
            else if (r == 1) tongue_until = now_s + 2.5f;
            else fx_spawn(FX_NOTE, W / 2 + 60, MOUTH_Y - 20, 30, -60, 2.0f, 22);
        }
        break;
    }
    case ST_LISTEN:
        t->eye_scale = 1.15f; t->pupil = 1.1f; t->mouth_style = MOUTH_O; t->mouth_open = 0.1f;
        t->look_x = st_time < 0.5f ? -0.8f : st_time < 1.0f ? 0.8f : 0.0f;   // search, then look at you
        t->look_y = st_time < 1.0f ? -0.2f : 0.15f;
        t->bounce -= 6;
        if (st_time > 4.0f) go(ST_IDLE);
        break;
    case ST_TALK:
        happy_face(t);
        t->eye_style = st_time < 0.3f ? EYE_NORMAL : EYE_HAPPY;
        t->mouth_open = audio_busy() && !(((int)(now_s * 9)) & 1) ? 0.55f : 0.1f;
        t->bounce += audio_busy() ? 4.0f * sinf(now_s * 18) : 0;
        if (st_time > 0.6f && !audio_busy()) go(ST_IDLE);
        break;
    case ST_SURPRISE:
        t->eye_scale = 1.25f; t->pupil = 0.6f; t->mouth_style = MOUTH_O; t->mouth_open = 0.8f; t->smile = 0;
        t->bounce = st_time < 0.25f ? -30 : 0;
        if (st_time > 1.3f) go(ST_IDLE);
        break;
    case ST_DANCE:
        happy_face(t);
        t->eye_style = ((int)(st_time * 3.5f) & 1) ? EYE_STAR : EYE_HAPPY;
        t->bounce = -fabsf(18 * sinf(st_time * 11.2f));
        t->shift_x = 26 * sinf(st_time * 5.6f);
        t->mouth_open = 0.4f;
        if (rand() % 12 == 0) fx_spawn(FX_NOTE, frand(40, 330), 300, frand(-40, 40), -90, 2.0f, 22);
        if (st_time > 4.0f && !audio_busy()) go(ST_IDLE);
        break;
    case ST_FOOD_FLY:
        t->eye_scale = 1.1f; t->smile = 0.8f; t->mouth_open = 0.85f;
        t->look_x = 0.4f - st_time; t->look_y = -0.4f + st_time * 1.5f;
        if (st_time > 0.7f) {
            if (S.hunger < 8 && forced_snacks < 2) { forced_snacks++; go(ST_REFUSE); sfx_play(SFX_NO_THANKS); }
            else { go(ST_EAT); sfx_play(SFX_CHOMP); }
        }
        break;
    case ST_EAT:
        t->eye_style = EYE_HAPPY; t->smile = 0.6f;
        t->mouth_open = 0.15f + 0.45f * (0.5f + 0.5f * sinf(st_time * 15));
        t->blush = 0.5f;
        if (rand() % 6 == 0) fx_spawn(FX_CRUMB, W / 2 + frand(-50, 50), MOUTH_Y + 20, frand(-90, 90), frand(-150, -40), 1.0f, 12);
        if (st_time > 1.4f) {
            bool fav = eat_food == S.fav_food;
            float before = S.hunger;
            S.hunger = clampf(S.hunger - (eat_food == FOOD_COOKIE ? 20 : 35), 0, 100);
            add_happy(eat_food == FOOD_COOKIE ? 14 : 8);
            add_xp(5); S.feeds++;
            forced_snacks = 0;
            if (before < 8) { go(ST_BURP); sfx_play(SFX_BURP); }
            else {
                go(ST_YUM); sfx_play(fav ? SFX_HAPPY : SFX_YUMMY);
                if (fav) { fx_burst(FX_STAR, W / 2, 200, 8, 220, 16); add_happy(10); add_xp(3); }
                else fx_spawn(FX_HEART, W / 2 + 90, 280, 20, -80, 1.4f, 18);
            }
            pick_bubble_food();
            do_save();
        }
        break;
    case ST_YUM:
        happy_face(t);
        t->bounce = -fabsf(10 * sinf(st_time * 9));
        if (st_time > 1.6f) go(ST_IDLE);
        break;
    case ST_REFUSE:
        t->smile = -0.3f; t->look_x = 0.9f * sinf(st_time * 9); t->shift_x = 18 * sinf(st_time * 9);
        t->eye_open = 0.7f;
        if (st_time > 1.4f) go(ST_IDLE);
        break;
    case ST_BURP:
        t->mouth_style = MOUTH_O; t->mouth_open = st_time < 0.6f ? 0.9f : 0.2f; t->eye_scale = 1.1f;
        if (st_time > 0.8f && st_flag == 0) { st_flag = 1; sfx_play(SFX_GIGGLE); }
        if (st_time > 0.8f) { happy_face(t); t->mouth_open = 0.4f; }
        if (st_time > 2.2f) go(ST_IDLE);
        break;
    case ST_PETTED:
        happy_face(t);
        t->bounce = 2 * sinf(now_s * 3);
        anger = clampf(anger - dt * 30, 0, 100);
        add_happy(dt * 2.0f);
        if (in->stroke > 0 && rand() % 5 == 0) fx_spawn(FX_HEART, (float)in->tx, (float)in->ty - 20, frand(-30, 30), -90, 1.3f, 16);
        if (now_s - last_purr > 2.6f) { last_purr = now_s; sfx_play(SFX_PURR); S.pets++; add_xp(1); }
        if (now_s - last_stroke > 1.2f) go(ST_IDLE);
        break;
    case ST_HUG:
        base_face(t); t->eye_style = EYE_HEART; t->smile = 1; t->blush = 1;
        if (rand() % 8 == 0) fx_spawn(FX_HEART, frand(40, 330), 420, frand(-20, 20), -120, 2.0f, 18);
        if (st_time > 2.6f && !in->touching) go(ST_IDLE);
        break;
    case ST_GIGGLE:
        happy_face(t);
        t->mouth_open = 0.5f;
        t->bounce = -fabsf(8 * sinf(st_time * 20));
        t->shift_x = 5 * sinf(st_time * 31);
        if (st_time > 1.5f) go(ST_IDLE);
        break;
    case ST_SNEEZE:
        if (st_time < 0.95f) {   // "ah... ah..."
            t->eye_open = 0.5f; t->squint = 0.5f; t->mouth_open = st_time * 0.6f; t->smile = 0;
            t->bounce = -st_time * 22;
        } else {                 // "CHOO!"
            t->eye_style = EYE_HAPPY; t->mouth_style = MOUTH_O; t->mouth_open = 0.7f; t->bounce = 14;
            if (!st_flag) { st_flag = 1; fx_burst(FX_SPARK, W / 2, 330, 8, 300, 10); }
        }
        if (st_time > 1.9f) { go(ST_GIGGLE); }
        break;
    case ST_BOOP:
        t->cross = 1; t->smile = 0.8f; t->eye_scale = 1.05f;
        if (st_time > 1.1f) go(ST_IDLE);
        break;
    case ST_OUCH:
        t->eye_open = 0.12f; t->squint = 0.7f; t->mouth_style = MOUTH_WAVY; t->lid_angle = -0.3f;
        if (st_time > 0.9f) { go(ST_IDLE); look_x = 0; look_y = 0.1f; }
        break;
    case ST_DIZZY:
        t->eye_style = EYE_SPIRAL; t->spiral_rot = now_s * 8; t->mouth_style = MOUTH_WAVY;
        t->shift_x = 14 * sinf(now_s * 4); t->bounce = 8 * sinf(now_s * 5.3f);
        if (in->shake) st_time = 0;
        if (st_time > 1.6f) {
            if (anger > 45) { go(ST_ANGRY); sfx_play(SFX_GROWL); growl_next = now_s + 4; }
            else go(ST_IDLE);
        }
        break;
    case ST_ANGRY:
        t->lid_angle = 0.9f; t->brow = 1; t->red = clampf(anger / 70.0f, 0.2f, 1); t->smile = -0.7f;
        t->eye_open = 0.85f; t->pupil = 0.8f; t->look_x = 0.6f * sinf(now_s * 0.7f); t->look_y = 0;
        t->bounce = 2 * sinf(now_s * 20) * t->red;
        if (rand() % 6 == 0) fx_spawn(FX_STEAM, W / 2 + (rand() & 1 ? -110 : 110), 40, frand(-20, 20), -60, 0.9f, 14);
        if (now_s > growl_next && st_flag < 1) { st_flag++; growl_next = now_s + 5; sfx_play(SFX_GROWL); }
        if (anger < 20) { sfx_play(SFX_CALM); go(ST_IDLE); }
        break;
    case ST_HMPH:
        t->lid_angle = 0.6f; t->brow = 0.7f; t->smile = -0.5f; t->look_x = 0.9f; t->red = 0.4f;
        if (st_time > 1.2f) go(anger > 20 ? ST_ANGRY : ST_IDLE);
        break;
    case ST_HIDE:
        t->eye_style = EYE_SLEEP; t->smile = 0.2f;
        if (st_time > 1.2f && !st_flag) { st_flag = 1; sfx_play(SFX_WHERE); }
        if (st_time > 6 && st_flag == 1) { st_flag = 2; sfx_play(SFX_WHERE); }
        break;
    case ST_PEEKABOO:
        happy_face(t);
        t->eye_style = st_time < 0.5f ? EYE_NORMAL : EYE_HAPPY;
        t->eye_scale = 1.2f; t->mouth_open = 0.6f;
        t->bounce = st_time < 0.3f ? -24 : 0;
        if (!st_flag) { st_flag = 1; fx_burst(FX_SPARK, W / 2, 200, 10, 240, 12); }
        if (st_time > 1.8f) go(ST_IDLE);
        break;
    case ST_UPSIDE:
        happy_face(t); t->mouth_open = 0.5f; t->look_y = -1;
        if (!in->upside_down && st_time > 0.5f) { go(ST_GIGGLE); sfx_play(SFX_GIGGLE); }
        break;
    case ST_CUDDLE:
        base_face(t); t->eye_open = night ? 0.35f : 0.6f; t->squint = 0.4f; t->smile = 0.9f; t->blush = 0.6f;
        t->shift_x = 8 * sinf(now_s * 2);
        if (in->rock < 0.15f) go(ST_IDLE);
        if (night && st_time > 8 && !st_flag) { st_flag = 1; sfx_play(SFX_LULLABY); }
        if (night && st_time > 14) go(ST_SLEEP);
        break;
    case ST_YAWN:
        t->mouth_style = MOUTH_O; t->mouth_open = clampf(st_time / 1.0f, 0, 1); t->eye_open = 0.25f; t->squint = 0.3f;
        t->bounce = -st_time * 4;
        if (st_time > 2.3f) {
            if (night || st_flag == 2) go(night ? ST_SLEEP : ST_NAP);
            else go(ST_IDLE);
        }
        break;
    case ST_SLEEP:
    case ST_NAP:
        base_face(t); t->eye_style = EYE_SLEEP; t->smile = 0.35f; t->bounce = 3 * sinf(now_s * 0.9f);
        if (fmodf(st_time, 2.2f) < dt) fx_spawn(FX_ZZZ, W / 2 + 120, 150, 25, -40, 2.2f, 26);
        if (NIGHT_SOUNDS && fmodf(st_time, 40.0f) < dt && st_time > 1) sfx_play(SFX_SNORE);
        // in the morning it keeps sleeping until somebody comes
        break;
    case ST_SLEEPY:
        base_face(t); t->eye_open = 0.3f; t->smile = 0.2f;
        if (st_time > 3.0f) go(ST_SLEEP);
        break;
    case ST_WAKEUP:
        if (st_time < 1.6f) {
            t->mouth_style = MOUTH_O; t->mouth_open = clampf(st_time, 0, 0.9f); t->eye_open = 0.3f;
            if (!st_flag) { st_flag = 1; sfx_play(SFX_YAWN); }
        } else {
            happy_face(t); t->eye_style = EYE_NORMAL; t->eye_scale = 1.1f;
            if (st_flag == 1) { st_flag = 2; sfx_play(SFX_HELLO); }
        }
        if (st_time > 3.0f) go(ST_IDLE);
        break;
    case ST_CALL:
        t->eye_scale = 1.15f; t->smile = 0.9f; t->mouth_open = 0.4f;
        t->bounce = -fabsf(14 * sinf(st_time * 8));
        if (st_time > 1.6f) go(ST_IDLE);
        break;
    case ST_HUNGRY_ASK:
        t->lid_angle = -0.5f; t->smile = -0.3f; t->look_x = 0.7f; t->look_y = -0.7f;
        t->bounce = 2 * sinf(now_s * 9) * (st_time > 1.2f);
        if (st_time > 2.6f) go(ST_IDLE);
        break;
    case ST_LOOKAROUND:
        t->look_x = st_time < 0.8f ? -0.9f : st_time < 1.6f ? 0.9f : 0.0f;
        t->look_y = st_time < 1.6f ? 0 : st_time < 2.3f ? -0.9f : 0.1f;
        if (st_time > 3.0f) go(ST_IDLE);
        break;
    case ST_LEVELUP:
        happy_face(t); t->eye_style = EYE_STAR;
        t->bounce = -fabsf(16 * sinf(st_time * 7));
        if (st_time > 1.2f && !st_flag) {
            st_flag = 1;
            S.stage = (uint8_t)level_new_stage;
            face_colors(S.stage);
            stage_voice();
            fx_burst(FX_SPARK, W / 2, 220, 16, 300, 14);
            do_save();
        }
        if (rand() % 5 == 0) fx_spawn(FX_STAR, frand(30, 340), frand(30, 420), 0, -40, 1.0f, 14);
        if (st_time > 3.5f) go(ST_IDLE);
        break;
    default: break;
    }

    // growing up (checked when calm)
    uint32_t now_epoch = epoch_now();
    if (st == ST_IDLE && fmodf(now_s, 10.0f) < dt && S.birth_epoch && now_epoch > S.birth_epoch) {
        uint32_t days = (now_epoch - S.birth_epoch) / 86400u;
        if (S.stage == STAGE_BABY && S.xp >= BABY_TO_KID_XP && days >= BABY_TO_KID_DAYS) {
            level_new_stage = STAGE_KID; go(ST_LEVELUP); sfx_play(SFX_LEVEL_UP);
        } else if (S.stage == STAGE_KID && S.xp >= KID_TO_BIG_XP && days >= KID_TO_BIG_DAYS) {
            level_new_stage = STAGE_BIG; go(ST_LEVELUP); sfx_play(SFX_LEVEL_UP);
        }
    }

    // blink overrides the eyelids
    if (blink_t >= 0 && T.eye_style == EYE_NORMAL) T.eye_open = 0;

    face_lerp(&F, &T, clampf(dt * 12.0f, 0, 1));
    if (blink_t >= 0 && T.eye_style == EYE_NORMAL) F.eye_open = 0;
    fx_update(dt);
}

// ------------------------------------------------------------ drawing
static void draw_overlays(void) {
#if SHOW_MIC_ICON
    bool heard = now_s < mic_heard_until;
    if (mic_muted && SHOW_MIC_ICON >= 2) icon_mic(14, 46, 0, 0, 1);
    else if (!mic_muted && (mic_show > 0.25f || heard)) icon_mic(14, 46, mic_show, heard, 0);
#endif
    if (now_s < vol_icon_until) icon_volume(W / 2, 14, S.volume_step);
    // from the 2nd quick PWR press on: dots show how close the reset is
    if (RESET_PRESSES > 0 && pwr_presses >= 2 && now_s - pwr_last < 1.0f) {
        for (int i = 0; i < RESET_PRESSES; i++) {
            int x = W / 2 - (RESET_PRESSES - 1) * 11 + i * 22;
            circle(x, 86, 7, i < pwr_presses ? rgb(255, 210, 80) : rgb(70, 75, 95));
        }
    }
}

void pet_draw(void) {
    if (st == ST_EGG || st == ST_HATCHING) {
        egg_draw(egg_wobble, S.hatch / HATCH_POINTS, now_s, S.hatch / HATCH_POINTS > 0.75f || st == ST_HATCHING);
        fx_draw();
        draw_overlays();
        return;
    }
    face_draw(&F, S.stage, now_s);
    if (bubble_visible()) bubble_draw(BUBBLE_X, BUBBLE_Y, bubble_food, now_s);
    if (st == ST_FOOD_FLY) {
        float k = clampf(st_time / 0.7f, 0, 1);
        float x = BUBBLE_X + (W / 2 - BUBBLE_X) * k;
        float y = BUBBLE_Y + (MOUTH_Y + 20 - BUBBLE_Y) * k - 90 * sinf(k * 3.14159f);
        food_draw(eat_food, (int)x, (int)y, (int)(34 + 10 * k));
    }
    fx_draw();
    if (charging) icon_bolt(12, 10);
    else if (batt_pct < 15) icon_battery(12, 12, batt_pct);
    draw_overlays();
}

int pet_brightness(void) {
    if (st == ST_SLEEP || st == ST_NAP) return BRIGHTNESS_NIGHT;
    if (st == ST_SLEEPY || (night && st == ST_CUDDLE)) return BRIGHTNESS_NIGHT * 3;
    if ((now_s - last_interact) > 120) return BRIGHTNESS_IDLE;
    return BRIGHTNESS_DAY;
}

int pet_frame_ms(void) { return (st == ST_SLEEP || st == ST_NAP) ? 100 : 33; }
