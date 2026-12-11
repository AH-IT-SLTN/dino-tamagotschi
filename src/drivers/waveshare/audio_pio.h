// Audio pin/clock description used by the Waveshare ES8311 driver.
// Derived from Waveshare's RP2350-Touch-AMOLED-1.8 example (Apache-2.0),
// reduced to the shared data structure; the sample loop lives in src/audio.c.
#ifndef _PICO_AUDIO_PIO_H
#define _PICO_AUDIO_PIO_H

#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"

#define PICO_SAMPLE_FREQ    24000
#define PICO_MCLK_FREQ      (PICO_SAMPLE_FREQ * 256)
#define PICO_AUDIO_VOLUME   70
#define PICO_AUDIO_COUNT    1
#define PICO_AUDIO_RES_IN   16
#define PICO_AUDIO_RES_OUT  16
#define PICO_AUDIO_MIC_GAIN 3

#define PICO_AUDIO_DOUT     20
#define PICO_AUDIO_DIN      21
#define PICO_AUDIO_MCLK     22
#define PICO_AUDIO_LRCLK    23
#define PICO_AUDIO_BCLK     24

#define PICO_AUDIO_SM_DOUT  0
#define PICO_AUDIO_SM_DIN   1
#define PICO_AUDIO_SM_MCLK  2

typedef struct pico_audio_struct {
    uint32_t mclk_freq;
    uint32_t sample_freq;
    uint8_t  res_in;
    uint8_t  res_out;
    uint8_t  mic_gain;
    uint8_t  volume;
    uint8_t  channel_count;
    uint8_t  audio_dout;
    uint8_t  audio_din;
    uint8_t  audio_mclk;
    uint8_t  audio_lrclk;
    uint8_t  audio_bclk;
    PIO      pio_1;
    PIO      pio_2;
    uint8_t  sm_dout;
    uint8_t  sm_din;
    uint8_t  sm_mclk;
} pico_audio_t;

static pico_audio_t pico_audio = {
    .mclk_freq = PICO_MCLK_FREQ,
    .sample_freq = PICO_SAMPLE_FREQ,
    .channel_count = PICO_AUDIO_COUNT,
    .res_in = PICO_AUDIO_RES_IN,
    .res_out = PICO_AUDIO_RES_OUT,
    .mic_gain = PICO_AUDIO_MIC_GAIN,
    .volume = PICO_AUDIO_VOLUME,
    .audio_dout = PICO_AUDIO_DOUT,
    .audio_din = PICO_AUDIO_DIN,
    .audio_mclk = PICO_AUDIO_MCLK,
    .audio_lrclk = PICO_AUDIO_LRCLK,
    .audio_bclk = PICO_AUDIO_BCLK,
    .pio_1 = pio1,
    .pio_2 = pio2,
    .sm_dout = PICO_AUDIO_SM_DOUT,
    .sm_din = PICO_AUDIO_SM_DIN,
    .sm_mclk = PICO_AUDIO_SM_MCLK,
};

#endif
