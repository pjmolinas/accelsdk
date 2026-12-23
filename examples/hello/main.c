// hello - the smallest complete ACCEL game. "tools/accel new" copies this file.
#include "accel.h"
#include "accel_gfx.h"
#include "accel_pad.h"
#include "accel_snd.h"

enum { SKY, WHITE, YELLOW, RED };                          // color indices
static const uint8_t colors[] = { 0x94, 0x0E, 0x1C, 0x36 };   // and their Atari colors

static const GfxSprite face = { 9, 9, "..22222.."
                                      ".2222222."
                                      "222222222"
                                      "220222022"
                                      "222222222"
                                      "202222202"
                                      "220000022"
                                      ".2222222."
                                      "..22222..", .tall = 3 };

static const SndFx beep = { .pitch = 60, .shape = SND_PURE, .volume = 10, .slide = -2, .frames = 12 };

static int x, y;

static void init(void) {
    gfx_mode(GFX_GR10);                                    // 9 colors
    gfx_palette(colors, sizeof colors);
    for (int i = 0; i < 4; i++)                            // the sky gets lighter further down
        gfx_split(40 + 36 * i, SKY, (uint8_t)(0x96 + 2 * i));
    snd_stop();
    x = 72;
    y = 100;
}

static void update(const AccelInput *in, float dt) {
    (void)dt;
    pad_update(in);
    int held = pad_held(0);
    if ((held & PAD_LEFT) && x > 0) x -= 2;
    if ((held & PAD_RIGHT) && x < GFX_W - gfx_sprite_width(&face)) x += 2;
    if ((held & PAD_UP) && y > 40) y -= 2;
    if ((held & PAD_DOWN) && y < GFX_H - gfx_sprite_height(&face)) y += 2;
    if (pad_pressed(0) & PAD_FIRE) snd_fx(0, &beep);
    snd_tick();
}

static void render(uint8_t *win) {
    gfx_clear(SKY);
    gfx_text_center(12, "HELLO ATARI", WHITE);
    gfx_sprite(&face, x, y, 0);
    if (pad_held(0) & PAD_FIRE) gfx_text_center(164, "BEEP!", RED);
    gfx_present(win);
    snd_present(win);
}

const AccelGame accel_game = { "Hello", init, update, render };
