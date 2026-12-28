// ACCELERANDO - a demo that shows what ACCEL can do. Everything is computed live at 60 fps.
//
//   main.c       timeline, captions and shared tables
//   video.c      four picture formats, up to 256 colors, with the DLI program that shows them
//   music.c      the song: POKEY plus a bass and drum synthesizer that runs on the Pico
//   fx_text.c    boot screen, logo and credits        fx_dots.c   2048 particles
//   fx_pixel.c   tunnel, Julia set and plasma         fx_poly.c   torus knot and city
//   fx_voxel.c   landscape                            fx_ray.c    ray tracer
//
// START: from the beginning. SELECT: next part. Trigger held: pause.
#include <math.h>
#include "demo.h"
#include "accel_pad.h"

int16_t sine[1280];
static const char *name;

void caption(const char *a) { name = a; }

static void init(void) {
    for (int i = 0; i < 1280; i++) sine[i] = (int16_t)lrintf(sinf(i * (6.2831853f / 1024)) * ONE);
    gfx_clip(0, 0, GFX_W, ROWS);
    pixel_init();
    voxel_init();
    ray_init();
    knot_init();
    dots_init();
    music_init();
}

static void update(const AccelInput *in, float dt) {
    pad_update(in);
    int pressed = pad_pressed(0);
    if (pressed & PAD_START) music_go(P_BOOT);
    if (pressed & PAD_SELECT) music_go(now.part + 1 < P_COUNT ? now.part + 1 : P_BOOT);
    if (pad_held(0) & PAD_FIRE) {
        for (int i = 1; i < 8; i += 2) music_pokey[i] = 0;
        memset(music_samples, 0x18, sizeof music_samples);
        return;
    }
    // One tick for each frame of the Atari. A late frame makes the next one advance two.
    int ticks = clampi((int)(dt * 60 + 0.5f), 1, 4);
    while (ticks--) music_tick();
}

// The last part before the credits jumps to another effect on every bar
static void finale(int t, int b) {
    switch (b >> 10) {
    case 0: tunnel_draw(t * 2 + 300, b); break;
    case 1: knot_draw(t * 2 + 200, b); break;
    case 2: plasma_draw(t * 2, b); break;
    case 3: city_draw(t * 2 + 100, b); break;
    case 4: julia_draw(t * 2 + 240, b); break;
    case 5: ray_draw(t * 2 + 60, b); break;
    case 6: voxel_draw(t * 2 + 100, b); break;
    default: dots_draw(t, b + 1024); break;
    }
}

static void draw_caption(void) {
    // slides in, stays for a bar and a half and slides out
    int b = now.beat - 256;
    if (!name || b < 0 || b > 7 * 256) return;
    int in = ease(b), away = ease(b - 6 * 256), w = gfx_text_width(name, 1);
    int x = 3 - (w + 6) * (256 - in + away) / 256;
    if (video == V_256) {
        for (int y = PAIRS - 10; y < PAIRS - 2; y++)                // on a darker strip
            for (int u = 0; u < x + w + 2 && u < CW; u++) c8[y][u] = (uint8_t)((c8[y][u] & 0xF0) | (c8[y][u] & 15) >> 2);
        c8_text(x, PAIRS - 8, name, 0x0F);
        return;
    }
    int color = video == V_16 ? 15 : video == V_NINE ? 6 : 3, sx = video == V_FOUR ? 1 : 2;
    gfx_text_ex(sx * x + sx, ROWS - 15, name, 0, sx, 2);
    gfx_text_ex(sx * x, ROWS - 16, name, (uint8_t)color, sx, 2);
}

static void render(uint8_t *win) {
    int t = now.frame, b = now.beat, fade = 16, flash = 0;
    name = NULL;
    switch (now.part) {
    case P_BOOT:    boot_draw(t); break;
    case P_RISE:    title_draw(t, b, 1); break;
    case P_TITLE:   title_draw(t, b, 0); break;
    case P_TUNNEL:  caption("256 COLORS"); tunnel_draw(t, b); break;
    case P_VOXEL:   caption("VOXEL LANDSCAPE"); voxel_draw(t, b); break;
    case P_KNOT:    caption("960 SHADED FACES"); knot_draw(t, b); break;
    case P_DOTS:    caption("2048 PARTICLES"); dots_draw(t, b); break;
    case P_RAY:     caption("LIVE RAY TRACING"); ray_draw(t, b); break;
    case P_CITY:    caption("POLYGON CITY"); city_draw(t, b); break;
    case P_JULIA:   caption("JULIA SET"); julia_draw(t, b); break;
    case P_FINALE:  finale(t, b); break;
    case P_CREDITS: credits_draw(t); break;
    }
    draw_caption();
    int left = now.beats * 256 - b;
    if (now.part >= P_TITLE && now.part < P_CREDITS && b < 128) flash = (128 - b) >> 3;
    if (now.part == P_FINALE && (b & 1023) < 64) flash = (64 - (b & 1023)) >> 3;
    if (now.part == P_TITLE || now.part == P_DOTS || now.part == P_RAY || now.part == P_FINALE)
        if (left < 256) fade = left >> 4;
    if (now.part == P_CREDITS) fade = clampi(left / 64, 0, 16) < clampi(b / 32, 0, 16) ? clampi(left / 64, 0, 16) : clampi(b / 32, 0, 16);
    video_present(win, fade, flash, music_samples);
    memcpy(win + WIN_PAGE + PG_AUDIO, music_pokey, 9);
}

const AccelGame accel_game = { "Accelerando", init, update, render };
