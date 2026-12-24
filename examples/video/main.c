// Video - plays a whole movie from the cartridge: 4 grays at 30 pictures per second, with POKEY
//
// clip.c has the movie. To play your own (needs ffmpeg):
//   tools/accel video movie.mp4 ../my_movie
// Trigger: pause. START: from the beginning.
#include <string.h>
#include "accel.h"
#include "accel_gfx.h"
#include "accel_pad.h"
#include "accel_snd.h"

extern const uint8_t clip[];

// ---------------------------------------------------------------- range decoder
static const uint8_t *in;
static uint32_t range, code;

static inline int read_bit(uint16_t *p) {
    uint32_t bound = (range >> 12) * *p;
    int bit = code < bound;
    if (bit) {
        range = bound;
        *p = (uint16_t)(*p + ((4096 - *p) >> 5));
    } else {
        code -= bound;
        range -= bound;
        *p = (uint16_t)(*p - (*p >> 5));
    }
    while (range < 1u << 24) {
        range <<= 8;
        code = code << 8 | *in++;
    }
    return bit;
}
#define CODE_BIT(p, bit) read_bit(p)
#include "video.h"

// ---------------------------------------------------------------- player
static VidModel model;
static uint8_t pokey[9];
static uint32_t pictures, tick;
static int paused;

static void rewind_clip(void) {
    pictures = clip[4] | (uint32_t)clip[5] << 8 | (uint32_t)clip[6] << 16 | (uint32_t)clip[7] << 24;
    in = clip + VID_HEADER;
    range = 0xFFFFFFFF;
    code = 0;
    for (int i = 0; i < 4; i++) code = code << 8 | *in++;
    vid_model_reset(&model);
    memset(pokey, 0, sizeof pokey);
    gfx_clear(0);
    tick = 0;
}

static void init(void) {
    gfx_mode(GFX_MODE_E);
    gfx_palette((const uint8_t[]){ 0x00, 0x04, 0x0A, 0x0E }, 4);
    rewind_clip();
}

static void next_tick(void) {
    if (tick == pictures * VID_TICKS) rewind_clip();
    vid_sound(&model, pokey, 0);
    if (tick++ % VID_TICKS == 0) vid_picture(&model, gfx_pixels[0], 0);
}

static void update(const AccelInput *input, float dt) {
    (void)dt;                                      // sound and picture advance together
    pad_update(input);
    uint8_t press = (uint8_t)pad_pressed(0);
    if (press & PAD_START) { rewind_clip(); paused = 0; }
    if (press & PAD_FIRE) paused = !paused;
    if (!paused) next_tick();
    for (int c = 0; c < 4; c++) snd_set(c, pokey[2 * c], paused ? 0 : pokey[2 * c + 1]);
    snd_ctl(pokey[8]);
}

static void render(uint8_t *win) {
    gfx_present(win);
    snd_present(win);
}

const AccelGame accel_game = { "Movie", init, update, render };
