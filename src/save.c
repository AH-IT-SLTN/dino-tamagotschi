// Keeps the dino's progress in the last flash sector so it survives power-off.
#include "save.h"
#include <string.h>
#include "pico/stdlib.h"
#include "pico/flash.h"
#include "hardware/flash.h"

#define SAVE_MAGIC 0x44494E4Fu   // "DINO"
#define SAVE_VERSION 2
#define SAVE_OFFSET (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)

// layout of version 1 (before the volume setting), so old progress is kept
typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t stage, fav_food;
    float hunger, happy, hatch;
    uint32_t xp, birth_epoch, last_epoch, feeds, pets;
    uint32_t crc;
} save_v1_t;

static uint32_t fnv(const void *data, size_t n) {
    const uint8_t *p = (const uint8_t *)data;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

static uint32_t checksum(const save_t *s) { return fnv(s, offsetof(save_t, crc)); }

bool save_load(save_t *s) {
    const save_t *f = (const save_t *)(XIP_BASE + SAVE_OFFSET);
    if (f->magic != SAVE_MAGIC) return false;
    if (f->version == SAVE_VERSION) {
        if (f->crc != checksum(f)) return false;
        memcpy(s, f, sizeof(*s));
        return true;
    }
    if (f->version == 1) {
        const save_v1_t *o = (const save_v1_t *)f;
        if (o->crc != fnv(o, offsetof(save_v1_t, crc))) return false;
        memset(s, 0, sizeof(*s));
        s->stage = o->stage; s->fav_food = o->fav_food;
        s->hunger = o->hunger; s->happy = o->happy; s->hatch = o->hatch;
        s->xp = o->xp; s->birth_epoch = o->birth_epoch; s->last_epoch = o->last_epoch;
        s->feeds = o->feeds; s->pets = o->pets;
        s->volume_step = 0xFF;
        return true;
    }
    return false;
}

static save_t s_buf;
static uint8_t s_page[FLASH_PAGE_SIZE * 2];

static void do_write(void *arg) {
    (void)arg;
    flash_range_erase(SAVE_OFFSET, FLASH_SECTOR_SIZE);
    flash_range_program(SAVE_OFFSET, s_page, sizeof(s_page));
}

bool save_store(const save_t *s) {
    memcpy(&s_buf, s, sizeof(s_buf));
    s_buf.magic = SAVE_MAGIC;
    s_buf.version = SAVE_VERSION;
    s_buf.crc = checksum(&s_buf);
    const save_t *f = (const save_t *)(XIP_BASE + SAVE_OFFSET);
    if (memcmp(f, &s_buf, sizeof(s_buf)) == 0) return true;   // nothing changed
    memset(s_page, 0xFF, sizeof(s_page));
    memcpy(s_page, &s_buf, sizeof(s_buf));
    return flash_safe_execute(do_write, NULL, 500) == PICO_OK;
}
