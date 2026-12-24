// video.h - the video format: 4 grays, 144x184 pixels, 30 pictures per second and POKEY sound
//
// This file is shared by the player (main.c) and the converter (tools/video/encode.c). Both must
// make the same decisions in the same order, so the code that walks the picture exists only once
// and calls CODE_BIT(probability, bit):
//   in the converter it writes 'bit'; in the player it ignores that argument and returns the
//   bit that was written.
//
// Compression: a picture is divided into 8x8 blocks. A block is unchanged, flat (one gray) or
// coded pixel by pixel. Every decision is one bit for an adaptive range coder: each bit has a
// probability that depends on its surroundings and learns as the video goes on, so what was
// easy to guess costs much less than one bit.
#pragma once
#include <stdint.h>
#include <string.h>

#define VID_W 144              // 4:3 on the screen of the Atari
#define VID_H 184
#define VID_X 8                // left edge inside gfx_pixels
#define VID_STRIDE 160
#define VID_BW (VID_W / 8)
#define VID_BH (VID_H / 8)
#define VID_TICKS 2            // each picture lasts two frames of 1/60 s
#define VID_HEADER 8           // "AV1", 0, number of pictures (32 bits, low byte first)

// Probability that a bit is 1, in 1/4096
typedef struct {
    uint16_t same[8], flat[4], color[4];
    uint16_t pixel[4096][4];
    uint16_t changed[9], value[9][256];
    uint8_t kept[VID_BH + 1][VID_BW + 1];      // which blocks did not change, with a margin
} VidModel;

static void vid_model_reset(VidModel *m) {
    uint16_t *p = (uint16_t *)m;
    for (unsigned i = 0; i < sizeof *m / 2; i++) p[i] = 2048;
    memset(m->kept, 0, sizeof m->kept);
}
#define VID_LEARN_1(p) (*(p) = (uint16_t)(*(p) + ((4096 - *(p)) >> 5)))
#define VID_LEARN_0(p) (*(p) = (uint16_t)(*(p) - (*(p) >> 5)))

#ifdef CODE_BIT
// The 9 POKEY registers for one tick
static void vid_sound(VidModel *m, uint8_t reg[9], const uint8_t *want) {
    (void)want;
    for (int r = 0; r < 9; r++) {
        if (!CODE_BIT(&m->changed[r], reg[r] != want[r])) continue;
        unsigned v = 1;
        for (int b = 7; b >= 0; b--) v = v << 1 | (unsigned)CODE_BIT(&m->value[r][v], want[r] >> b & 1);
        reg[r] = (uint8_t)v;
    }
}

// Updates 'pix' (still holding the previous picture) in place. 'want' has the same layout.
static void vid_picture(VidModel *m, uint8_t *pix, const uint8_t *want) {
    static const uint8_t outside[VID_STRIDE];
    (void)want;
    for (int by = 0; by < VID_BH; by++)
        for (int bx = 0; bx < VID_BW; bx++) {
            int at = by * 8 * VID_STRIDE + VID_X + bx * 8;
            uint8_t *p = pix + at;
            uint8_t *kept = &m->kept[by + 1][bx + 1];      // left, above and in the previous picture
            int near = kept[-1] | kept[-(VID_BW + 1)] << 1 | kept[0] << 2;
            int s = CODE_BIT(&m->same[near], vid_same(p, want + at));
            *kept = (uint8_t)s;
            if (s) continue;

            int west = p[-1], north = by ? p[-VID_STRIDE] : 0;
            if (CODE_BIT(&m->flat[(west == north) | (p[0] == west) << 1], vid_flat(want + at))) {
                int hi = CODE_BIT(&m->color[0], want[at] >> 1);
                int c = hi << 1 | CODE_BIT(&m->color[1 + hi], want[at] & 1);
                for (int y = 0; y < 8; y++, p += VID_STRIDE)
                    for (int x = 0; x < 8; x++) p[x] = (uint8_t)c;
                continue;
            }
            for (int y = 0; y < 8; y++, p += VID_STRIDE, at += VID_STRIDE) {
                const uint8_t *up = by | y ? p - VID_STRIDE : outside;
                const uint8_t *down = by < VID_BH - 1 || y < 7 ? p + VID_STRIDE : outside;
                unsigned w = p[-1], n = up[0], old = p[0];
                for (int x = 0; x < 8; x++) {
                    // the pixels around it: new ones to the left and above, old ones elsewhere
                    unsigned ne = up[x + 1], e = p[x + 1];
                    uint16_t *q = m->pixel[w << 10 | n << 8 | ne << 6 | old << 4 | e << 2 | down[x]];
                    unsigned hi = (unsigned)CODE_BIT(&q[0], want[at + x] >> 1);
                    w = hi << 1 | (unsigned)CODE_BIT(&q[1 + hi], want[at + x] & 1);
                    p[x] = (uint8_t)w;
                    n = ne;
                    old = e;
                }
            }
        }
}
#endif
