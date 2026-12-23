// SPDX-License-Identifier: GPL-2.0-or-later   (links with atari800, see README.md)
// cart.c - functional model of the ACCEL cartridge inside atari800
//
// It replaces the real Pico:
//   core 0 -> accel_d5_get/accel_d5_put: the $D5xx registers, same logic as core/main.c. The
//             buffer swap copies the new window to $A000-$BFFF of the emulated memory (the
//             same as serving it live, since the front window never changes while shown)
//   core 1 -> when the back window becomes free, runs the game's update and render, and
//             reports the frame ready only after the emulated render time has gone by
#include <string.h>
#include "emu.h"
#include "bios_rom.h"

#define CYCLES_PER_SEC 1789773.0

int cart_render_us = 12000;

static uint8_t win[2][WIN_SIZE];
static int front, frame_ready;
static uint8_t in_regs[8] = { 0, 0x1F, 0x1F, 0x07, 0xFF };
static uint8_t key_latch = 0xFF;
static double ready_at, last_render, second_start;
static long swaps, swaps_before;
static int fps;
static uint8_t *memory;
static double (*now)(void);

static void start_render(void) {
    double t = now();
    float dt = last_render == 0 ? 1.0f / 60 : (float)((t - last_render) / CYCLES_PER_SEC);
    last_render = t;
    AccelInput in = { { in_regs[1], in_regs[2] }, in_regs[3], key_latch, fps };
    key_latch = 0xFF;
    accel_game.update(&in, dt);
    accel_game.render(win[front ^ 1]);
    ready_at = t + cart_render_us * 1e-6 * CYCLES_PER_SEC;
}

void cart_reset(uint8_t *atari_memory, double (*clock)(void)) {
    memory = atari_memory;
    now = clock;
    for (int i = 0; i < 2; i++) {
        memset(win[i], 0, WIN_BIOS);
        win[i][WIN_DL] = 0x41;                   // screen off: display list that waits forever
        win[i][WIN_DL + 1] = ATARI_ADDR(WIN_DL) & 0xFF;
        win[i][WIN_DL + 2] = ATARI_ADDR(WIN_DL) >> 8;
        memcpy(win[i] + WIN_BIOS, bios_rom, WIN_BIOS_SIZE);
    }
    if (memory) accel_game.init();
}
const uint8_t *cart_boot_image(void) { return win[0]; }
int cart_fps(void) { return fps; }
long cart_swaps(void) { return swaps; }
void cart_poll(void) {                           // core 1 starts as soon as the Pico boots
    if (last_render == 0 && now() > 0) start_render();
}

// called by the patched atari800
uint8_t accel_d5_get(uint16_t addr) {
    int reg = addr & 0xFF;
    if (reg == 0x08) {
        if (!frame_ready && last_render != 0 && now() >= ready_at) frame_ready = 1;
        return (uint8_t)frame_ready;
    }
    return reg == 0x09 ? ACCEL_PROTOCOL_VERSION : 0xFF;
}
void accel_d5_put(uint16_t addr, uint8_t data) {
    int reg = addr & 0xFF;
    if (reg == 0x00) {
        if (!frame_ready) return;
        front ^= 1;
        memcpy(memory + 0xA000, win[front], WIN_SIZE);
        frame_ready = 0;
        if (swaps++ == 0) second_start = now();
        if (now() - second_start >= CYCLES_PER_SEC) {
            fps = (int)(swaps - swaps_before);
            swaps_before = swaps;
            second_start = now();
        }
        start_render();
    } else if (reg < 8) {
        in_regs[reg] = data;
        if (reg == 0x04 && data != 0xFF) key_latch = data;
    }
}
