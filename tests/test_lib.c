// test_lib.c - unit tests for the library
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "accel_gfx.h"
#include "accel_math.h"
#include "accel_pad.h"
#include "accel_save.h"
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

static void test_mix(void) {
    for (int m = 0; m < 2; m++) {
        gfx_mode(m ? GFX_MODE_E : GFX_GR10);
        for (int level = 0; level <= 8; level++) {
            gfx_clear(0);
            gfx_mix(2, level);
            gfx_rect(3, 5, 150, 160, 1);                                   // not aligned to anything
            int total = 150 * 160, want = total * level / 8;
            CHECK(count(1) + count(2) == total && count(2) >= want - 170 && count(2) <= want + 170);
            CHECK(count(0) == GFX_W * GFX_H - total);
        }
        gfx_mix(2, 4);
        gfx_clear(0);
        gfx_text(0, 0, "SOLID", 1);
        CHECK(count(2) == 0);
        gfx_rect(0, 100, 8, 8, 1);
        CHECK(count(2) == 32);
    }
    gfx_mode(GFX_GR10);                                                    // turns it off
    gfx_rect(0, 0, GFX_W, GFX_H, 1);
    CHECK(count(1) == GFX_W * GFX_H);
}

static void test_panel_and_caption(void) {
    static uint8_t win[WIN_SIZE];
    const uint8_t *pg = win + WIN_PAGE;
    gfx_mode(GFX_GR10);
    gfx_split(30, 0, 0x22);
    gfx_clear(0);
    gfx_panel(24, (const uint8_t[]){ 0, 2, 4, 6 });
    gfx_caption("Az", 0x90, 0x0E);
    for (int i = 0; i < 4; i++) gfx_pixels[GFX_H - 1][i] = (uint8_t)i;
    gfx_present(win);
    CHECK(win[0x10 + 183 * 40] == 0x1B && pg[PG_DLIVEC + 1] == 0xBE);
    CHECK(win[0x1CD0 + 19] == 'A' - 32 && win[0x1CD0 + 20] == 'z' && win[0x1CD0] == 0);
    gfx_panel(0, NULL);
    gfx_caption(NULL, 0, 0);
    gfx_present(win);
    CHECK(pg[PG_DLIVEC + 1] == 0 && pg[DLI_TAB_PM(0)] == 0x22);            // the split is back
    gfx_mode(GFX_MODE_E);
    gfx_panel(24, (const uint8_t[]){ 0, 2, 4, 6 });                        // not in mode E
    gfx_present(win);
    CHECK(pg[PG_DLIVEC + 1] == 0);
}

static void test_math(void) {
    double worst = 0, worst_angle = 0;
    for (int a = -70000; a < 70000; a += 7) {
        worst = fmax(worst, fabs(math_sin(a) - 16384 * sin(a * M_PI / 32768)));
        worst = fmax(worst, fabs(math_cos(a) - 16384 * cos(a * M_PI / 32768)));
        double r = 300 + fabs(a * 30000.0);
        int x = (int)(r * cos(a * M_PI / 32768)), y = (int)(r * sin(a * M_PI / 32768));
        if (r > 1e5) worst_angle = fmax(worst_angle, abs(math_turn(a, math_atan2(y, x))));
    }
    CHECK(worst < 2.6 && worst_angle <= 4);                                // 4 units = 0.02 degrees
    CHECK(math_atan2(0, 0) == 0 && math_atan2(0, 5) == 0 && math_atan2(5, 0) == 0x4000 && math_atan2(0, -5) == 0x8000 && math_atan2(-5, 0) == 0xC000);
    CHECK(math_atan2(INT32_MIN, INT32_MIN) == 0xA000);
    CHECK(math_turn(65000, 100) == 636 && math_turn(100, 65000) == -636);
    for (uint32_t i = 0; i < 70000; i++) CHECK(math_sqrt(i * i < i ? 0 : i * i) == (i < 65536 ? i : math_sqrt(i * i < i ? 0 : i * i)));
    CHECK(math_sqrt(99) == 9 && math_sqrt(UINT32_MAX) == 65535);
    math_seed(5);
    uint32_t first = math_random();
    int seen[6] = { 0 };
    for (int i = 0; i < 6000; i++) seen[math_range(-2, 3) + 2]++;
    for (int i = 0; i < 6; i++) CHECK(seen[i] > 850 && seen[i] < 1150);
    CHECK(math_range(4, 4) == 4);
    (void)math_range(INT32_MIN, INT32_MAX);
    math_seed(5);
    CHECK(math_random() == first);
}

static void test_save(void) {
    static uint8_t a[SAVE_MAX + 1], b[SAVE_MAX + 1];
    CHECK(!save_read(0, b, 4));
    for (int size = 1; size <= SAVE_MAX; size += size < 600 ? 1 : 97) {
        int slot = size % SAVE_SLOTS;
        for (int i = 0; i < size; i++) a[i] = (uint8_t)(i * 7 + size);
        memset(b, 0, sizeof b);
        CHECK(save_write(slot, a, size) && save_read(slot, b, size) && !memcmp(a, b, (size_t)size) && b[size] == 0);
        CHECK(!save_read(slot, b, size == 1 ? 2 : size - 1));
    }
    CHECK(save_write(15, a, SAVE_MAX) && save_read(15, b, SAVE_MAX));
    CHECK(!save_write(16, a, 4) && !save_write(-1, a, 4) && !save_write(0, a, SAVE_MAX + 1) && !save_write(0, a, 0));
    save_erase(15);
    CHECK(!save_read(15, b, SAVE_MAX));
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

    CHECK(snd_play(2, &fx, 5) && !snd_play(2, &fx, 4) && snd_play(2, &fx, 5));
    for (int i = 0; i < 4; i++) snd_tick();
    CHECK(snd_play(2, &fx, 0));                                            // the other one ended
    for (int n = NOTE_C1; n <= NOTE_B2; n++) {
        snd_bass(0, n, 15, 10);
        snd_present(win);
        double f = 1789773.0 / 28 / (15 * (a[0] + 1)), want = 440 * pow(2, (n - NOTE_A4) / 12.0);
        CHECK(fabs(12 * log2(f / want)) < 0.4 && (a[0] + 1) % 3 && (a[0] + 1) % 5);
    }

    static const uint8_t data[100] = { 0xF1, 0x2E };
    SndSample s = { data, 200 };
    gfx_mode(GFX_GR10);
    snd_samples(1);
    snd_sample(0, &s, 16);
    gfx_present(win);
    snd_present(win);
    CHECK((a[7] & 0xF0) == 0x10 && snd_sample_busy(0));
    gfx_present(win);
    snd_present(win);
    CHECK(!snd_sample_busy(0));
    snd_samples(0);
    gfx_present(win);
    snd_present(win);
    CHECK(a[7] == 0 && win[WIN_PAGE + PG_DLIVEC + 1] == 0);
}

int main(void) {
    test_shapes();
    test_sprites_and_text();
    test_mix();
    test_present();
    test_panel_and_caption();
    test_pad();
    test_sound();
    test_math();
    test_save();
    printf("library: %s\n", failures ? "FAILED" : "OK");
    return failures != 0;
}
