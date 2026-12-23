// shot.c - runs a game on the PC without an emulator and saves one frame
//
// Also checks that every frame is a valid window and that the game never touches the BIOS.
//   usage: shot <script or ""> <frame> <out.ppm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "accel.h"
#include "bios_rom.h"
#include "preview.h"
#include "script.h"

#define FIRST 8                // scan line 16, like the emulator's visible area
#define ROWS 224

int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: shot <script> <frame> <out.ppm>\n"); return 2; }
    const char *script = argv[1];
    int last = atoi(argv[2]);
    if (!script_valid(script)) { fprintf(stderr, "invalid input script: %s\n", script); return 2; }

    static uint8_t win[2][WIN_SIZE], image[PREVIEW_LINES][PREVIEW_W];
    for (int i = 0; i < 2; i++) memcpy(win[i] + WIN_BIOS, bios_rom, WIN_BIOS_SIZE);
    accel_game.init();
    for (int n = 0; n <= last; n++) {
        uint8_t *w = win[n & 1];
        AccelInput in = { .key = 0xFF, .fps = 60 };
        script_input(script, n, &in);
        accel_game.update(&in, 1.0f / 60);
        accel_game.render(w);
        const char *error = memcmp(w + WIN_BIOS, bios_rom, WIN_BIOS_SIZE) ? "the game overwrote the BIOS (WIN_BIOS)"
                                                                          : preview_frame(w, image);
        if (error) { fprintf(stderr, "%s, frame %d: %s\n", accel_game.name, n, error); return 1; }
    }
    FILE *f = fopen(argv[3], "wb");
    if (!f) { perror(argv[3]); return 1; }
    fprintf(f, "P6 %d %d 255\n", 2 * PREVIEW_W, ROWS);
    for (int y = FIRST; y < FIRST + ROWS; y++)
        for (int x = 0; x < 2 * PREVIEW_W; x++) fwrite(atari_palette[image[y][x / 2] >> 1], 1, 3, f);
    fclose(f);
    printf("%s: %d frames OK\n", accel_game.name, last + 1);
    return 0;
}
