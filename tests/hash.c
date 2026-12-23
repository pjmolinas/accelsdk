// hash.c - fingerprint of everything a game writes in 900 frames, to notice unintended changes
#include <stdio.h>
#include <string.h>
#include "accel.h"
#include "script.h"

int main(int argc, char **argv) {
    static uint8_t win[2][WIN_SIZE];
    uint64_t h = 14695981039346656037ull;
    accel_game.init();
    for (int n = 0; n < 900; n++) {
        AccelInput in = { .key = 0xFF, .fps = 60 };
        script_input(argc > 1 ? argv[1] : "", n, &in);
        accel_game.update(&in, 1.0f / 60);
        accel_game.render(win[n & 1]);
        for (int i = 0; i < WIN_BIOS; i++) h = (h ^ win[n & 1][i]) * 1099511628211ull;
    }
    printf("%s %016llx\n", accel_game.name, (unsigned long long)h);
    return 0;
}
