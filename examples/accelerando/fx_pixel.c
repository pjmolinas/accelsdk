// fx_pixel.c - 256 color effects computed pixel by pixel: tunnel, Julia set and plasma
#include <math.h>
#include "demo.h"

#define TW 56                             // one quadrant of the tunnel, larger than half a screen
#define TH 58
static uint8_t tun_angle[TH][TW], tun_depth[TH][TW], fog[256];

ACCEL_FLASH_CODE void pixel_init(void) {
    for (int y = 0; y < TH; y++)
        for (int x = 0; x < TW; x++) {
            float u = x + 0.5f, v = (y + 0.5f) / 1.714f, r = sqrtf(u * u + v * v);     // pixels are 1.7 times as wide as tall
            tun_angle[y][x] = (uint8_t)clampi((int)(atan2f(v, u) * (128 / 3.14159265f)), 0, 63);
            tun_depth[y][x] = (uint8_t)clampi((int)(1100 / r), 0, 255);
        }
    for (int z = 0; z < 256; z++) fog[z] = (uint8_t)clampi(290 - z * 2, 0, 255);
}

void tunnel_draw(int t, int b) {
    video = V_256;
    int cx = CW / 2 + (isin(t * 5) * 14 >> 12), cy = PAIRS / 2 + (isin(t * 7 + 200) * 14 >> 12);
    int move = t * 3 + (b >> 3), pulse = now.kick >> 6, hue_move = t >> 2;
    // twist and color for each depth
    static uint8_t twist[256], hue[256], ring[256];
    for (int z = 0; z < 256; z++) {
        int v = z + move;
        twist[z] = (uint8_t)((isin(z * 5 + t * 6) * 26 >> 12) + t);
        ring[z] = (uint8_t)(v >> 4);
        hue[z] = (uint8_t)((1 + ((v >> 4) + hue_move / 8) % 15) << 4 | ((v & 15) < 2));
    }
    static uint8_t lit[16][16];                                     // which plates shine, new ones on every beat
    for (int r = 0; r < 16; r++)
        for (int a = 0; a < 16; a++) {
            uint32_t h = hash2((uint32_t)(r * 16 + a), (uint32_t)(b >> 8));
            lit[r][a] = (uint8_t)((h & 7) == 0 ? 13 : 4 + (h >> 4 & 3) + ((r ^ a) & 1) * 3);
        }
    for (int y = 0; y < PAIRS; y++) {
        int dy = y - cy, up = dy < 0;
        const uint8_t *an = tun_angle[up ? -dy - 1 : dy], *de = tun_depth[up ? -dy - 1 : dy];
        uint8_t *d = c8[y];
        for (int x = 0; x < CW; x++) {
            int dx = x - cx, a, z;
            if (dx < 0) { a = 127 - an[-dx - 1]; z = de[-dx - 1]; }
            else { a = an[dx]; z = de[dx]; }
            if (up) a = -a;
            a += twist[z];
            int l = lit[ring[z] & 15][a >> 4 & 15];
            int c = hue[z];
            if (c & 1 || (a & 15) < 2) l = 15;                      // bright joints between plates
            l = (l * fog[z] >> 8) + pulse * (z > 90);
            *d++ = (uint8_t)((c & 0xF0) | (l > 15 ? 15 : l));
        }
    }
}

// ---------------------------------------------------------------- Julia set
void julia_draw(int t, int b) {
    video = V_256;
    int a = t * 3 / 2 + 120;
    // c walks around the edge of the main cardioid, where the shapes are richest
    int k = 1080 + (isin(t * 5) * 45 >> 10) / 4 + (now.kick >> 3);
    int cr = (icos(a) >> 1) - (icos(2 * a) >> 2), ci = (isin(a) >> 1) - (isin(2 * a) >> 2);
    cr = cr * k >> 10; ci = ci * k >> 10;
    int zoom = 118 - (isin(t * 4) * 34 >> 12), rot = t * 2 + (isin(b >> 1) >> 7);
    int ux = icos(rot) * zoom >> 12, uy = isin(rot) * zoom >> 12;                 // one column to the right
    int vx = -uy * 149 >> 8, vy = ux * 149 >> 8;                                  // one row down (1 / 1.714)
    int hue_move = t >> 1;
    static uint8_t color[30][4];
    for (int i = 0; i < 30; i++)
        for (int f = 0; f < 4; f++) {
            int s = i * 4 + f;
            if (s > 48) s = 48 + (s - 48) / 5;                      // calmer colors where neighbors differ most
            int l = s * 3 / 4 + 1 - (t >> 2);
            l &= 31;
            if (l > 15) l = 31 - l;
            color[i][f] = (uint8_t)((1 + ((s + hue_move) >> 3) % 15) << 4 | clampi(l < 3 ? 3 : l, 0, 15));
        }
    int inside = (color[1][0] & 0xF0) | 1;
    // the set looks the same turned upside down: only half of it has to be computed
    for (int y = 0; y < PAIRS / 2; y++) {
        uint8_t *d = c8[y], *e = c8[PAIRS - 1 - y] + CW;
        int px = -40 * ux + (y - PAIRS / 2) * vx, py = -40 * uy + (y - PAIRS / 2) * vy;
        px += (ux + vx) / 2; py += (uy + vy) / 2;
        for (int x = 0; x < CW; x++, px += ux, py += uy) {
            int zx = px, zy = py, i = 0, m = 0;
            for (; i < 30; i++) {
                int xx = zx * zx >> 12, yy = zy * zy >> 12;
                m = xx + yy;
                if (m > 4 * ONE) break;
                zy = (zx * zy >> 11) + ci;
                zx = xx - yy + cr;
            }
            int c = inside;
            if (i < 30) c = color[i][m > 14 * ONE ? 0 : m > 9 * ONE ? 1 : m > 6 * ONE ? 2 : 3];
            *d++ = *--e = (uint8_t)c;
        }
    }
}

// ---------------------------------------------------------------- plasma
void plasma_draw(int t, int b) {
    video = V_256;
    int ax[CW], bx[CW];
    for (int x = 0; x < CW; x++) {
        ax[x] = isin(x * 9 + t * 7) + isin(x * 5 - t * 11);
        bx[x] = x * 11 + (isin(t * 5) >> 4);
    }
    for (int y = 0; y < PAIRS; y++) {
        int ay = isin(y * 7 - t * 9) + isin(y * 4 + t * 6), w = y * 6 + t * 5;
        for (int x = 0; x < CW; x++) {
            int v = (ax[x] + ay + isin(bx[x] + w) + isin((ax[x] >> 5) + (ay >> 4) + b)) >> 5;   // +-768
            int l = (v >> 2) & 31;
            if (l > 15) l = 31 - l;
            c8[y][x] = (uint8_t)((1 + ((v + 1024 + t * 4) >> 6) % 15) << 4 | (l < 2 ? 2 : l));
        }
    }
}
