// SPDX-License-Identifier: GPL-2.0-or-later   (links with atari800, see README.md)
// emu.h - shared by play.c and check.c
#pragma once
#include <stdint.h>
#include "accel.h"
#include "libatari800.h"

// cart.c - the cartridge model
extern int cart_render_us;                       // emulated time the Pico takes per frame
void cart_reset(uint8_t *atari_memory, double (*clock)(void));   // memory NULL: only the boot image
const uint8_t *cart_boot_image(void);
void cart_poll(void);                            // call before every Atari frame
int  cart_fps(void);
long cart_swaps(void);

// emu.c
int emu_start(const char *palette);              // returns 0 and prints the reason if it fails
