// fx_poly.c - polygons: a Gouraud shaded torus knot in 16 shades and a city in GR.10
#include <math.h>
#include "demo.h"

// ---------------------------------------------------------------- torus knot
#define RINGS 96
#define SIDES 10
typedef struct { int16_t x, y, z; int8_t nx, ny, nz; } Vertex;
static Vertex knot[RINGS][SIDES];
typedef struct { int16_t x, y, l, z; } Corner;                         // x in columns / 256, y in rows / 16, l = shade / 256

ACCEL_FLASH_CODE static void knot_curve(float a, float *p) {
    float r = 2 + cosf(3 * a);
    p[0] = r * cosf(2 * a); p[1] = r * sinf(2 * a); p[2] = -1.5f * sinf(3 * a);
}
ACCEL_FLASH_CODE static void cross(const float *a, const float *b, float *c) {
    c[0] = a[1] * b[2] - a[2] * b[1]; c[1] = a[2] * b[0] - a[0] * b[2]; c[2] = a[0] * b[1] - a[1] * b[0];
    float k = 1 / sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
    for (int i = 0; i < 3; i++) c[i] *= k;
}
ACCEL_FLASH_CODE void knot_init(void) {
    for (int i = 0; i < RINGS; i++) {
        float a = i * (6.2831853f / RINGS), p[3], q[3], d[3], s[3], u[3], v[3];
        knot_curve(a, p); knot_curve(a + 0.02f, q);
        for (int k = 0; k < 3; k++) { d[k] = q[k] - p[k]; s[k] = q[k] + p[k]; }
        cross(d, s, u); cross(u, d, v);                             // a frame that follows the curve without twisting
        for (int j = 0; j < SIDES; j++) {
            float w = j * (6.2831853f / SIDES), c = cosf(w), e = sinf(w), n[3];
            for (int k = 0; k < 3; k++) n[k] = u[k] * c + v[k] * e;
            knot[i][j] = (Vertex){ (int16_t)((p[0] + n[0] * 0.55f) * 256), (int16_t)((p[1] + n[1] * 0.55f) * 256),
                                   (int16_t)((p[2] + n[2] * 0.55f) * 256),
                                   (int8_t)(n[0] * 126), (int8_t)(n[1] * 126), (int8_t)(n[2] * 126) };
        }
    }
}

// Fills a triangle with smooth shading. Works on even columns: 80 pixels across.
static void smooth_triangle(const Corner *a, const Corner *b, const Corner *c) {
    const Corner *s;
    if (a->y > b->y) { s = a; a = b; b = s; }
    if (b->y > c->y) { s = b; b = c; c = s; }
    if (a->y > b->y) { s = a; a = b; b = s; }
    int y0 = (a->y + 15) >> 4, y1 = (c->y + 15) >> 4;
    if (y0 < 0) y0 = 0;
    if (y1 > ROWS) y1 = ROWS;
    if (y0 >= y1 || a->y == c->y) return;
    int tall = c->y - a->y, xl = (c->x - a->x) * 16 / tall, ll = (c->l - a->l) * 16 / tall;
    int area = (b->y - a->y) * ((c->x - a->x) >> 4) - ((b->x - a->x) >> 4) * tall;       // side of the middle corner
    int shade_x = 0;                                                // change of shade per pixel
    if (area) shade_x = ((b->y - a->y) * (c->l - a->l) - (b->l - a->l) * tall) * 16 / area;
    shade_x = clampi(shade_x, -2000, 2000);
    for (int half = 0; half < 2; half++) {
        const Corner *p = half ? b : a, *q = half ? c : b;
        int from = (p->y + 15) >> 4, to = (q->y + 15) >> 4;
        if (from < y0) from = y0;
        if (to > y1) to = y1;
        if (from >= to) continue;
        int xs = (q->x - p->x) * 16 / (q->y - p->y);
        int start = from * 16;
        int x_long = a->x + (xl * (start - a->y) >> 4), l_long = a->l + (ll * (start - a->y) >> 4);
        int xa = p->x + (xs * (start - p->y) >> 4);
        for (int y = from; y < to; y++, x_long += xl, l_long += ll, xa += xs) {
            int left = x_long, right = xa, l = l_long;
            if (left > right) { left = xa; right = x_long; }
            int x0 = (left + 255) >> 8, x1 = (right + 255) >> 8;
            if (x0 < 0) x0 = 0;
            if (x1 > CW) x1 = CW;
            if (x0 >= x1) continue;
            l += ((x0 * 256 - x_long) >> 4) * shade_x >> 4;
            l += (y & 1) * 96;                                      // ordered dither between two shades
            uint8_t *d = &gfx_pixels[y][2 * x0], *end = &gfx_pixels[y][2 * x1];
            int other = y & 1 ? -64 : 64, k = x0 & 1;
            for (; d < end; d += 2, l += shade_x, k ^= 1) {
                int v = (l + (k ? other : 0)) >> 8;
                *d = (uint8_t)(v < 1 ? 1 : v > 15 ? 15 : v);
            }
        }
    }
}

