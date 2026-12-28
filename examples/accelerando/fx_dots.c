// fx_dots.c - 2048 particles that change from one shape to another, in mode E (160 pixels across)
#include <math.h>
#include "demo.h"

#define DOTS 2048
enum { SPHERE, TORUS, HELIX, CUBE, LOGO, SHAPES };
static int8_t shape[SHAPES][DOTS][3];

static void put(int s, int i, float x, float y, float z) {
    shape[s][i][0] = (int8_t)lrintf(x); shape[s][i][1] = (int8_t)lrintf(y); shape[s][i][2] = (int8_t)lrintf(z);
}
ACCEL_FLASH_CODE void dots_init(void) {
    for (int i = 0; i < DOTS; i++) {
        float u = i * (1.0f / DOTS), a = i * 2.3999632f;
        float y = 1 - 2 * u, r = sqrtf(1 - y * y);
        put(SPHERE, i, 95 * r * cosf(a), 95 * y, 95 * r * sinf(a));
        float v = i * (6.2831853f * 64 / DOTS), w = i * (6.2831853f / DOTS);
        put(TORUS, i, (80 + 36 * cosf(v)) * cosf(w), 36 * sinf(v), (80 + 36 * cosf(v)) * sinf(w));
        float h = (i >> 1) * (2.0f / DOTS), turn = h * 15 + (i & 1) * 3.14159f;
        if (i % 16 < 12) put(HELIX, i, 58 * cosf(turn), 240 * h - 120, 58 * sinf(turn));
        else {                                                      // the bars between both strands
            float g = (i >> 4) * (16.0f / DOTS), k = (i % 4) * 29.0f - 43, q = g * 15;
            put(HELIX, i, k * cosf(q), 240 * g - 120, k * sinf(q));
        }
        uint32_t e = hash2((uint32_t)i, 7);
        float p = (float)(e & 255) * 0.58f - 74, q = (float)(e >> 8 & 255) * 0.58f - 74, side = e >> 16 & 1 ? 74 : -74;
        if (i & 1) p = p < 0 ? -74 : 74;                            // half of them on the edges
        switch (i / 2 % 3) {
        case 0: put(CUBE, i, p, q, side); break;
        case 1: put(CUBE, i, side, p, q); break;
        default: put(CUBE, i, q, side, p);
        }
    }
    // the word, taken from the letters of the library: each lit pixel gets a few points
    gfx_clear(0);
    gfx_text_ex(0, 0, "ACCEL", 1, 1, 1);
    int lit = 0, n = 0;
    static uint8_t at[100][2];
    for (int y = 0; y < 5; y++)
        for (int x = 0; x < 20; x++) if (gfx_pixels[y][x]) { at[lit][0] = (uint8_t)x; at[lit++][1] = (uint8_t)y; }
    for (; n < DOTS; n++) {
        uint32_t e = hash2((uint32_t)n, 99);
        const uint8_t *p = at[n % lit];
        put(LOGO, n, p[0] * 12.6f - 119 + (float)(e & 31) * 0.4f, 48 - p[1] * 20.0f - (float)(e >> 5 & 31) * 0.63f, (e >> 10 & 1) ? 12 : -12);
    }
}

static void plot_shape(int from, int to, int mix, int yaw, int pitch, int cy, int size, int burst, int only) {
    int s = isin(yaw), c = icos(yaw), ps = isin(pitch), pc = icos(pitch);
    const int8_t (*a)[3] = (const int8_t (*)[3])shape[from], (*b)[3] = (const int8_t (*)[3])shape[to];
    for (int i = 0; i < DOTS; i++) {
        int m = mix;
        if (m) m = clampi(mix * 2 - (i & 255), 0, 256);             // they do not all leave at once
        int x = a[i][0] * 256 + (b[i][0] - a[i][0]) * m, y = a[i][1] * 256 + (b[i][1] - a[i][1]) * m, z = a[i][2] * 256 + (b[i][2] - a[i][2]) * m;
        if (m & 255) {                                              // on the way they fly along an arc
            int arc = isin(m * 2) * ((i * 37 & 63) - 32) >> 7;
            x += arc; z -= arc;
        }
        if (burst) { int k = 256 + (burst * (i * 73 & 63) >> 6); x = x * k >> 8; y = y * k >> 8; z = z * k >> 8; }
        x >>= 4; y >>= 4; z >>= 4;                                  // 1/16
        int x1 = (x * c + z * s) >> 12, z1 = (z * c - x * s) >> 12;
        int y1 = (y * pc - z1 * ps) >> 12, z2 = (z1 * pc + y * ps) >> 12;
        int depth = z2 + 5600;
        if (depth < 800) continue;
        int k = size * 4096 / depth;
        int px = 80 + (x1 * k >> 14), py = cy - (y1 * k * 7 >> 16);
        if ((unsigned)px >= GFX_W || (unsigned)py >= ROWS) continue;
        int col = only ? only : z2 < -500 ? 3 : z2 < 500 ? 2 : 1;
        uint8_t *d = &gfx_pixels[py][px];
        if (*d < col) *d = (uint8_t)col;
        if (col == 3 && py + 1 < ROWS) d[GFX_W] = 3;                // the near ones are twice as tall
    }
}

void dots_draw(int t, int b) {
    static const uint8_t tour[9] = { SPHERE, TORUS, HELIX, CUBE, SPHERE, HELIX, TORUS, LOGO, LOGO };
    video = V_FOUR;
    gfx_clear(0);
    int n = clampi(b >> 10, 0, 7);                                  // a new shape on every bar
    int mix = ease((b & 1023) - 620 > 0 ? ((b & 1023) - 620) * 256 / 400 : 0);
    int yaw = t * 5, pitch = isin(t * 3) * 120 >> 12;
    int still = n == 7 ? 256 : n == 6 ? mix : 0;                    // the word ends up facing the viewer
    if (still) {
        int target = isin(t * 6) * 60 >> 12, turn = ((yaw + 512) & 1023) - 512;
        yaw = turn + ((target - turn) * still >> 8);
        pitch = pitch * (256 - still) >> 8;
    }
    plot_shape(tour[n], tour[n + 1], mix, yaw, pitch, 84, 620 + (now.kick >> 2), now.snare / 4, 0);
    for (int y = 0; y < PAIRS; y++) {
        int h = 1 + ((y + t / 2) / 10) % 15, d = y < 42 ? 42 - y : y - 42;
        row_reg[0][y] = (uint8_t)(d > 34 ? 0x90 | (d - 34) / 4 * 2 : 0);
        row_reg[1][y] = (uint8_t)(h << 4 | 4);
        row_reg[2][y] = (uint8_t)(h << 4 | 8);
        row_reg[3][y] = (uint8_t)(h << 4 | 14);
    }
}

void dots_sphere(int t, int cy, int size) {                         // backdrop of the credits
    plot_shape(SPHERE, TORUS, ease((isin(t * 2) + 2048) >> 4), t * 3, isin(t * 2) * 150 >> 12, cy, size, 0, 1);
}
