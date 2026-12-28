// fx_voxel.c - flight over a landscape made of 65,536 columns
#include "demo.h"

static uint8_t height[256][256];
#define SEA 104

ACCEL_FLASH_CODE static void add_octave(int cells, int amount, int first) {
    int size = 256 / cells;
    for (int y = 0; y < 256; y++)
        for (int x = 0; x < 256; x++) {
            int cx = x / size, cy = y / size, fx = ease(x % size * 256 / size), fy = ease(y % size * 256 / size);
            int nx = (cx + 1) % cells, ny = (cy + 1) % cells, seed = cells * 97;
#define CORNER(u, v) (int)(hash2((uint32_t)(u) + (uint32_t)seed, (uint32_t)(v)) & 255)
            int top = CORNER(cx, cy) * (256 - fx) + CORNER(nx, cy) * fx, bottom = CORNER(cx, ny) * (256 - fx) + CORNER(nx, ny) * fx;
            int v = (top * (256 - fy) + bottom * fy) >> 16;
            height[y][x] = (uint8_t)clampi((first ? 0 : height[y][x]) + ((v - (first ? 0 : 128)) * amount >> 8), 0, 255);
        }
}
ACCEL_FLASH_CODE void voxel_init(void) {
    add_octave(4, 256, 1);
    add_octave(8, 130, 0);
    add_octave(16, 70, 0);
    add_octave(32, 24, 0);
    add_octave(64, 7, 0);
}

void voxel_draw(int t, int b) {
    video = V_256;
    (void)b;
    int angle = 200 + (isin(t * 2) * 150 >> 12), tilt = isin(t * 3) * 8 >> 12;
    // position in 1/256 of a cell, along the same curve that turns the camera
    static int px, py, last = -1;
    if (last < 0 || t < last || t > last + 8) { px = 40 << 8; py = 90 << 8; last = t; }
    for (; last < t; last++) {
        int a = 200 + (isin(last * 2) * 150 >> 12);
        px += icos(a) * 110 >> 12; py += isin(a) * 110 >> 12;
    }
    int sx = icos(angle), sy = isin(angle);
    // the camera flies above the highest ground on its way
    static int cam = 200 << 4;
    int ground = SEA;
    for (int i = 0; i < 28; i++) {
        int h = height[(py + (sy * i >> 4)) >> 8 & 255][(px + (sx * i >> 4)) >> 8 & 255];
        if (h > ground) ground = h;
    }
    ground = (ground + 46) << 4;
    if (t < 2) cam = ground;
    cam += (ground - cam) >> 4;
    int horizon = 30;

    // sky with the sun low over the horizon
    static const uint8_t sky[] = { 0x72, 0x73, 0x74, 0x65, 0x66, 0x57, 0x58, 0x49, 0x4A, 0x3B, 0x3C, 0x2D, 0x1E, 0x1E };
    int sun = 40 + ((((512 + 200 - angle) & 1023) - 512) * 80 / 170);
    for (int y = 0; y < PAIRS; y++) {
        int i = clampi((y - 2) * 12 / horizon, 0, 13);
        memset(c8[y], sky[i], CW);
        int d = 196 - (y - horizon + 6) * (y - horizon + 6), w = 0;   // sun: radius 14 rows
        while ((w + 1) * (w + 1) * 3 <= d) w++;
        for (int x = sun - w; x <= sun + w && d > 0; x++) if (x >= 0 && x < CW) c8[y][x] = y < horizon - 6 ? 0x1F : 0x2E;
    }

    // front to back: every column remembers how high it is already painted
    uint8_t top[CW];
    memset(top, PAIRS, CW);
    int z = 7 << 8, dz = 180;
    for (int n = 0; n < 88; n++, z += dz, dz += 14) {
        int zi = z >> 4;                                            // distance in 1/16 of a cell
        int scale = (30 << 12) / zi;                                // rows per unit of height, in 1/256
        // left end and step across the view: 90 degrees wide
        int fx = px + (sx * zi >> 8) + (sy * zi >> 8), fy = py + (sy * zi >> 8) - (sx * zi >> 8);
        int step_x = -(sy * zi >> 8) / 40, step_y = (sx * zi >> 8) / 40;
        int far = clampi((n - 52) / 4, 0, 8);
        for (int x = 0; x < CW; x++, fx += step_x, fy += step_y) {
            int u = fx >> 8 & 255, v = fy >> 8 & 255, h = height[v][u];
            if (n < 44) {                                           // near ones: smooth between columns
                int u1 = (u + 1) & 255, v1 = (v + 1) & 255, p = fx & 255, q = fy & 255;
                int h0 = h * 256 + (height[v][u1] - h) * p, h1 = height[v1][u] * 256 + (height[v1][u1] - height[v1][u]) * p;
                h = (h0 + ((h1 - h0) >> 8) * q) >> 8;
            }
            int water = h <= SEA;
            int hh = water ? SEA : h;
            int y = horizon + tilt * (x - 40) / 32 + (((cam >> 4) - hh) * scale >> 8);
            if (y >= top[x]) continue;
            if (y < 0) y = 0;
            int c;
            if (water) {
                int wave = isin((u * 40) + t * 9) + isin(v * 56 - t * 7);
                int glare = x - sun < 0 ? sun - x : x - sun;
                int l = 5 + (wave >> 11) - (SEA - h) / 16;
                if (glare < 9) l += 6 - glare / 2 + (wave >> 11);
                c = (glare < 9 && l > 7 ? 0x20 : 0x80) | clampi(l, 1, 15);
            } else {
                int slope = height[v][u] - height[v][(u + 1) & 255];           // light from the east
                int l = 6 + slope * 3 / 2;
                if (h < SEA + 5) c = 0x10 | clampi(l + 4, 4, 13);        // beach
                else if (h < 150) c = 0xC0 | clampi(l, 2, 10);           // grass
                else if (h < 190) c = 0xF0 | clampi(l - 1, 1, 9);        // rock
                else c = 0x90 | clampi(l + 6, 7, 15);                    // snow
            }
            if (far) {                                              // haze with the color of the horizon
                int l = c & 15;
                l += (9 - l) * far >> 3;
                c = far > 5 ? 0x30 | l : far > 3 && (x + n) & 1 ? 0x40 | l : (c & 0xF0) | l;
            }
            for (int r = top[x] - 1; r >= y; r--) c8[r][x] = (uint8_t)c;
            top[x] = (uint8_t)y;
        }
    }
}
