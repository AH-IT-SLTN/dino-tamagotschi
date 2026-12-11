#ifndef SAVE_H
#define SAVE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t stage;
    uint8_t fav_food;
    float hunger;        // 0 full .. 100 starving
    float happy;         // 0 .. 100
    float hatch;         // 0 .. HATCH_POINTS
    uint32_t xp;
    uint32_t birth_epoch;
    uint32_t last_epoch;
    uint32_t feeds;
    uint32_t pets;
    uint8_t volume_step;  // 0 off, 1 quiet, 2 normal, 3 loud (0xFF = not set yet)
    uint8_t reserved[3];
    uint32_t crc;
} save_t;

bool save_load(save_t *s);
bool save_store(const save_t *s);

#endif
