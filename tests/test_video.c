// test_video.c - what tools/video/encode.c writes is what examples/video/main.c shows
//   test_video make <pictures> <sound>     writes a movie to convert
//   test_video play                        compares it with clip.c, twice (it starts again)
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../examples/video/main.c"

#define PICTURES 40

// Every case of the format: noise, flat blocks, shapes that move, still pictures
static int gray(int n, int x, int y) {
    if (n % 10 == 9) n--;                                                  // same as the last one
    if (n < 6) return (int)((((unsigned)(x * 73 + y * 179 + n * 283) * 2654435761u) >> 20) & 3);
    if (n < 12) return (x / 8 + y / 8 + n) & 3;
    return (x - 4 * n) * (x - 4 * n) + (y - 90) * (y - 90) < 1600 ? 3 - n % 4 : n / 20;
}

int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "make")) {
        FILE *v = fopen(argv[2], "wb"), *a = fopen(argv[3], "wb");
        if (!v || !a) return 2;
        for (int n = 0; n < PICTURES; n++)
            for (int y = 0; y < VID_H; y++)
                for (int x = 0; x < VID_W; x++) fputc(gray(n, x, y) * 85, v);
        for (int i = 0; i < PICTURES * 22050 / 30; i++) {                  // an A4
            int s = (int)(12000 * sin(i * 6.283185307 * 440 / 22050));
            for (int side = 0; side < 2; side++) { fputc(s & 255, a); fputc(s >> 8 & 255, a); }
        }
        return fclose(v) || fclose(a);
    }
    int in_tune = 0;
    accel_game.init();
    for (int t = 0; t < 2 * PICTURES * VID_TICKS; t++) {
        AccelInput none = { { 0x1F, 0x1F }, 7, 0xFF, 60 };
        accel_game.update(&none, 1.0f / 60);
        int n = t / VID_TICKS % PICTURES;
        for (int y = 0; y < GFX_H; y++)
            for (int x = 0; x < GFX_W; x++) {
                int want = x < VID_X || x >= VID_X + VID_W ? 0 : gray(n, x - VID_X, y);
                if (gfx_pixels[y][x] != want) {
                    printf("tick %d, x %d, y %d: %d instead of %d\n", t, x, y, gfx_pixels[y][x], want);
                    return 1;
                }
            }
        in_tune += pokey[4] == 72 && (pokey[5] & 0xF0) == 0xA0 && (pokey[5] & 15) > 5;    // 438 Hz
    }
    printf("%d pictures, melody in tune in %d of %d ticks\n", PICTURES, in_tune, 2 * PICTURES * VID_TICKS);
    return in_tune < 2 * PICTURES * VID_TICKS * 9 / 10;
}
