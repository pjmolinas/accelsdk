// SPDX-License-Identifier: GPL-2.0-or-later   (links with atari800, see README.md)
// emu.c - starts libatari800 as an NTSC 800XL with the ACCEL cartridge
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "emu.h"
#include "antic.h"
#include "atari.h"

static double clock_cycles(void) {
    return (double)Atari800_nframes * (262 * 114) + ANTIC_ypos * 114 + ANTIC_xpos;
}

int emu_start(const char *palette) {
    // a private directory with the cartridge image and an empty configuration, so the user's
    // own atari800 settings are neither read nor changed
    char dir[] = "/tmp/accel-emu-XXXXXX", cart[64], config[64];
    if (!mkdtemp(dir)) { perror("mkdtemp"); return 0; }
    snprintf(cart, sizeof cart, "%s/cart.bin", dir);
    snprintf(config, sizeof config, "%s/config", dir);
    cart_reset(NULL, clock_cycles);
    FILE *f = fopen(cart, "wb"), *g = fopen(config, "w");
    int ok = f && g && fwrite(cart_boot_image(), 1, WIN_SIZE, f) == WIN_SIZE && fputs("# ACCEL\n", g) >= 0;
    if (f) fclose(f);
    if (g) fclose(g);
    if (!ok) fprintf(stderr, "cannot write to %s\n", dir);
    else {
        char *args[] = { "atari800", "-xl", "-xl-rev", "altirra", "-ntsc", "-nobasic", "-cart-type", "1",
                         "-cart", cart, "-config", config, "-no-autosave-config", "-paletten", (char *)palette, NULL };
        ok = libatari800_init((int)(sizeof args / sizeof args[0]) - 1, args);
        if (!ok) fprintf(stderr, "atari800: %s\n", libatari800_error_message());
    }
    unlink(cart);
    unlink(config);
    rmdir(dir);
    if (ok) cart_reset(libatari800_get_main_memory_ptr(), clock_cycles);
    return ok;
}
