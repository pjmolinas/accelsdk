// accel_gfx.h - drawing and video modes
//
// You draw into gfx_pixels, a 160x184 image with one color index per byte. gfx_present()
// turns it into what ANTIC and GTIA need: screen memory, display list, colors and DLIs.
//
//   GFX_GR10     9 colors (indices 0-8), 80 pixels across: every pair of image columns
//                becomes one screen pixel. Coordinates still go from 0 to 159.
//   GFX_MODE_E   4 colors (indices 0-3), 160 pixels across.
//
// In both modes color 0 is the background and also the border. Pixels are not square: one
// image column is about 1.7 times as wide as a row is tall.
#pragma once
#include <stdint.h>
#include "accel.h"

#define GFX_W 160
#define GFX_H 184

typedef enum { GFX_GR10, GFX_MODE_E } GfxMode;

extern uint8_t gfx_pixels[GFX_H][GFX_W];      // write here directly if you need to

// ---------------------------------------------------------------- setup
void gfx_mode(GfxMode mode);                  // also resets palette, splits, remap and clip
GfxMode gfx_current_mode(void);
void gfx_palette(const uint8_t *colors, int count);   // Atari colors for indices 0, 1, 2...
void gfx_color(int index, uint8_t color);             // changes a single index

// From 'row' downwards, index 'index' shows 'color' instead (done with a DLI). Splits stay
// until gfx_splits_clear(). Up to 16 different rows and 64 changes. Returns 0 if it does not fit.
// Only these indices change cleanly at the edge of the row:
//   GFX_MODE_E: 0, 1 and 2      GFX_GR10: 0, 4, 5 and 8
// The others are written too late for part of that row ("tools/accel check" shows it).
int  gfx_split(int row, int index, uint8_t color);
void gfx_splits_clear(void);

// Translates the 16 possible values in gfx_pixels to color indices when presenting.
// NULL = no translation. Useful to draw once and show in both modes.
void gfx_remap(const uint8_t map[16]);

// GR.10 only: how a pair of columns becomes one pixel.
//   GFX_PAIR_KEEP  the left one, unless it is color 0 and the right one is not (default:
//                  one-column details do not disappear)
//   GFX_PAIR_LEFT  always the left one
typedef enum { GFX_PAIR_KEEP, GFX_PAIR_LEFT } GfxPair;
void gfx_pair(GfxPair rule);

// ---------------------------------------------------------------- drawing
typedef struct { int x, y; } GfxPoint;

void gfx_clear(uint8_t c);                             // fills everything, ignores the clip
void gfx_clip(int x, int y, int w, int h);             // limits all drawing below
void gfx_clip_reset(void);
void gfx_pixel(int x, int y, uint8_t c);
void gfx_rect(int x, int y, int w, int h, uint8_t c);
void gfx_line(int x0, int y0, int x1, int y1, uint8_t c);
void gfx_poly(const GfxPoint *p, int n, uint8_t c);    // filled, convex, 3 to 16 vertices
void gfx_poly_q8(const GfxPoint *p, int n, uint8_t c); // same, coordinates in 1/256 pixel

// Sprites are drawn as text: '0'-'9' and 'A'-'F' are color indices, anything else is
// transparent. Rows follow each other without separators:
//   static const GfxSprite ball = { 4, 3, ".11."
//                                         "1221"
//                                         ".11.", .tall = 3 };
// In GR.10 each sprite pixel covers two image columns, so it is always fully visible.
// Pixels are wide (about 3.4:1 in GR.10, 1.7:1 in mode E). 'tall' repeats every row that many
// times: with 3 in GR.10 and 2 in mode E the art looks on screen about as it does in the
// source. Leave it out to draw each row once and use all the vertical detail.
typedef struct { int w, h; const char *art; int tall; } GfxSprite;
enum { GFX_FLIP_X = 1, GFX_FLIP_Y = 2 };
void gfx_sprite(const GfxSprite *s, int x, int y, int flags);
int  gfx_sprite_width(const GfxSprite *s);             // in image columns, for the current mode
int  gfx_sprite_height(const GfxSprite *s);            // in rows

// Built-in 3x5 font: A-Z (lowercase is shown as uppercase), 0-9 and  ! ' - . / : < >
// gfx_text uses letters 8 columns apart and 15 rows tall (20 per line). gfx_text_ex takes
// the size in columns and rows of each font pixel.
void gfx_text(int x, int y, const char *s, uint8_t c);
void gfx_text_ex(int x, int y, const char *s, uint8_t c, int sx, int sy);
void gfx_text_center(int y, const char *s, uint8_t c);
int  gfx_text_width(const char *s, int sx);
void gfx_number(int x, int y, int value, int digits, uint8_t c);   // pads with zeros

// ---------------------------------------------------------------- output
// Writes the whole frame into the window: call it at the end of render(). It clears the
// frame page, so snd_present() goes after it.
void gfx_present(uint8_t *win);
