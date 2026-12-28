// demo.h - what the parts of ACCELERANDO share
#pragma once
#include <stdint.h>
#include <string.h>
#include "accel.h"
#include "accel_gfx.h"

// ---------------------------------------------------------------- video.c
// The picture has 168 scan lines (84 pairs). One DLI program runs down the whole screen: it
// changes registers on every line or pair, and plays one sound sample per line.
//   V_256   80x84, 256 colors: a GR.9 line (brightness) and a GR.11 line (hue) for each row
//   V_16    80x168, 16 shades in gfx_pixels (even columns), with the hue of each pair in row_reg[0]
//   V_FOUR  160x168 mode E, indices 0-3 in gfx_pixels. row_reg = background, PF0, PF1, PF2
//   V_NINE  80x168 GR.10, indices 0-8 (even columns). row_reg = index 8, index 0, index 4, index 5
#define ROWS   168
#define PAIRS  84
#define CW     80
typedef enum { V_256, V_16, V_FOUR, V_NINE } Video;
extern Video video;
extern uint8_t c8[PAIRS][CW];             // V_256: hue << 4 | brightness
extern uint8_t row_reg[4][PAIRS];
extern uint8_t nine[9];                   // V_NINE: colors that do not change with the row
void video_present(uint8_t *win, int fade, int flash, const uint8_t *samples);   // fade 0-16, flash 0-15
void c8_text(int x, int y, const char *s, uint8_t color);

// ---------------------------------------------------------------- music.c
#define LINE_SAMPLES 262                  // one sample per scan line; the last ones fall in the blank
typedef struct {
    int part;                             // current part of the song
    int step;                             // 1/16 notes since the start of the part
    int beat;                             // beats since the start of the part, in 1/256
    int beats;                            // length of the part, in beats
    int frame;                            // frames since the start of the part
    int kick, snare;                      // 255 on the hit, then they fade
} Clock;
extern Clock now;
void music_init(void);
void music_go(int part);
void music_tick(void);                    // 1/60 s
extern uint8_t music_samples[LINE_SAMPLES];
extern uint8_t music_pokey[9];
enum { P_BOOT, P_RISE, P_TITLE, P_TUNNEL, P_VOXEL, P_KNOT, P_DOTS, P_RAY, P_CITY, P_JULIA, P_FINALE, P_CREDITS, P_COUNT };

// ---------------------------------------------------------------- math (main.c)
#define ONE 4096
extern int16_t sine[1280];                // 1024 steps per turn, 4096 = 1.0
static inline int isin(int a) { return sine[a & 1023]; }
static inline int icos(int a) { return sine[(a & 1023) + 256]; }
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int ease(int t) {           // smooth step, 0-256
    t = clampi(t, 0, 256);
    return t * t * (768 - 2 * t) >> 16;
}
static inline uint32_t hash2(uint32_t x, uint32_t y) {
    uint32_t h = x * 374761393u + y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
void caption(const char *a);              // name of the effect, in the first bars of a part

// ---------------------------------------------------------------- effects
// Every one draws a complete frame. t = frames, b = beats in 1/256.
void boot_draw(int t);
void title_draw(int t, int b, int rising);
void credits_draw(int t);
void pixel_init(void);
void tunnel_draw(int t, int b);
void julia_draw(int t, int b);
void plasma_draw(int t, int b);
void voxel_init(void);
void voxel_draw(int t, int b);
void ray_init(void);
void ray_draw(int t, int b);
void knot_init(void);
void knot_draw(int t, int b);
void city_draw(int t, int b);
void dots_init(void);
void dots_draw(int t, int b);
void dots_sphere(int t, int cy, int size);
