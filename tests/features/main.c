// features - a game for the tests: every combination of panel, caption, samples, mode and mix,
// half a second each. "tools/accel check" compares it with the emulated Atari.
#include "accel_gfx.h"
#include "accel_math.h"
#include "accel_snd.h"

static uint8_t tone[200];
static const SndSample beep = { tone, 400 };
static int frame;

static void init(void) {
    for (int i = 0; i < 400; i++) tone[i / 2] |= (uint8_t)((8 + math_sin(i * 65536 / 16) * 6 / MATH_ONE) << (i & 1 ? 4 : 0));
}
static void update(const AccelInput *in, float dt) {
    (void)in; (void)dt;
    static const SndFx noise = { 40, SND_NOISE, 8, 2, 20 };
    int part = frame / 30 % 24, panel = part / 2 % 3;
    if (frame % 30 == 0) {
        gfx_mode(part >= 18 ? GFX_MODE_E : GFX_GR10);
        gfx_palette((const uint8_t[]){ 0x92, 0x0E, 0x44, 0x28, 0xC6, 0x76, 0x04, 0x1A, 0x34 }, 9);
        gfx_split(60, 0, 0x54);                                      // only shown when nothing else is on
        if (panel) gfx_panel(panel == 1 ? 24 : 183, (const uint8_t[]){ 0x22, 0x0C, 0x3A, 0xB8 });
        if (part & 1) gfx_caption(part & 2 ? "Forty characters, from side to side: 40!" : "Hello, Atari", 0x90, 0x0C);
        snd_samples(part / 6 % 2);
        snd_bass(0, NOTE_C1 + part, 8, 25);
        snd_play(1, &noise, 2);
    }
    if (frame % 30 == 5) snd_sample(0, &beep, 16);
    snd_tick();
    frame++;
}
static void render(uint8_t *win) {
    int part = frame / 30 % 24;
    gfx_clear(0);
    ACCEL_MARK("clear");
    for (int i = 0; i <= 8; i++) {
        gfx_mix(2, i);
        gfx_rect(3 + i * 17, 10, 15, 40, 1);
    }
    int s = math_sin(frame * 300) * 40 / MATH_ONE, c = math_cos(frame * 300) * 40 / MATH_ONE;
    gfx_mix(3, 4);
    gfx_poly((GfxPoint[]){ { 80 + c, 110 + s }, { 80 - s, 110 + c }, { 80 - c, 110 - s }, { 80 + s, 110 - c } }, 4, 1);
    ACCEL_MARK("shapes");
    gfx_text_center(166, part & 1 ? "A & B, 1+1" : "PANEL", 3);
    gfx_text_ex(20, 176, "SMALL TEXT IS READABLE", 2, 1, 1);
    gfx_mix(0, 0);
    gfx_present(win);
    snd_present(win);
    ACCEL_MARK("present");
}
const AccelGame accel_game = { "Features", init, update, render };
