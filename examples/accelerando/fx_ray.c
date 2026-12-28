// fx_ray.c - ray tracer: three mirror balls over a checkered floor, with reflections and shadows
//
// Positions are in 1/1024, directions in 1/4096. No floats and at most one division per ray.
#include <math.h>
#include "demo.h"

#define FOCAL 62                          // columns
#define HORIZON 30
#define FLOOR 1500                        // the floor is this far below the camera
static int16_t unit[1400];                // 1 / length of a view ray (4096 = 1), by (dx^2 + dy^2) >> 14
static int16_t roots[1024];               // square root of (n << 11)
typedef struct { int x, y, z, r, c, hue, inv; int x0, x1, y0, y1; } Ball;
static Ball ball[3], mirror[3];             // mirror: the balls as seen in the polished floor
static int cam_x, cam_z, turn_s, turn_c;
#define ROW_DY(y) ((HORIZON - (y)) * 2389 / FOCAL - 38)            // 4096 / 1.714 = 2389: vertical part of the ray
#define COL_DX(x) (((x) * 2 - CW + 1) * 2048 / FOCAL)

ACCEL_FLASH_CODE void ray_init(void) {
    for (int i = 0; i < 1400; i++) unit[i] = (int16_t)(4096 / sqrtf(1 + (i + 0.5f) / 1024));
    for (int i = 0; i < 1024; i++) roots[i] = (int16_t)sqrtf(i * 2048.0f + 1024);
}

static inline int shadow(int x, int z) {                            // light from above, a bit to the left
    for (int i = 0; i < 3; i++) {
        const Ball *s = &ball[i];
        int up = (s->y + FLOOR) >> 2, dx = (x - s->x - up) >> 3, dz = (z - s->z + up) >> 3, r = s->r >> 3;
        if (dx * dx + dz * dz < r * r) return 1;
    }
    return 0;
}
static inline int floor_color(int x, int z, int far) {              // camera space -> turned with the camera
    int u = (x * turn_c - z * turn_s) >> 12, v = (x * turn_s + z * turn_c) >> 12;
    int odd = ((u + cam_x) >> 10 ^ (v + cam_z) >> 10) & 1;
    int l = odd ? 13 : 4;
    if (shadow(x, z)) l = odd ? 5 : 1;
    if (far > 9000) l += (7 - l) * clampi((far - 9000) >> 11, 0, 8) >> 3;
    return (odd ? 0x90 : 0x80) | l;
}
static inline int sky_color(int dy) {                               // dy = height of the ray
    int l = clampi(12 - (dy >> 9), 5, 12);
    return (dy < 500 ? 0x30 : dy < 1100 ? 0x40 : dy < 1900 ? 0x50 : dy < 3000 ? 0x60 : 0x70) | l;
}

// Distance along the ray to a ball, or 0
static inline int hit(const Ball *s, int ox, int oy, int oz, int dx, int dy, int dz) {
    int cx = s->x - ox, cy = s->y - oy, cz = s->z - oz;
    int b = (cx * dx + cy * dy + cz * dz) >> 12;
    if (b <= 0) return 0;
    int disc = b * b - (cx * cx + cy * cy + cz * cz) + s->r * s->r;
    if (disc <= 0) return 0;
    return b - roots[clampi(disc >> 11, 0, 1023)];
}

static int reflect(const Ball *s, int t, int dx, int dy, int dz) {
    int px = dx * t >> 12, py = dy * t >> 12, pz = dz * t >> 12;
    int nx = (px - s->x) * s->inv >> 10, ny = (py - s->y) * s->inv >> 10, nz = (pz - s->z) * s->inv >> 10;
    int k = (dx * nx + dy * ny + dz * nz) >> 11;
    int rx = dx - (k * nx >> 12), ry = dy - (k * ny >> 12), rz = dz - (k * nz >> 12);
    int c, seen = 0;
    for (int i = 0; i < 3 && !seen; i++) {
        const Ball *o = &ball[i];
        if (o == s) continue;
        int u = hit(o, px, py, pz, rx, ry, rz);
        if (u > 0) {                                                // the other ball, shaded by its height
            int up = (py + (ry * u >> 12) - o->y) * o->inv >> 10;
            seen = o->hue | clampi(7 + (up >> 9), 1, 15);
        }
    }
    if (seen) c = seen;
    else if (ry < -60) {
        int u = (py + FLOOR) * 1024 / (-ry >> 2);
        c = u > 40000 ? 0x37 : floor_color(px + (rx * u >> 12), pz + (rz * u >> 12), u);
    } else c = sky_color(ry < 0 ? 0 : ry);
    int l = c & 15, shine = (ny * 3 - nx - nz * 2) >> 2;            // highlight
    if (shine > 3600) return s->hue | 15;
    if (s->hue != 0x90) { l = (l * 3 >> 2) + clampi(3 + (ny >> 10), 0, 6); return s->hue | clampi(l, 1, 15); }
    return (c & 0xF0) | l;
}

