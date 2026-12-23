// test_lib.c - unit tests for the library
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "accel_gfx.h"
#include "accel_pad.h"
#include "accel_snd.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

static int count(uint8_t c) {
    int n = 0;
    for (int i = 0; i < GFX_W * GFX_H; i++) n += gfx_pixels[0][i] == c;
    return n;
}

static void test_shapes(void) {
    gfx_mode(GFX_MODE_E);
    gfx_clear(0);
    gfx_rect(-5, -5, 10, 10, 1);
    CHECK(count(1) == 25 && gfx_pixels[4][4] == 1 && gfx_pixels[5][5] == 0);
    gfx_rect(155, 180, 50, 50, 2);
    CHECK(count(2) == 5 * 4);
    gfx_rect(300, 10, 5, 5, 3);
    gfx_rect(10, 10, -4, 5, 3);
    CHECK(count(3) == 0);

    // a polygon with the corners of a rectangle paints the same pixels, in both directions
    gfx_clear(0);
    gfx_poly((GfxPoint[]){ { 10, 20 }, { 30, 20 }, { 30, 50 }, { 10, 50 } }, 4, 1);
    CHECK(count(1) == 20 * 30 && gfx_pixels[20][10] == 1 && gfx_pixels[49][29] == 1);
    gfx_poly((GfxPoint[]){ { 10, 50 }, { 30, 50 }, { 30, 20 }, { 10, 20 } }, 4, 2);
    CHECK(count(2) == 20 * 30 && count(1) == 0);

    // two triangles that share a diagonal: no gaps and no overlap
    gfx_clear(0);
    gfx_poly((GfxPoint[]){ { 3, 7 }, { 141, 7 }, { 141, 160 } }, 3, 1);
    int first = count(1);
    gfx_poly((GfxPoint[]){ { 3, 7 }, { 141, 160 }, { 3, 160 } }, 3, 2);
    CHECK(count(1) == first && count(1) + count(2) == 138 * 153);

    // far outside coordinates neither crash nor paint
    gfx_clear(0);
    gfx_poly((GfxPoint[]){ { 1000000, 0 }, { 2000000, 50 }, { 1000000, 100 } }, 3, 1);
    CHECK(count(1) == 0);

    gfx_clear(0);
    gfx_line(0, 0, 9, 9, 1);
    CHECK(count(1) == 10);
    gfx_clip(5, 5, 2, 2);
    gfx_line(0, 0, 9, 9, 2);
    gfx_pixel(0, 0, 2);
    CHECK(count(2) == 2);
    gfx_clip_reset();
}

static void test_sprites_and_text(void) {
    static const GfxSprite s = { 3, 2, "1.2"
                                       "3..", .tall = 2 };
    gfx_mode(GFX_MODE_E);
    gfx_clear(0);
    gfx_sprite(&s, 10, 10, 0);
    CHECK(gfx_pixels[10][10] == 1 && gfx_pixels[11][10] == 1 && gfx_pixels[10][11] == 0 && gfx_pixels[10][12] == 2);
    CHECK(gfx_pixels[12][10] == 3 && gfx_pixels[13][10] == 3 && gfx_sprite_width(&s) == 3 && gfx_sprite_height(&s) == 4);
    gfx_clear(0);
    gfx_sprite(&s, 10, 10, GFX_FLIP_X | GFX_FLIP_Y);
    CHECK(gfx_pixels[10][12] == 3 && gfx_pixels[12][10] == 2 && gfx_pixels[13][12] == 1);
    gfx_mode(GFX_GR10);
    gfx_clear(0);
    gfx_sprite(&s, 11, 10, 0);
    CHECK(gfx_sprite_width(&s) == 6 && gfx_pixels[10][10] == 1 && gfx_pixels[10][11] == 1 && gfx_pixels[10][12] == 0);

    gfx_clear(0);
    gfx_text(0, 0, "a", 1);
    int lower = count(1);
    gfx_clear(0);
    gfx_text(0, 0, "A", 1);
    CHECK(lower == count(1) && lower > 0);
    CHECK(gfx_text_width("AB", 2) == 14 && gfx_text_width("", 2) == 0);
    gfx_text(150, 180, "CLIPPED @#", 2);
}