void knot_draw(int t, int b) {
    video = V_16;
    // backdrop: rays that turn around the center, very dark
    int spin = t * 3;
    for (int y = 0; y < ROWS; y += 2) {
        uint8_t *d = gfx_pixels[y];
        int dy = (y - ROWS / 2) * 149 >> 8;                         // same units as the columns
        for (int x = 0; x < CW; x++) {
            int dx = x - CW / 2, u = dx * icos(spin) + dy * isin(spin), v = dy * icos(spin) - dx * isin(spin);
            int k = (u >> 16) ^ (v >> 16);
            d[2 * x] = (uint8_t)((k & 1) + (k >> 1 & 1) + (now.kick >> 7));
        }
        memcpy(gfx_pixels[y + 1], d, GFX_W);
    }
    for (int y = 0; y < PAIRS; y++) row_reg[0][y] = (uint8_t)((1 + ((y + t) / 12) % 15) << 4);

    int ys = isin(t * 5), yc = icos(t * 5), xs = isin(t * 3 + 100), xc = icos(t * 3 + 100);
    int dist = 2150 - now.kick - (isin(b >> 1) >> 5);
    static Corner p[RINGS][SIDES];
    static int16_t first[256], next[RINGS * SIDES];
    for (int i = 0; i < RINGS; i++)
        for (int j = 0; j < SIDES; j++) {
            const Vertex *v = &knot[i][j];
            int x = (v->x * yc + v->z * ys) >> 12, z = (v->z * yc - v->x * ys) >> 12;
            int y = (v->y * xc - z * xs) >> 12;
            z = (z * xc + v->y * xs) >> 12;
            int nx = (v->nx * yc + v->nz * ys) >> 12, nz = (v->nz * yc - v->nx * ys) >> 12;
            int ny = (v->ny * xc - nz * xs) >> 12;
            nz = (nz * xc + v->ny * xs) >> 12;
            int light = (nx * 70 + ny * 150 - nz * 190) >> 7;       // -255..255
            int shine = (nx * 90 + ny * 110 - nz * 215) >> 7;
            int l = 700 + (light > 0 ? light * 7 : light * 2);
            if (shine > 190) l += (shine - 190) * 34;
            int k = 82 * 4096 / (z + dist);
            p[i][j] = (Corner){ (int16_t)clampi((40 << 8) + (x * k >> 4), -32000, 32000), (int16_t)((ROWS / 2 << 4) - (y * k * 55 >> 12)),
                                (int16_t)clampi(l, 256, 4000), (int16_t)z };
        }
    memset(first, 0xFF, sizeof first);
    for (int i = 0; i < RINGS; i++)
        for (int j = 0; j < SIDES; j++) {
            const Corner *a = &p[i][j], *c = &p[(i + 1) % RINGS][(j + 1) % SIDES], *e = &p[(i + 1) % RINGS][j], *f = &p[i][(j + 1) % SIDES];
            // faces that look away are not drawn
            int turn = ((c->x - a->x) >> 2) * (f->y - e->y) - (c->y - a->y) * ((f->x - e->x) >> 2);
            if (turn <= 0) continue;
            int q = clampi((a->z + c->z + 2200) >> 4, 0, 255), n = i * SIDES + j;
            next[n] = first[q];
            first[q] = (int16_t)n;
        }
    for (int q = 255; q >= 0; q--)                                  // far to near
        for (int n = first[q]; n >= 0; n = next[n]) {
            int i = n / SIDES, j = n % SIDES;
            const Corner *a = &p[i][j], *c = &p[(i + 1) % RINGS][(j + 1) % SIDES], *e = &p[(i + 1) % RINGS][j], *f = &p[i][(j + 1) % SIDES];
            smooth_triangle(a, e, c);
            smooth_triangle(a, c, f);
        }
}

