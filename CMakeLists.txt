cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2 CACHE STRING "Board type")
include(pico_sdk_import.cmake)

project(dino_tamagotschi C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

set(WS ${CMAKE_CURRENT_LIST_DIR}/src/drivers/waveshare)

add_executable(dino
    src/main.c
    src/pet.c
    src/face.c
    src/fx.c
    src/gfx.c
    src/input.c
    src/audio.c
    src/sounds.c
    src/save.c
    src/console.c
    src/buttons.c
    src/drivers/amoled.c
    src/drivers/touch.c
    src/drivers/rtc.c
    ${WS}/DEV_Config.c
    ${WS}/qspi_pio.c
    ${WS}/QMI8658.c
    ${WS}/es8311.c
    ${WS}/AXP2101.c
)

pico_generate_pio_header(dino ${WS}/qspi.pio)
pico_generate_pio_header(dino ${WS}/audio_pio.pio)

target_include_directories(dino PRIVATE src ${WS})
target_compile_options(dino PRIVATE -O2 -Wall -Wno-unused-variable -Wno-unused-function -Wno-unused-but-set-variable)

target_link_libraries(dino
    pico_stdlib
    pico_multicore
    pico_flash
    hardware_pio
    hardware_dma
    hardware_i2c
    hardware_spi
    hardware_pwm
    hardware_adc
    hardware_flash
    hardware_sync
)

pico_enable_stdio_usb(dino 1)
pico_enable_stdio_uart(dino 0)
pico_add_extra_outputs(dino)
