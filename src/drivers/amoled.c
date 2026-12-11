// AMOLED panel driver for both board revisions, chosen at runtime.
// Init sequences and QSPI framing taken from Waveshare's
// RP2350-Touch-AMOLED-1.8 examples (AMOLED_1in8_v1.c / _v2.c, Apache-2.0).
#include "amoled.h"
#include "DEV_Config.h"
#include "qspi_pio.h"

static int s_rev = 1;
static int s_xoff = 0;

static void cmd(uint8_t reg) {
    QSPI_Select(qspi);
    QSPI_REGISTER_Write(qspi, reg);
    QSPI_Deselect(qspi);
}

static void cmd1(uint8_t reg, uint8_t d0) {
    QSPI_Select(qspi);
    QSPI_REGISTER_Write(qspi, reg);
    QSPI_DATA_Write(qspi, d0);
    QSPI_Deselect(qspi);
}

static void cmd2(uint8_t reg, uint8_t d0, uint8_t d1) {
    QSPI_Select(qspi);
    QSPI_REGISTER_Write(qspi, reg);
    QSPI_DATA_Write(qspi, d0);
    QSPI_DATA_Write(qspi, d1);
    QSPI_Deselect(qspi);
}

static void reset_panel(void) {
    gpio_put(qspi.pin_rst, 1);
    sleep_ms(50);
    gpio_put(qspi.pin_rst, 0);
    sleep_ms(50);
    gpio_put(qspi.pin_rst, 1);
    sleep_ms(300);
}

void amoled_init(int revision) {
    s_rev = revision == 2 ? 2 : 1;
    s_xoff = s_rev == 2 ? 16 : 0;

    QSPI_GPIO_Init(qspi);
    QSPI_PIO_Init(qspi);
    QSPI_4Wrie_Mode(&qspi);
    reset_panel();

    if (s_rev == 1) {               // SH8601
        QSPI_Select(qspi);
        QSPI_REGISTER_Write(qspi, 0x11);    // sleep out
        sleep_ms(120);
        QSPI_Deselect(qspi);
        cmd2(0x44, 0x01, 0xC5);
        cmd1(0x35, 0x00);
        cmd1(0x3A, 0x55);                   // RGB565
        cmd1(0xC4, 0x80);
        cmd1(0x53, 0x20);
        cmd1(0x51, 0x00);                   // start dark, fade in later
        cmd(0x29);                          // display on
        sleep_ms(10);
    } else {                        // CO5300
        QSPI_Select(qspi);
        QSPI_REGISTER_Write(qspi, 0x11);
        sleep_ms(120);
        QSPI_Deselect(qspi);
        cmd1(0xC4, 0x80);
        cmd2(0x44, 0x01, 0xD7);
        cmd1(0x35, 0x00);
        cmd1(0x53, 0x20);
        sleep_ms(10);
        cmd(0x29);
        sleep_ms(10);
        cmd1(0x51, 0x00);
        cmd(0x20);                          // inversion off
        cmd1(0x36, 0x00);
        cmd1(0x3A, 0x05);                   // RGB565
    }
}

void amoled_brightness(uint8_t percent) {
    if (percent > 100) percent = 100;
    cmd1(0x51, (uint8_t)(percent * 255 / 100));
}

static void set_window(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1) {
    x0 += s_xoff;
    x1 += s_xoff;
    QSPI_Select(qspi);
    QSPI_REGISTER_Write(qspi, 0x2a);
    QSPI_DATA_Write(qspi, x0 >> 8);
    QSPI_DATA_Write(qspi, x0 & 0xff);
    QSPI_DATA_Write(qspi, (x1 - 1) >> 8);
    QSPI_DATA_Write(qspi, (x1 - 1) & 0xff);
    QSPI_Deselect(qspi);
    QSPI_Select(qspi);
    QSPI_REGISTER_Write(qspi, 0x2b);
    QSPI_DATA_Write(qspi, y0 >> 8);
    QSPI_DATA_Write(qspi, y0 & 0xff);
    QSPI_DATA_Write(qspi, (y1 - 1) >> 8);
    QSPI_DATA_Write(qspi, (y1 - 1) & 0xff);
    QSPI_Deselect(qspi);
    QSPI_Select(qspi);
    QSPI_REGISTER_Write(qspi, 0x2c);
    QSPI_Deselect(qspi);
}

void amoled_push(const uint16_t *fb) {
    set_window(0, 0, AMOLED_W, AMOLED_H);
    QSPI_Select(qspi);
    QSPI_Pixel_Write(qspi, 0x2c);
    channel_config_set_dreq(&c, pio_get_dreq(qspi.pio, qspi.sm, true));
    dma_channel_configure(dma_tx, &c, &qspi.pio->txf[qspi.sm], (const uint8_t *)fb,
                          AMOLED_W * AMOLED_H * 2, true);
    dma_channel_wait_for_finish_blocking(dma_tx);
    // let the last nibbles leave the PIO before releasing CS
    while (!pio_sm_is_tx_fifo_empty(qspi.pio, qspi.sm)) tight_loop_contents();
    sleep_us(2);
    QSPI_Deselect(qspi);
}
