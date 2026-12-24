// a8picocart.h - Pico SDK board definition for the "purple" Pico clone used by A8PicoCart.
// Some clones have slower flash, hence the clock divider of 4.
#define PICO_FLASH_SPI_CLKDIV 4
// The clone has 16 MB.
// pico_cmake_set_default PICO_FLASH_SIZE_BYTES = (16 * 1024 * 1024)
#define PICO_FLASH_SIZE_BYTES (16 * 1024 * 1024)
#include "boards/pico.h"
