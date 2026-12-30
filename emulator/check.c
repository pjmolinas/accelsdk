// SPDX-License-Identifier: GPL-2.0-or-later   (links with atari800, see README.md)
// check.c - runs the game on the emulated Atari and compares every frame with the preview
//
// The preview (host/preview.h) is ideal; atari800 emulates ANTIC and GTIA cycle by cycle. A
// different pixel means that a color change arrived too late on the real machine.
//   usage: check <palette.act> <script> <seconds> <render_us> [output directory]
// With an output directory it also saves f00000.ppm... and sound.wav.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "emu.h"
#include "colours.h"
#include "preview.h"
#include "script.h"

// atari800's screen has 384 columns (2 per color clock); color clock 48 is column 32
#define SCREEN_COL 32
#define SCREEN_ROW(line) ((line) - 8)

static FILE *wav;
static unsigned wav_bytes;
static void put16(unsigned v) { fputc(v & 0xFF, wav); fputc(v >> 8 & 0xFF, wav); }
static void put32(unsigned v) { put16(v & 0xFFFF); put16(v >> 16); }
static void wav_header(void) {
    unsigned ch = (unsigned)libatari800_get_num_sound_channels(), hz = (unsigned)libatari800_get_sound_frequency();
    unsigned bps = (unsigned)libatari800_get_sound_sample_size();
    fseek(wav, 0, SEEK_SET);
    fputs("RIFF", wav); put32(36 + wav_bytes); fputs("WAVEfmt ", wav); put32(16);
    put16(1); put16(ch); put32(hz); put32(hz * ch * bps); put16(ch * bps); put16(bps * 8);
    fputs("data", wav); put32(wav_bytes);
}

static int save_frame(const char *dir, int n) {
    char path[1024];
    snprintf(path, sizeof path, "%s/f%05d.ppm", dir, n);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return 0; }
    const UBYTE *s = libatari800_get_screen_ptr();
    fprintf(f, "P6 336 224 255\n");
    for (int y = 8; y < 232; y++)
        for (int x = 24; x < 360; x++) {
            int c = s[y * 384 + x];
            UBYTE rgb[3] = { (UBYTE)Colours_GetR(c), (UBYTE)Colours_GetG(c), (UBYTE)Colours_GetB(c) };
            fwrite(rgb, 3, 1, f);
        }
    return fclose(f) == 0;
}

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: check <palette> <script> <seconds> <render_us> [dir]\n"); return 2; }
    const char *script = argv[2], *dir = argc > 5 ? argv[5] : NULL;
    int frames = (int)(atof(argv[3]) * 60);
    cart_render_us = atoi(argv[4]);
    if (!script_valid(script)) { fprintf(stderr, "invalid input script: %s\n", script); return 2; }
    if (!emu_start(argv[1])) return 1;
    if (dir) {
        char path[1024];
        snprintf(path, sizeof path, "%s/sound.wav", dir);
        if (!(wav = fopen(path, "wb"))) { perror(path); return 1; }
        wav_header();
    }

    preview_font = libatari800_get_main_memory_ptr() + 0xE000;
    long compared = 0, different = 0, pixels = 0, first_swaps = 0;
    int boot = -1, failed = 0;
    for (int n = 0; n < frames + (boot < 0 ? 600 : boot); n++) {
        // the script counts from the first frame the game shows, not from power-up
        if (boot < 0 && cart_swaps() > 0) { boot = n; first_swaps = cart_swaps(); }
        AccelInput si;
        script_input(boot < 0 ? "" : script, n - boot, &si);
        input_template_t in;
        libatari800_clear_input_array(&in);
        in.joy0 = ~si.joy[0] & 15; in.trig0 = !(si.joy[0] & 16);
        in.joy1 = ~si.joy[1] & 15; in.trig1 = !(si.joy[1] & 16);
        in.start = !(si.consol & 1); in.select = !(si.consol & 2); in.option = !(si.consol & 4);

        cart_poll();
        static uint8_t shown[WIN_SIZE];                       // the window ANTIC shows in this frame
        memcpy(shown, libatari800_get_main_memory_ptr() + 0xA000, WIN_SIZE);
        if (!libatari800_next_frame(&in) && boot >= 0) {
            fprintf(stderr, "frame %d: the Atari stopped: %s\n", n - boot, libatari800_error_message());
            failed = 1;
            break;
        }
        if (boot < 0) continue;
        int frame = n - boot;
        if (cart_swaps() > first_swaps + 1) {
            static uint8_t ideal[PREVIEW_LINES][PREVIEW_W];
            const char *error = preview_frame(shown, ideal);
            if (error) { fprintf(stderr, "frame %d: %s\n", frame, error); failed = 1; break; }
            const UBYTE *s = libatari800_get_screen_ptr();
            long bad = 0;
            int bad_line = 0, bad_x = 0;
            for (int l = 0; l < PREVIEW_LINES; l++)
                for (int x = 0; x < 2 * PREVIEW_W; x++)
                    if (s[SCREEN_ROW(l + 8) * 384 + SCREEN_COL + x] != preview_pixel(ideal, l, x) && bad++ == 0) { bad_line = l + 8; bad_x = x / 2; }
            compared++;
            if (bad) {
                pixels += bad;
                if (different++ < 5)
                    fprintf(stderr, "frame %d: %ld pixels differ, first at scan line %d (image row %d), column %d\n",
                            frame, bad, bad_line, bad_line - 40, bad_x);
            }
        }
        if (dir) {
            if (!save_frame(dir, frame)) { failed = 1; break; }
            int len = libatari800_get_sound_buffer_len();
            fwrite(libatari800_get_sound_buffer(), 1, (size_t)len, wav);
            wav_bytes += (unsigned)len;
        }
    }
    if (boot < 0) { fprintf(stderr, "the game never showed a frame\n"); failed = 1; }
    printf("%s: %ld frames compared, %ld with differences (%ld pixels), %d fps\n",
           accel_game.name, compared, different, pixels, cart_fps());
    if (wav) { wav_header(); fclose(wav); }
    libatari800_exit();
    return failed || different ? 1 : 0;
}
