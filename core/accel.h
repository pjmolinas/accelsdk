// accel.h - the contract between the Atari BIOS, the Pico core and a game.
//
// Cartridge window $A000-$BFFF (8 KB, double buffered, swapped during the VBI):
//   $A000-$BCFF  free for the game (7,424 bytes): screen memory, character sets...
//   $BD00-$BDFF  display list (written by the game; the BIOS points SDLSTL here)
//   $BE00-$BEFF  frame page (see PG_*): sound, colors, DLI tables
//   $BF00-$BFFF  Atari BIOS (core/bios.s) and cartridge header. Never write here.
//
// Live registers at $D5xx:
//   W $D500 swap buffers           R $D508 bit 0 = frame ready
//   W $D501 joystick 0             R $D509 protocol version
//   W $D502 joystick 1
//   W $D503 CONSOL (bits 0-2: START, SELECT, OPTION; 0 = pressed)
//   W $D504 key (CH code; $FF = none)
//
// Most games only need AccelGame from this file and draw with accel_gfx.h.
// The full specification is in docs/protocol.md.
#pragma once
#include <stdint.h>

#define ACCEL_PROTOCOL_VERSION 3

#define WIN_SIZE      0x2000
#define WIN_FREE      0x0000
#define WIN_FREE_SIZE 0x1D00
#define WIN_DL        0x1D00
#define WIN_PAGE      0x1E00
#define WIN_BIOS      0x1F00
#define WIN_BIOS_SIZE 0x0100
#define ATARI_ADDR(off) (0xA000 + (off))   // window offset -> Atari address

// Frame page (offsets inside WIN_PAGE)
#define PG_AUDIO   0x00   // 9 bytes: AUDF1,AUDC1,...,AUDF4,AUDC4,AUDCTL -> $D200-$D208
#define PG_COLOR   0x10   // 9 bytes in shadow order $02C0-$02C8:
                          //   PCOLR0-3 (COLPM0-3), COLOR0-3 (PF0-3), COLOR4 (background)
#define C_PM0 0
#define C_PM1 1
#define C_PM2 2
#define C_PM3 3
#define C_PF0 4
#define C_PF1 5
#define C_PF2 6
#define C_PF3 7
#define C_BK  8
#define PG_DMACTL  0x19   // SDMCTL: $21 narrow, $22 normal, $23 wide (+ display list DMA)
#define PG_PRIOR   0x1A   // GPRIOR: bits 6-7 = GTIA mode ($40 GR.9, $80 GR.10, $C0 GR.11)
#define PG_CHBASE  0x1B   // CHBAS (high page of the character set)
// DLI vector. If its high byte is not 0, the VBI points this frame's DLIs at that Atari
// address: 6502 code the game wrote into the window (for example, color changes on every
// line). It is entered from the OS NMI dispatcher, must save and restore A, X and Y, end
// with RTI and finish before line 248. When 0, the BIOS uses the DLI tables below.
#define PG_DLIVEC  0x1E   // 2 bytes, low byte first
// DLI tables: 16 entries each, one per DLI in screen order. Each DLI writes the background
// and PM0 right after WSYNC, then PF0-3, PM1-3 and CHBASE.
// (In GR.10 blank lines and the border show PM0, not the background.)
#define PG_DLI_MAX 16
#define DLI_TAB_BK     0x20
#define DLI_TAB_PF(n)  (0x30 + 0x10 * (n))
#define DLI_TAB_PM(n)  (0x70 + 0x10 * (n))
#define DLI_TAB_CHBASE 0xB0

// Raw joystick bits (0 = pressed). accel_pad.h offers a friendlier interface.
#define JOY_UP(j)    (!((j) & 0x01))
#define JOY_DOWN(j)  (!((j) & 0x02))
#define JOY_LEFT(j)  (!((j) & 0x04))
#define JOY_RIGHT(j) (!((j) & 0x08))
#define JOY_FIRE(j)  (!((j) & 0x10))

// The whole firmware is copied to RAM at boot. Large tables and code that rarely runs can
// stay in flash instead:
//   static const uint8_t ACCEL_FLASH_DATA(level_map)[4096] = { ... };
//   ACCEL_FLASH_CODE void build_tables(void) { ... }
// Code is optimized for speed, which can make it several times larger. For functions that stay
// in RAM but are not critical:
//   ACCEL_SMALL void draw_score(void) { ... }
#ifdef PICO_ON_DEVICE
#define ACCEL_SMALL            __attribute__((noinline, optimize("Os")))
#define ACCEL_FLASH_DATA(name) __attribute__((section(".flashdata." #name))) name
#define ACCEL_FLASH_CODE       __attribute__((noinline, section(".flashdata.accel_code")))
#else
#define ACCEL_SMALL
#define ACCEL_FLASH_DATA(name) name
#define ACCEL_FLASH_CODE
#endif

// "tools/accel bench" adds up the time since the previous mark, or since render() started,
// under this name (a literal, up to 24 different ones). Everywhere else it is nothing.
#ifdef ACCEL_BENCH
void accel_mark(const char *name);
#define ACCEL_MARK(name) accel_mark(name)
#else
#define ACCEL_MARK(name) ((void)0)
#endif

typedef struct {
    uint8_t joy[2];   // STICK | STRIG << 4
    uint8_t consol;
    uint8_t key;      // last key since the previous frame ($FF = none)
    int     fps;      // measured frames per second
} AccelInput;

typedef struct {
    const char *name;
    void (*init)(void);                                // once, at power-up
    void (*update)(const AccelInput *in, float dt);    // dt = seconds since the last frame
    void (*render)(uint8_t *win);                      // draws a complete frame into the back
                                                       // window. Must not touch WIN_BIOS.
} AccelGame;

// Every game defines exactly one of these.
extern const AccelGame accel_game;
