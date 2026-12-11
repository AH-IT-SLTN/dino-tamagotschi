// Dino Tamagotchi - settings for parents.
// Change these values, rebuild, and copy the new .uf2 onto the board.
#ifndef DINO_CONFIG_H
#define DINO_CONFIG_H

// ---------------------------------------------------------------- display
// Board revision: 0 = detect automatically (recommended),
// 1 = V1 (SH8601 display + FT3168 touch), 2 = V2 (CO5300 display + CST820 touch).
#define BOARD_REVISION          0

#define BRIGHTNESS_DAY          85   // percent
#define BRIGHTNESS_IDLE         35   // nobody played for a while
#define BRIGHTNESS_NIGHT        6    // sleeping dino at night

// Skin colours (RGB). The default blue matches the printed body.
#define SKIN_R 0x37
#define SKIN_G 0x8A
#define SKIN_B 0xDD

// ---------------------------------------------------------------- sound
#define VOLUME_DAY              72   // 0..100, codec volume
#define VOLUME_NIGHT            45   // quieter in the evening and at night
#define NIGHT_SOUNDS            0    // 0 = no unprompted sounds while sleeping

// Volume buttons: PWR short press = next step (off, quiet, normal, loud, off, ...),
// BOOT = one step quieter. "normal" uses VOLUME_DAY / VOLUME_NIGHT above.
// The codec scale is logarithmic: 1 point is about 1.3 dB.
#define VOLUME_STEP_DEFAULT     2     // 0 off, 1 quiet, 2 normal, 3 loud
#define VOLUME_QUIET_CUT        10    // "quiet" = normal minus this (about -13 dB)
#define VOLUME_LOUD_BOOST       4     // "loud"  = normal plus this (about +5 dB; more may distort)
// Start over from the egg: press PWR this many times quickly (at most 1 s apart).
// 0 = switched off. Clock and volume are kept.
#define RESET_PRESSES           5

// Microphone: how much louder than the background a sound has to be (x10).
// Lower = more sensitive. 32 means 3.2 times the background level.
#define MIC_SENSITIVITY_X10     32
// Clapping: how loud a clap has to be compared with that threshold (x10).
// Lower = claps are recognised more easily (but more other noises count as claps).
#define CLAP_SENSITIVITY_X10    13
// Microphone symbol (top left): 0 = never, 1 = while the dino hears something
// (green = loud enough to react, grey = quieter), 2 = also crossed out while the dino
// is not listening because it is making a sound itself (handy for testing).
#define SHOW_MIC_ICON           1

// ---------------------------------------------------------------- day rhythm
// Time zone. The clock chip keeps UTC; these turn it into local time.
// Default: Germany / central Europe (UTC+1, summer time UTC+2).
#define UTC_OFFSET_MINUTES      60    // standard (winter) time offset from UTC
#define EU_SUMMER_TIME          1     // 1 = EU summer time rules (last Sun of March .. last Sun of October)

// Local time. Set the clock over USB serial, see README ("Setting the clock").
#define BEDTIME_HOUR           19
#define BEDTIME_MINUTE          30
#define WAKEUP_HOUR             7
#define WAKEUP_MINUTE           0

// Minutes without any interaction before the dino gets bored / naps.
#define BORED_AFTER_MIN         3
#define NAP_AFTER_MIN           10

// ---------------------------------------------------------------- care
// Minutes for the tummy to go from full to "a bit hungry" while awake.
#define HUNGER_MINUTES_AWAKE    150
// While asleep the dino gets hungry much more slowly.
#define HUNGER_MINUTES_ASLEEP   900
// Hunger never rises above this while the dino was switched off,
// so it is never starving when your child switches it on again.
#define HUNGER_CAP_WHEN_OFF     65

// Growing up: care points and days needed for each stage.
#define BABY_TO_KID_XP          400
#define BABY_TO_KID_DAYS        2
#define KID_TO_BIG_XP           1500
#define KID_TO_BIG_DAYS         7
#define HATCH_POINTS            100   // taps / pets / talking needed to hatch

// ---------------------------------------------------------------- motion sensor
// Map the IMU axes onto the screen: +X = right, +Y = down, +Z = out of the screen.
// If the eyes roll the wrong way when you tilt the dino, swap or negate here.
#define IMU_AXIS_X              0     // which raw axis (0,1,2) is screen-right
#define IMU_AXIS_Y              1     // which raw axis is screen-down
#define IMU_AXIS_Z              2     // which raw axis points out of the screen
#define IMU_SIGN_X              (-1)
#define IMU_SIGN_Y              (-1)
#define IMU_SIGN_Z              1

#define SHAKE_SENSITIVITY_X10   10    // higher = needs harder shaking to make it angry

// ---------------------------------------------------------------- debug
#define DEBUG_SERIAL            1     // print sensor values over USB serial (115200)

#endif