// ---------------------------------------------------------------- city
#define BLOCK 256
#define NEAR  60
static int cam_x, cam_y, bank;
static GfxPoint project(int x, int y, int z) {                      // -> 1/256 of a pixel
    int k = (150 << 12) / z, px = (x - cam_x) * k >> 4, py = (cam_y - y) * k >> 4;
    px = clampi(px, -300000, 300000); py = clampi(py * 7 / 6, -300000, 300000);
    return (GfxPoint){ (80 << 8) + px, (70 << 8) + py + ((px >> 6) * bank >> 6) };
}
static void wall(int x0, int z0, int x1, int z1, int y0, int y1, uint8_t c) {
    GfxPoint q[4] = { project(x0, y0, z0), project(x1, y0, z1), project(x1, y1, z1), project(x0, y1, z0) };
    gfx_poly_q8(q, 4, c);
}
void city_draw(int t, int b) {
    enum { EDGE, STREET, ROOF, DARK, SIDE, FRONT, LIGHT, NEON, SKY };
    video = V_NINE;
    static const uint8_t colors[9] = { 0x00, 0x72, 0x74, 0x50, 0, 0, 0x2C, 0x4A, 0 };
    memcpy(nine, colors, 9);
    if (now.kick > 128) nine[NEON] = 0x4E;
    int z = t * 14, row = z / BLOCK;
    cam_x = isin(t * 4) * 72 >> 12;
    cam_y = 190 + (isin(t * 5 + 300) * 120 >> 12);
    bank = icos(t * 4) * 14 >> 12;
    gfx_clear(SKY);
    // sun with stripes, stars
    for (int i = 0; i < 40; i++) {
        uint32_t h = hash2((uint32_t)i, 5);
        gfx_rect((int)(h % 80) * 2, (int)(h >> 8) % 50, 2, 1, LIGHT);
    }
    int sx = 80 - cam_x / 4;
    for (int y = 14; y < 72; y++) {
        int d = 34 * 34 - (y - 48) * (y - 48), w = 0;
        while (w * w * 3 < d) w++;
        if (d > 0 && !(y > 36 && (y + (t >> 3)) % 8 < (y - 32) / 8)) gfx_rect(sx - w, y, 2 * w, 1, y < 34 ? LIGHT : NEON);
    }
    GfxPoint ground[4] = { project(-9000, 0, 6000), project(9000, 0, 6000), project(9000, 0, NEAR), project(-9000, 0, NEAR) };
    gfx_poly_q8(ground, 4, STREET);
    for (int n = 17; n >= 0; n--) {
        int z0 = (row + n) * BLOCK - z, front = z0 < NEAR ? NEAR : z0, back = z0 + 190;
        if (back <= NEAR) continue;
        GfxPoint dash[4] = { project(-7, 0, front), project(7, 0, front), project(7, 0, front + 90), project(-7, 0, front + 90) };
        gfx_poly_q8(dash, 4, NEON);
        for (int side = -1; side <= 1; side += 2) {                 // curbs
            GfxPoint c[4] = { project(side * 112, 0, front), project(side * 122, 0, front), project(side * 122, 0, back + 66), project(side * 112, 0, back + 66) };
            gfx_poly_q8(c, 4, NEON);
        }
        for (int side = -1; side <= 1; side += 2)
            for (int k = 3; k >= 0; k--) {                          // outer buildings first
                uint32_t h = hash2((uint32_t)((row + n) * 8 + k), (uint32_t)(side + 3));
                int in = side * (130 + k * 230), away = in + side * 180;
                int tall = 70 + (int)(h & 255) + (k ? (int)(h >> 8 & 127) : 0) + ((h >> 16 & 7) == 0 ? 200 : 0);
                tall += tall * now.kick >> 11;                      // the city follows the kick drum
                if (tall < cam_y) {
                    GfxPoint r[4] = { project(in, tall, front), project(away, tall, front), project(away, tall, back), project(in, tall, back) };
                    gfx_poly_q8(r, 4, ROOF);
                }
                if ((in - cam_x) * side > 0) wall(in, front, in, back, 0, tall, SIDE);
                if (z0 >= NEAR) wall(in, z0, away, z0, 0, tall, FRONT);
                if (n < 8 && k < 2) {                               // windows, only on the near ones
                    int floors = tall / 44;
                    for (int f = 0; f < floors; f++)
                        for (int w = 0; w < 3; w++) {
                            uint32_t on = hash2(h + (uint32_t)(f * 3 + w), (uint32_t)(b >> 9) * ((h >> 20 & 3) == 0));
                            int y0 = f * 44 + 18, w0 = in + side * (18 + w * 54);
                            if (z0 >= NEAR && on & 1) wall(w0, z0, w0 + side * 32, z0, y0, y0 + 18, LIGHT);
                            int a = z0 + 20 + w * 56;
                            if (k == 0 && on & 2 && a >= NEAR) wall(in, a, in, a + 34, y0, y0 + 18, on & 4 ? LIGHT : DARK);
                        }
                }
            }
    }
    // our ship
    int x = 80 + (icos(t * 4) * 26 >> 12), y = 122 + (isin(t * 9) * 5 >> 12), r = -(isin(t * 4) * 9 >> 12);
#define TRI(ax, ay, bx, by, cx, cy, col) gfx_poly((GfxPoint[]){ { x + (ax), y + (ay) + (ax) * r / 16 }, { x + (bx), y + (by) + (bx) * r / 16 }, { x + (cx), y + (cy) + (cx) * r / 16 } }, 3, col)
    TRI(0, -12, 26, 12, 4, 10, ROOF);
    TRI(0, -12, -4, 10, -26, 12, FRONT);
    TRI(0, -14, 6, 12, -6, 12, LIGHT);
    TRI(0, 0, 6, 12, -6, 12, DARK);
    TRI(-4, 12, 4, 12, 0, 16 + (t & 3) * 3, NEON);
    for (int i = 0; i < PAIRS; i++) {
        static const uint8_t sky[] = { 0x70, 0x72, 0x62, 0x64, 0x54, 0x56, 0x46, 0x48, 0x38, 0x3A };
        int glow = i < 36 ? 0 : (i - 36) / 6;
        row_reg[0][i] = sky[clampi(i / 4, 0, 9)];
        row_reg[1][i] = 0;
        row_reg[2][i] = (uint8_t)(i < 30 ? 0x82 : 0x84 + clampi(glow, 0, 3) * 2);
        row_reg[3][i] = (uint8_t)(i < 30 ? 0x64 : 0x64 + clampi(glow, 0, 3) * 2);
    }
}
