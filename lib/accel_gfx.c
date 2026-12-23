// accel_gfx.c - see accel_gfx.h
#include "accel_gfx.h"
#include <string.h>

#define IMG_BPL 40
#define IMG_OFF 0x0010        // $A010: row 102 starts exactly at $B000 (ANTIC's 4 KB limit)
#define MAX_CHANGES 64

_Static_assert(IMG_OFF + GFX_H * IMG_BPL <= WIN_FREE_SIZE, "the image does not fit in the window");

uint8_t gfx_pixels[GFX_H][GFX_W] __attribute__((aligned(4)));

static GfxMode mode = GFX_GR10;
static GfxPair pair = GFX_PAIR_KEEP;
static uint8_t palette[9];
static uint8_t remap[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
static struct { uint8_t row, index, color; } change[MAX_CHANGES];   // sorted by row
static int changes;
static int clip_x0 = 0, clip_y0 = 0, clip_x1 = GFX_W, clip_y1 = GFX_H;

// ---------------------------------------------------------------- setup
void gfx_mode(GfxMode m) {
    mode = m;
    pair = GFX_PAIR_KEEP;
    memset(palette, 0, sizeof palette);
    gfx_remap(NULL);
    gfx_splits_clear();
    gfx_clip_reset();
}
GfxMode gfx_current_mode(void) { return mode; }
static int color_count(void) { return mode == GFX_GR10 ? 9 : 4; }
void gfx_color(int index, uint8_t color) {
    if (index >= 0 && index < color_count()) palette[index] = color;
}
void gfx_palette(const uint8_t *colors, int count) {
    for (int i = 0; i < count; i++) gfx_color(i, colors[i]);
}
void gfx_pair(GfxPair rule) { pair = rule; }
void gfx_remap(const uint8_t map[16]) {
    for (int i = 0; i < 16; i++) remap[i] = map ? map[i] & 15 : (uint8_t)i;
}
void gfx_splits_clear(void) { changes = 0; }
int gfx_split(int row, int index, uint8_t color) {
    if (row < 1 || row >= GFX_H || index < 0 || index >= color_count()) return 0;
    int rows = 0, known = 0, at = 0;
    for (int i = 0; i < changes; i++) {
        if (change[i].row == row) {
            known = 1;
            if (change[i].index == index) { change[i].color = color; return 1; }
        }
        if (i == 0 || change[i].row != change[i - 1].row) rows++;
        if (change[i].row <= row) at = i + 1;
    }
    if (changes == MAX_CHANGES || (!known && rows == PG_DLI_MAX)) return 0;
    for (int i = changes++; i > at; i--) change[i] = change[i - 1];
    change[at].row = (uint8_t)row;
    change[at].index = (uint8_t)index;
    change[at].color = color;
    return 1;
}

// ---------------------------------------------------------------- drawing
void gfx_clear(uint8_t c) { memset(gfx_pixels, c, sizeof gfx_pixels); }
void gfx_clip(int x, int y, int w, int h) {
    clip_x0 = x < 0 ? 0 : x;
    clip_y0 = y < 0 ? 0 : y;
    clip_x1 = x + w > GFX_W ? GFX_W : x + w;
    clip_y1 = y + h > GFX_H ? GFX_H : y + h;
}
void gfx_clip_reset(void) { gfx_clip(0, 0, GFX_W, GFX_H); }

void gfx_pixel(int x, int y, uint8_t c) {
    if (x >= clip_x0 && x < clip_x1 && y >= clip_y0 && y < clip_y1) gfx_pixels[y][x] = c;
}

void gfx_rect(int x, int y, int w, int h, uint8_t c) {
    int x1 = x + w, y1 = y + h;
    if (x < clip_x0) x = clip_x0;
    if (y < clip_y0) y = clip_y0;
    if (x1 > clip_x1) x1 = clip_x1;
    if (y1 > clip_y1) y1 = clip_y1;
    if (x >= x1) return;
    for (; y < y1; y++) memset(&gfx_pixels[y][x], c, (size_t)(x1 - x));
}

void gfx_line(int x0, int y0, int x1, int y1, uint8_t c) {          // Bresenham
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        gfx_pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

// Convex polygon in 24.8 fixed point. A pixel is painted when its center is inside, so
// polygons that share an edge neither overlap nor leave gaps.
static int32_t span_l[GFX_H], span_r[GFX_H];
static int ceil_q8(int32_t v) { return -((-v) >> 8); }
static int32_t limit_q8(int32_t v) {          // keeps every product below within 32 bits
    const int32_t m = 1 << 21;
    return v > m ? m : v < -m ? -m : v;
}
void gfx_poly_q8(const GfxPoint *p, int n, uint8_t c) {
    int32_t X[16], Y[16];
    if (n < 3 || n > 16) return;
    int32_t ymin = INT32_MAX, ymax = INT32_MIN;
    for (int i = 0; i < n; i++) {
        X[i] = limit_q8(p[i].x);
        Y[i] = limit_q8(p[i].y);
        if (Y[i] < ymin) ymin = Y[i];
        if (Y[i] > ymax) ymax = Y[i];
    }
    int y0 = ceil_q8(ymin - 128), y1 = ceil_q8(ymax - 128);          // [y0, y1)
    if (y0 < clip_y0) y0 = clip_y0;
    if (y1 > clip_y1) y1 = clip_y1;
    if (y0 >= y1) return;
    for (int y = y0; y < y1; y++) { span_l[y] = INT32_MAX; span_r[y] = INT32_MIN; }
    for (int i = 0; i < n; i++) {
        int j = i + 1 == n ? 0 : i + 1;
        int32_t xa = X[i], ya = Y[i], xb = X[j], yb = Y[j];
        if (ya == yb) continue;
        if (ya > yb) { int32_t t = xa; xa = xb; xb = t; t = ya; ya = yb; yb = t; }
        int ys = ceil_q8(ya - 128), ye = ceil_q8(yb - 128);
        if (ys < y0) ys = y0;
        if (ye > y1) ye = y1;
        if (ys >= ye) continue;
        // slope in 24.8 with integer division (done in hardware by the RP2040)
        int32_t slope = (xb - xa) * 256 / (yb - ya);
        int32_t d = ys * 256 + 128 - ya;
        int32_t x = xa + d * (slope >> 8) + ((d * (slope & 255)) >> 8);
        for (int y = ys; y < ye; y++, x += slope) {
            if (x < span_l[y]) span_l[y] = x;
            if (x > span_r[y]) span_r[y] = x;
        }
    }
    for (int y = y0; y < y1; y++) {
        if (span_l[y] > span_r[y]) continue;
        int x0 = ceil_q8(span_l[y] - 128), x1 = ceil_q8(span_r[y] - 128);
        if (x0 < clip_x0) x0 = clip_x0;
        if (x1 > clip_x1) x1 = clip_x1;
        if (x0 < x1) memset(&gfx_pixels[y][x0], c, (size_t)(x1 - x0));
    }
}
void gfx_poly(const GfxPoint *p, int n, uint8_t c) {
    GfxPoint q[16];
    if (n < 3 || n > 16) return;
    for (int i = 0; i < n; i++) {
        int x = p[i].x, y = p[i].y;
        q[i].x = (x > 8191 ? 8191 : x < -8191 ? -8191 : x) * 256;
        q[i].y = (y > 8191 ? 8191 : y < -8191 ? -8191 : y) * 256;
    }
    gfx_poly_q8(q, n, c);
}

int gfx_sprite_width(const GfxSprite *s) { return mode == GFX_GR10 ? 2 * s->w : s->w; }
int gfx_sprite_height(const GfxSprite *s) { return s->tall > 1 ? s->h * s->tall : s->h; }
void gfx_sprite(const GfxSprite *s, int x, int y, int flags) {
    int wide = mode == GFX_GR10 ? 2 : 1, tall = s->tall > 1 ? s->tall : 1;
    if (wide == 2) x &= ~1;                                          // align to screen pixels
    for (int r = 0; r < s->h * tall; r++) {
        int py = y + r;
        if (py < clip_y0 || py >= clip_y1) continue;
        const char *row = s->art + s->w * (flags & GFX_FLIP_Y ? s->h - 1 - r / tall : r / tall);
        for (int k = 0; k < s->w; k++) {
            char ch = row[flags & GFX_FLIP_X ? s->w - 1 - k : k];
            uint8_t c;
            if (ch >= '0' && ch <= '9') c = (uint8_t)(ch - '0');
            else if (ch >= 'A' && ch <= 'F') c = (uint8_t)(ch - 'A' + 10);
            else continue;
            int px = x + k * wide;
            for (int i = 0; i < wide; i++, px++)
                if (px >= clip_x0 && px < clip_x1) gfx_pixels[py][px] = c;
        }
    }
}

// ---------------------------------------------------------------- 3x5 font
static const char font_chars[] = " !'-./0123456789:<>ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const uint16_t font3x5[] = {            // 15 bits, from the top left
    0x0000, 0x2482, 0x2400, 0x01C0, 0x0002, 0x12A4, 0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF,
    0x79EF, 0x7292, 0x7BEF, 0x7BCF, 0x0410, 0x1511, 0x4454, 0x2BED, 0x6BAE, 0x3923, 0x6B6E, 0x79A7,
    0x79A4, 0x396B, 0x5BED, 0x7497, 0x126A, 0x5BAD, 0x4927, 0x5FED, 0x6B6D, 0x2B6A, 0x6BA4, 0x2B73,
    0x6BAD, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92, 0x72A7,
};
_Static_assert(sizeof font3x5 / sizeof font3x5[0] == sizeof font_chars - 1, "font table size");

int gfx_text_width(const char *s, int sx) {
    int n = (int)strlen(s);
    return n ? n * 4 * sx - sx : 0;
}
void gfx_text_ex(int x, int y, const char *s, uint8_t c, int sx, int sy) {
    for (; *s; s++, x += 4 * sx) {
        char ch = *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s;
        const char *at = strchr(font_chars, ch);
        if (!at) continue;
        uint16_t g = font3x5[at - font_chars];
        for (int b = 0; b < 15; b++)
            if (g & (0x4000 >> b)) gfx_rect(x + b % 3 * sx, y + b / 3 * sy, sx, sy, c);
    }
}
void gfx_text(int x, int y, const char *s, uint8_t c) { gfx_text_ex(x, y, s, c, 2, 3); }
void gfx_text_center(int y, const char *s, uint8_t c) {
    gfx_text(((GFX_W - gfx_text_width(s, 2)) / 2) & ~1, y, s, c);
}
void gfx_number(int x, int y, int value, int digits, uint8_t c) {
    char t[12];
    if (digits < 1) digits = 1;
    if (digits > 10) digits = 10;
    unsigned v = value < 0 ? 0u : (unsigned)value;
    t[digits] = 0;
    for (int i = digits - 1; i >= 0; i--, v /= 10) t[i] = (char)('0' + v % 10);
    gfx_text(x, y, t, c);
}

// ---------------------------------------------------------------- output
// register (in PG_COLOR order) that shows each color index
static int reg_of(int index) {
    static const uint8_t mode_e[4] = { C_BK, C_PF0, C_PF1, C_PF2 };
    return mode == GFX_GR10 ? index : mode_e[index & 3];
}

static void write_image(uint8_t *dst) {
    const uint8_t *s = gfx_pixels[0], *end = s + GFX_W * GFX_H, *L = remap;
    if (mode == GFX_MODE_E)
        for (; s < end; s += 4)
            *dst++ = (uint8_t)((L[s[0] & 15] & 3) << 6 | (L[s[1] & 15] & 3) << 4 |
                               (L[s[2] & 15] & 3) << 2 | (L[s[3] & 15] & 3));
    else if (pair == GFX_PAIR_LEFT)
        for (; s < end; s += 4) *dst++ = (uint8_t)(L[s[0] & 15] << 4 | L[s[2] & 15]);
    else
        for (; s < end; s += 4)
            *dst++ = (uint8_t)(L[(s[0] ? s[0] : s[1]) & 15] << 4 | L[(s[2] ? s[2] : s[3]) & 15]);
}

void gfx_present(uint8_t *win) {
    write_image(win + IMG_OFF);

    // frame page: initial colors and one DLI table entry per split row
    uint8_t *pg = win + WIN_PAGE, reg[9] = { 0 };
    uint8_t rows[PG_DLI_MAX];
    int nrows = 0;
    memset(pg, 0, 256);
    for (int i = 0; i < color_count(); i++) reg[reg_of(i)] = palette[i];
    memcpy(pg + PG_COLOR, reg, 9);
    pg[PG_DMACTL] = 0x22;                                            // normal width + DL DMA
    pg[PG_PRIOR] = mode == GFX_GR10 ? 0x80 : 0x00;
    pg[PG_CHBASE] = 0xE0;
    for (int i = 0; i < changes; nrows++) {
        rows[nrows] = change[i].row;
        for (; i < changes && change[i].row == rows[nrows]; i++) reg[reg_of(change[i].index)] = change[i].color;
        pg[DLI_TAB_BK + nrows] = reg[C_BK];
        for (int n = 0; n < 4; n++) {
            pg[DLI_TAB_PF(n) + nrows] = reg[C_PF0 + n];
            pg[DLI_TAB_PM(n) + nrows] = reg[C_PM0 + n];
        }
        pg[DLI_TAB_CHBASE + nrows] = 0xE0;
    }

    // display list: 32 blank lines, then 184 lines. The DLI goes on the row before the split.
    uint8_t *d = win + WIN_DL;
    for (int i = 0; i < 4; i++) *d++ = 0x70;
    for (int y = 0, n = 0; y < GFX_H; y++) {
        int addr = ATARI_ADDR(IMG_OFF + IMG_BPL * y);
        int lms = y == 0 || (addr & 0x0FFF) == 0;                    // first row and 4 KB boundary
        int dli = n < nrows && y + 1 == rows[n];
        n += dli;
        *d++ = (uint8_t)((mode == GFX_GR10 ? 0x0F : 0x0E) | (lms ? 0x40 : 0) | (dli ? 0x80 : 0));
        if (lms) { *d++ = addr & 0xFF; *d++ = (uint8_t)(addr >> 8); }
    }
    *d++ = 0x41;                                                     // jump and wait for VBI
    *d++ = ATARI_ADDR(WIN_DL) & 0xFF;
    *d++ = ATARI_ADDR(WIN_DL) >> 8;
}
