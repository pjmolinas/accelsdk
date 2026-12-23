// main.c - ACCEL core: a Raspberry Pi Pico as graphics accelerator for the Atari 800XL
//
// Core 0 serves the Atari bus cycle by cycle and is never interrupted.
// Core 1 runs the game (update + render) on the back window.
// The protocol is in accel.h. This file knows nothing about the game: it only uses the
// accel_game symbol that every game defines.
//
// Without an Atari (powered over USB) it enters the USB bootloader so it can be reflashed.
// The A8PicoCart can tell because PHI2 is idle; the ACCEL board, because GP24 sees VBUS.
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/bootrom.h"
#include "hardware/sync.h"
#include "hardware/clocks.h"
#include "accel.h"
#include "bios_rom.h"
#include "pinout.h"

static uint8_t win[2][WIN_SIZE] __attribute__((aligned(4)));
static volatile uint32_t front = 0;          // written only by core 0
static volatile uint32_t frame_ready = 0;    // core 1 sets it, core 0 clears it
static volatile uint32_t swaps = 0;          // how many times core 0 swapped buffers
static volatile uint8_t in_regs[8] = {0, 0x1F, 0x1F, 0x07, 0xFF};
static volatile uint8_t key_latch = 0xFF;

// ------------------------------------------------------------ boot diagnostics
// Until the game's first frame the Atari shows a text screen (using the characters in its own
// ROM) that tells how far the boot got. If there is no text, look at the background: the BIOS
// turns it red when it starts and yellow if it cannot read $D509 correctly.
// See docs/hardware.md.
enum { DL_READY = 2, DL_CORE1, DL_INIT, DL_FRAME, DL_ALIVE, DIAG_LINES = 8 };

static void diag_text_at(uint8_t *w, int line, int col, const char *s) {
    uint8_t *p = w + WIN_FREE + line * 40 + col;
    for (; *s && col < 40; s++, col++) *p++ = (uint8_t)(*s >= 32 && *s < 96 ? *s - 32 : *s);   // ASCII -> screen code
}
static void diag_number_at(uint8_t *w, int line, int col, uint32_t n, int digits) {
    uint8_t *p = w + WIN_FREE + line * 40 + col + digits;
    while (digits--) {
        *--p = (uint8_t)('0' - 32 + n % 10);
        n /= 10;
    }
}
// Core 1, until the first swap: writes only to the buffer being shown (win[0])
static void diag(int line, const char *s) {
    if (!swaps) diag_text_at(win[0], line, 0, s);
}
static void diag_screen(uint8_t *w) {
    uint8_t *dl = w + WIN_DL;
    int k = 0;
    dl[k++] = 0x70;
    dl[k++] = 0x70;
    dl[k++] = 0x70;
    dl[k++] = 0x42;                                // GR.0 with screen memory at $A000
    dl[k++] = ATARI_ADDR(WIN_FREE) & 0xFF;
    dl[k++] = ATARI_ADDR(WIN_FREE) >> 8;
    for (int i = 1; i < DIAG_LINES; i++) dl[k++] = 0x02;
    dl[k++] = 0x41;
    dl[k++] = ATARI_ADDR(WIN_DL) & 0xFF;
    dl[k++] = ATARI_ADDR(WIN_DL) >> 8;
    uint8_t *pg = w + WIN_PAGE;
    pg[PG_COLOR + C_PF1] = 0x0E;                   // white letters
    pg[PG_COLOR + C_PF2] = 0x84;                   // on blue
    pg[PG_COLOR + C_BK] = 0x00;
    pg[PG_DMACTL] = 0x22;
    pg[PG_CHBASE] = 0xE0;                          // the Atari's own character set
    diag_text_at(w, 0, 0, "ACCEL - BOOT DIAGNOSTICS");
    diag_text_at(w, 1, 0, "ATARI BUS AND BIOS: OK");
    diag_text_at(w, DL_READY, 0, "PICO READY AT       MS");
    diag_text_at(w, DL_CORE1, 0, "CORE 1: NOT STARTED");
    diag_text_at(w, DL_INIT, 0, "GAME: NOT STARTED");
    diag_text_at(w, DL_FRAME, 0, "FIRST FRAME: NO");
    diag_text_at(w, DL_ALIVE, 0, "CORE 1 ALIVE:       S");
}

// ------------------------------------------------------------ core 1
static void core1_main(void) {
    const AccelGame *game = &accel_game;
    diag(DL_CORE1, "CORE 1: RUNNING    ");
    diag(DL_INIT, "GAME: IN INIT    ");
    game->init();
    diag(DL_INIT, "GAME: INIT OK    ");
    absolute_time_t last = get_absolute_time(), sec = last;
    int frames = 0, fps = 0;
    for (;;) {
        while (frame_ready)                          // wait for the buffer swap
            if (!swaps) diag_number_at(win[0], DL_ALIVE, 14, to_ms_since_boot(get_absolute_time()) / 1000, 5);
        __dmb();
        uint8_t *back = win[front ^ 1];
        absolute_time_t now = get_absolute_time();
        float dt = absolute_time_diff_us(last, now) * 1e-6f;
        last = now;
        if (++frames, absolute_time_diff_us(sec, now) >= 1000000) {
            fps = frames;
            frames = 0;
            sec = now;
        }
        AccelInput in = { { in_regs[1], in_regs[2] }, in_regs[3], key_latch, fps };
        key_latch = 0xFF;
        game->update(&in, dt);
        game->render(back);
        __dmb();
        frame_ready = 1;
        diag(DL_FRAME, "FIRST FRAME: READY, NOT TAKEN BY VBI");
    }
}