static void test_present(void) {
    static uint8_t win[WIN_SIZE];
    memset(win, 0xEE, sizeof win);
    gfx_mode(GFX_MODE_E);
    gfx_palette((uint8_t[]){ 0x10, 0x20, 0x30, 0x40, 0x50 }, 5);          // the fifth does not exist
    CHECK(gfx_split(50, 1, 0x22) && gfx_split(20, 0, 0x12) && gfx_split(50, 0, 0x14) && gfx_split(20, 0, 0x16));
    CHECK(!gfx_split(0, 0, 0) && !gfx_split(GFX_H, 0, 0) && !gfx_split(5, 4, 0));
    gfx_clear(0);
    for (int i = 0; i < 4; i++) gfx_pixels[0][i] = (uint8_t)i;
    gfx_present(win);
    const uint8_t *pg = win + WIN_PAGE;
    CHECK(win[0x10] == 0x1B);
    CHECK(pg[PG_COLOR + C_BK] == 0x10 && pg[PG_COLOR + C_PF0] == 0x20 && pg[PG_COLOR + C_PF2] == 0x40 && pg[PG_PRIOR] == 0);
    CHECK(pg[DLI_TAB_BK] == 0x16 && pg[DLI_TAB_PF(0)] == 0x20);            // row 20
    CHECK(pg[DLI_TAB_BK + 1] == 0x14 && pg[DLI_TAB_PF(0) + 1] == 0x22);    // row 50, keeps what changed before
    CHECK(win[WIN_DL + 4 + 2 + 19] == 0x8E && win[WIN_BIOS] == 0xEE);      // DLI on row 19

    gfx_splits_clear();
    for (int r = 1; r <= 16; r++) CHECK(gfx_split(r, 0, 1));
    CHECK(!gfx_split(17, 0, 1) && gfx_split(16, 1, 1));

    gfx_mode(GFX_GR10);
    gfx_clear(0);
    gfx_pixels[0][1] = 5;                                                  // right column of a pair
    gfx_pixels[0][2] = 7;
    gfx_pixels[0][3] = 8;
    gfx_present(win);
    CHECK(win[0x10] == 0x57 && pg[PG_PRIOR] == 0x80);
    gfx_pair(GFX_PAIR_LEFT);
    gfx_present(win);
    CHECK(win[0x10] == 0x07);
}

static void test_pad(void) {
    AccelInput in = { { 0x1F, 0x1F }, 7, 0xFF, 60 };
    pad_update(&in);
    in.joy[0] = 0x0F; in.joy[1] = 0x1B; in.consol = 6;
    pad_update(&in);
    CHECK(pad_held(0) == (PAD_FIRE | PAD_START) && pad_pressed(0) == (PAD_FIRE | PAD_START) && pad_pressed(1) == PAD_LEFT);
    pad_update(&in);
    CHECK(pad_held(0) == (PAD_FIRE | PAD_START) && pad_pressed(0) == 0);

    float acc = 0;
    int n = 0;
    for (int i = 0; i < 600; i++) n += pad_ticks(&acc, 1.0f / 30);
    CHECK(n >= 1199 && n <= 1200);
    CHECK(pad_ticks(&acc, 5.0f) <= 7);
}

static void test_sound(void) {
    static uint8_t win[WIN_SIZE];
    const uint8_t *a = win + WIN_PAGE + PG_AUDIO;
    snd_stop();
    for (int n = NOTE_C3; n <= NOTE_C6; n++) {                             // within a third of a semitone
        snd_note(0, n, 15, 10);
        snd_present(win);
        double f = 1789773.0 / 28 / (2 * (a[0] + 1)), want = 440 * pow(2, (n - NOTE_A4) / 12.0);
        CHECK(fabs(12 * log2(f / want)) < 0.34);
    }
    SndFx fx = { .pitch = 10, .shape = SND_NOISE, .volume = 8, .slide = -4, .frames = 4 };
    snd_fx(1, &fx);
    snd_present(win);
    CHECK(a[2] == 10 && a[3] == 0x88 && snd_busy(1));
    for (int i = 0; i < 3; i++) snd_tick();
    snd_present(win);
    CHECK(a[2] == 0 && a[3] == 0x82);
    snd_tick();
    snd_present(win);
    CHECK((a[3] & 15) == 0 && !snd_busy(1));
    snd_set(1, 1, 2);
    snd_tick();
    snd_present(win);
    CHECK(a[2] == 1 && a[3] == 2);
}

int main(void) {
    test_shapes();
    test_sprites_and_text();
    test_present();
    test_pad();
    test_sound();
    printf("library: %s\n", failures ? "FAILED" : "OK");
    return failures != 0;
}
