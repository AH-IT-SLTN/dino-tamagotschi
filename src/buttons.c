// PWR: a short press sets a flag in the AXP2101 power chip (holding it still switches off).
// BOOT: it is wired to the flash chip-select line, so reading it means briefly cutting the
// CPU off from flash. Both cores are paused for those few microseconds (core 1 keeps
// playing from its sample buffer), and the reading code runs from RAM.
#include "buttons.h"
#include "AXP2101.h"
#include "pico/stdlib.h"
#include "pico/flash.h"
#include "hardware/sync.h"
#include "hardware/structs/ioqspi.h"
#include "hardware/structs/sio.h"

static uint32_t s_next_pwr = 0, s_next_boot = 0;
static bool s_boot_was = false;
static uint32_t s_boot_since = 0;

static void __no_inline_not_in_flash_func(read_bootsel)(void *arg) {
    bool *out = (bool *)arg;
    const uint CS = 1;
    hw_write_masked(&ioqspi_hw->io[CS].ctrl, GPIO_OVERRIDE_LOW << IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_BITS);
    for (volatile int i = 0; i < 1000; ++i) { }
    *out = !(sio_hw->gpio_hi_in & SIO_GPIO_HI_IN_QSPI_CSN_BITS);
    hw_write_masked(&ioqspi_hw->io[CS].ctrl, GPIO_OVERRIDE_NORMAL << IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_BITS);
}

void buttons_init(void) {
    AXP2101_PowerKeyShortPressed();   // forget presses from before the start
}

int buttons_poll(void) {
    uint32_t now = to_ms_since_boot(get_absolute_time());
    int r = 0;
    if ((int32_t)(now - s_next_pwr) >= 0) {
        s_next_pwr = now + 40;
        if (AXP2101_PowerKeyShortPressed()) r = 1;
    }
    if ((int32_t)(now - s_next_boot) >= 0) {
        s_next_boot = now + 40;
        bool down = false;
        if (flash_safe_execute(read_bootsel, &down, 10) == PICO_OK) {
            if (down && !s_boot_was && now - s_boot_since > 150) { r = r ? r : -1; s_boot_since = now; }
            s_boot_was = down;
        }
    }
    return r;
}