// ------------------------------------------------------------ core 0
// Timing critical and proven on real hardware: do not change it without an Atari at hand.
static void __not_in_flash_func(bus_loop)(void) {
    const uint8_t *cur = win[front];
    uint32_t pins, last;
    for (;;) {
        // wait for PHI2 high: address and selects are already stable
        while (!((pins = gpio_get_all()) & PHI2_MASK)) ;

        if (!(pins & S5_MASK)) {
            if (pins & RW_MASK) {                     // read from $A000-$BFFF (6502 or ANTIC)
                gpio_set_dir_out_masked(DATA_MASK);
                gpio_put_masked(DATA_MASK, (uint32_t)cur[pins & ADDR_MASK] << DATA_SHIFT);
                while (gpio_get_all() & PHI2_MASK) ;
                gpio_set_dir_in_masked(DATA_MASK);
            } else {
                while (gpio_get_all() & PHI2_MASK) ;  // write to the window: ignored
            }
        } else if (!(pins & CCTL_MASK)) {
            uint32_t reg = pins & 0xFF;
            if (pins & RW_MASK) {                     // read from $D5xx
                uint32_t val = reg == 0x08 ? frame_ready :
                               reg == 0x09 ? ACCEL_PROTOCOL_VERSION : 0xFF;
                gpio_set_dir_out_masked(DATA_MASK);
                gpio_put_masked(DATA_MASK, val << DATA_SHIFT);
                while (gpio_get_all() & PHI2_MASK) ;
                gpio_set_dir_in_masked(DATA_MASK);
            } else {                                  // write: data is valid as PHI2 falls
                last = pins;
                while ((pins = gpio_get_all()) & PHI2_MASK) last = pins;
                uint32_t data = (last & DATA_MASK) >> DATA_SHIFT;
                if (reg == 0x00) {
                    if (frame_ready) {
                        front ^= 1;
                        cur = win[front];
                        swaps++;
                        __dmb();
                        frame_ready = 0;
                    }
                } else if (reg < 8) {
                    in_regs[reg] = (uint8_t)data;
                    if (reg == 0x04 && data != 0xFF) key_latch = (uint8_t)data;
                }
            }
        }
    }
}

int main(void) {
    gpio_init_mask(INIT_GPIO_MASK);
    gpio_set_dir_in_masked(ADDR_MASK | DATA_MASK | CCTL_MASK | PHI2_MASK | RW_MASK | S4_MASK | S5_MASK);
#if RD4_PIN >= 0
    gpio_set_dir(RD4_PIN, GPIO_OUT);
#endif
    gpio_set_dir(RD5_PIN, GPIO_OUT);
#if RD4_PIN >= 0
    gpio_put(RD4_PIN, 0);
#endif
    gpio_put(RD5_PIN, 0);
#ifdef ACCEL_BOARD_PCB
    // signals always arrive through buffers: no need for the Pico's internal resistors
    for (int pin = 0; pin < 32; pin++)
        if ((INPUT_MASK | DATA_MASK) & (1u << pin)) gpio_disable_pulls(pin);
#endif

    for (int i = 0; i < 2; i++) {
        memset(win[i], 0, WIN_BIOS);
        memcpy(win[i] + WIN_BIOS, bios_rom, WIN_BIOS_SIZE);
        diag_screen(win[i]);
    }

#ifdef ACCEL_BOARD_PCB
    // Without an Atari the PHI2 buffer input floats, so it cannot be used to decide. The Pico 2
    // reports USB power on GP24, and with the Atari there is none (VBUS is not connected).
    gpio_init(PICO_VBUS_PIN);
    gpio_set_dir(PICO_VBUS_PIN, GPIO_IN);
    sleep_ms(2);
    if (gpio_get(PICO_VBUS_PIN)) reset_usb_boot(0, 0);
#else
    // are we inside an Atari? (PHI2 active within 100 ms)
    bool atari = false;
    while (to_ms_since_boot(get_absolute_time()) < 100)
        if (gpio_get(PHI2_PIN)) { atari = true; break; }
    if (!atari) reset_usb_boot(0, 0);
#endif

    set_sys_clock_khz(250000, true);
    diag_number_at(win[0], DL_READY, 14, to_ms_since_boot(get_absolute_time()), 5);
    gpio_put(RD5_PIN, 1);                          // 8 KB cartridge present

    multicore_launch_core1(core1_main);
    bus_loop();
}