static void place(Ball *s, int x, int y, int z, int r, int hue) {   // world -> camera, and its box on the screen
    s->x = (x * turn_c + z * turn_s) >> 12;
    s->z = ((z * turn_c - x * turn_s) >> 12) + 5200;
    s->y = y - FLOOR; s->r = r; s->hue = hue;
    s->inv = (1 << 22) / r;
    int near = s->z - r / 3;
    int sx = CW / 2 + s->x * FOCAL / s->z, sy = HORIZON - s->y * FOCAL * 7 / 4 / s->z;
    int rx = r * FOCAL / near + 3, ry = r * FOCAL * 7 / 4 / near + 4;
    s->x0 = clampi(sx - rx, 0, CW); s->x1 = clampi(sx + rx, 0, CW);
    s->y0 = sy - ry; s->y1 = sy + ry;
}
static void place_mirror(Ball *m, const Ball *s) {
    *m = *s;
    m->y = -2 * FLOOR - s->y;
    int sy = HORIZON - m->y * FOCAL * 7 / 4 / m->z, ry = (s->y1 - s->y0) / 2;
    m->y0 = sy - ry; m->y1 = sy + ry;
}
// The floor returns half of the light of the balls
static inline int polish(int c, int x, int y, int rx, int ry) {
    for (int i = 0; i < 3; i++) {
        const Ball *m = &mirror[i];
        if (x < m->x0 || x >= m->x1 || y < m->y0 || y > m->y1) continue;
        int k = unit[(rx * rx + ry * ry) >> 14], dy = ry * k >> 12, u = hit(m, 0, 0, 0, rx * k >> 12, dy, k);
        if (u <= 0) continue;
        int up = ((dy * u >> 12) - m->y) * m->inv >> 10;            // upside down: the lit side is below
        return (m->hue == 0x90 ? c & 0xF0 : m->hue) | clampi(((c & 15) + 9 - (up >> 9)) >> 1, 1, 15);
    }
    return c;
}

void ray_draw(int t, int b) {
    video = V_256;
    int turn = t * 2;
    turn_s = isin(turn); turn_c = icos(turn);
    int hop = (b & 255) - 128, bounce = 1000 - hop * hop / 16;      // the big one jumps on every beat
    place(&ball[0], 0, 1100 + bounce * 3 / 8, 0, 1100, 0x90);
    place(&ball[1], icos(t * 7) * 2100 >> 12, 640 + (isin(t * 9) * 200 >> 12), isin(t * 7) * 2100 >> 12, 560, 0x40);
    place(&ball[2], -icos(t * 7) * 2100 >> 12, 640 - (isin(t * 9) * 200 >> 12), -isin(t * 7) * 2100 >> 12, 560, 0x10);
    // the floor turns around the balls
    cam_x = (5200 * turn_s >> 12) + 512; cam_z = -(5200 * turn_c >> 12) + 512 + (64 << 10);
    // nearest first
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2 - i; j++)
            if (ball[j].z > ball[j + 1].z) { Ball s = ball[j]; ball[j] = ball[j + 1]; ball[j + 1] = s; }
    for (int i = 0; i < 3; i++) place_mirror(&mirror[i], &ball[i]);

    for (int y = 0; y < PAIRS; y++) {
        int ry = ROW_DY(y);
        uint8_t *d = c8[y];
        if (ry >= 0) memset(d, sky_color(ry), CW);
        int depth = ry < 0 ? FLOOR * 4096 / -ry : 0;
        for (int x = 0; x < CW; x++) {
            int rx = COL_DX(x), done = 0;
            for (int i = 0; i < 3; i++) {
                const Ball *s = &ball[i];
                if (x < s->x0 || x >= s->x1 || y < s->y0 || y > s->y1) continue;
                int k = unit[(rx * rx + ry * ry) >> 14];
                int dx = rx * k >> 12, dy = ry * k >> 12, u = hit(s, 0, 0, 0, dx, dy, k);
                if (u > 0) { d[x] = (uint8_t)reflect(s, u, dx, dy, k); done = 1; break; }
            }
            if (!done && ry < 0) d[x] = depth > 40000 ? 0x37 : (uint8_t)polish(floor_color(rx * (depth >> 2) >> 10, depth, depth), x, y, rx, ry);
        }
    }
}
