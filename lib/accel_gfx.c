// accel_gfx.c - see accel_gfx.h
#include "accel_gfx.h"
#include <string.h>

#define IMG_BPL 40
#define IMG_OFF 0x0010        // $A010: row 102 starts exactly at $B000 (ANTIC's 4 KB limit)
#define TEXT_OFF (IMG_OFF + GFX_H * IMG_BPL)      // the 40 characters of the caption
#define MAX_CHANGES 64

_Static_assert(TEXT_OFF + 40 <= WIN_FREE_SIZE, "the image does not fit in the window");

uint8_t gfx_pixels[GFX_H][GFX_W] __attribute__((aligned(4)));

static GfxMode mode = GFX_GR10;
static GfxPair pair = GFX_PAIR_KEEP;
static uint8_t palette[9];
static uint8_t remap[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
static struct { uint8_t row, index, color; } change[MAX_CHANGES];   // sorted by row
static int changes;
static uint8_t panel_rows, panel_color[4];
static uint8_t caption_on, caption_back, caption_light, caption[40];   // screen codes
static uint8_t samples_on;
static uint8_t mix_color, mix_level;
static int clip_x0 = 0, clip_y0 = 0, clip_x1 = GFX_W, clip_y1 = GFX_H;

// ---------------------------------------------------------------- setup
ACCEL_SMALL void gfx_mode(GfxMode m) {
    mode = m;
    pair = GFX_PAIR_KEEP;
    memset(palette, 0, sizeof palette);
    gfx_remap(NULL);
    gfx_splits_clear();
    gfx_clip_reset();
    panel_rows = caption_on = mix_level = 0;
}
GfxMode gfx_current_mode(void) { return mode; }
static int color_count(void) { return mode == GFX_GR10 ? 9 : 4; }
void gfx_color(int index, uint8_t color) {
    if (index >= 0 && index < color_count()) palette[index] = color;
}
ACCEL_SMALL void gfx_palette(const uint8_t *colors, int count) {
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

void gfx_panel(int rows, const uint8_t colors[4]) {
    panel_rows = (uint8_t)(rows <= 0 || mode != GFX_GR10 ? 0 : rows > GFX_H - 1 ? GFX_H - 1 : rows);
    if (panel_rows) memcpy(panel_color, colors, 4);
}
void gfx_caption(const char *text, uint8_t background, uint8_t brightness) {
    caption_on = text != NULL;
    if (!text) return;
    int n = (int)strlen(text);
    if (n > 40) n = 40;
    memset(caption, 0, 40);
    for (int i = 0; i < n; i++) {                                    // ASCII -> screen code
        uint8_t c = (uint8_t)text[i];
        caption[(40 - n) / 2 + i] = c >= 32 && c < 96 ? c - 32 : c >= 'a' && c <= 'z' ? c : 0;
    }
    caption_back = background;
    caption_light = brightness;
}
void gfx_samples(int on) { samples_on = on != 0; }

// ---------------------------------------------------------------- drawing
void gfx_mix(uint8_t second, int level) {
    mix_color = second;
    mix_level = (uint8_t)(level < 0 ? 0 : level > 8 ? 8 : level);
}
ACCEL_SMALL static void mixed_span(int y, int x0, int x1, uint8_t c) {
    uint8_t *row = gfx_pixels[y];
    static const uint8_t order[4][2] = { { 0, 4 }, { 6, 2 }, { 1, 5 }, { 7, 3 } };
    uint32_t a = order[y & 3][0] < mix_level ? mix_color : c, b = order[y & 3][1] < mix_level ? mix_color : c;
    uint32_t four = mode == GFX_GR10 ? a | a << 8 | b << 16 | b << 24 : (a | b << 8) * 0x10001u;   // columns 0-3, little endian
    for (; x0 < x1 && x0 & 3; x0++) row[x0] = (uint8_t)(four >> 8 * (x0 & 3));
    for (; x0 + 4 <= x1; x0 += 4) memcpy(__builtin_assume_aligned(row + x0, 4), &four, 4);
    for (; x0 < x1; x0++) row[x0] = (uint8_t)(four >> 8 * (x0 & 3));
}
// columns [x0, x1) of a row, already clipped
static inline void span(int y, int x0, int x1, uint8_t c) {
    if (mix_level) mixed_span(y, x0, x1, c);
    else memset(&gfx_pixels[y][x0], c, (size_t)(x1 - x0));
}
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
    for (; y < y1; y++) span(y, x, x1, c);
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
        if (x0 < x1) span(y, x0, x1, c);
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
static const char font_chars[] = " !&'+,-./0123456789:<>ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const uint16_t font3x5[] = {            // 15 bits, from the top left
    0x0000, 0x2482, 0x2AAB, 0x2400, 0x05D0, 0x0014, 0x01C0, 0x0002, 0x12A4, 0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF,
    0x79EF, 0x7292, 0x7BEF, 0x7BCF, 0x0410, 0x1511, 0x4454, 0x2BED, 0x6BAE, 0x3923, 0x6B6E, 0x79A7,
    0x79A4, 0x396B, 0x5BED, 0x7497, 0x126A, 0x5BAD, 0x4927, 0x5FED, 0x6B6D, 0x2B6A, 0x6BA4, 0x2B73,
    0x6BAD, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92, 0x72A7,
};
_Static_assert(sizeof font3x5 / sizeof font3x5[0] == sizeof font_chars - 1, "font table size");

int gfx_text_width(const char *s, int sx) {
    int n = (int)strlen(s);
    return n ? n * 4 * sx - sx : 0;
}
ACCEL_SMALL void gfx_text_ex(int x, int y, const char *s, uint8_t c, int sx, int sy) {
    int level = mix_level;
    mix_level = 0;                                                   // text is always solid
    for (; *s; s++, x += 4 * sx) {
        char ch = *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s;
        const char *at = strchr(font_chars, ch);
        if (!at) continue;
        uint16_t g = font3x5[at - font_chars];
        for (int r = 0; r < 5; r++, g = (uint16_t)(g << 3)) {
            for (int b = 0; b < 3; b++) {
                int n = 0;                                           // neighbors go in one rectangle
                while (b + n < 3 && g & (0x4000 >> (b + n))) n++;
                if (n) gfx_rect(x + b * sx, y + r * sy, n * sx, sy, c);
                b += n;
            }
        }
    }
    mix_level = (uint8_t)level;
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
    const uint8_t *s = gfx_pixels[0], *end = s + GFX_W * (GFX_H - panel_rows), *L = remap;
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
ACCEL_SMALL static void write_panel(uint8_t *dst) {
    for (const uint8_t *s = (const uint8_t *)gfx_pixels + GFX_W * (GFX_H - panel_rows), *end = (const uint8_t *)gfx_pixels + sizeof gfx_pixels; s < end; s += 4)
        *dst++ = (uint8_t)((s[0] & 3) << 6 | (s[1] & 3) << 4 | (s[2] & 3) << 2 | (s[3] & 3));
}

// ---------------------------------------------------------------- the frame program
// Panel, caption and samples share one DLI: 6502 code written into the frame page that starts
// on scan line 15 and stays until line 246. It counts lines in pairs, with a sample in each
// pair, and changes registers on the blank line above the panel and above the caption.
#define CODE_OFF (WIN_PAGE + DLI_TAB_BK)                             // the tables are not used then
#define FIRST_LINE 16
#define LAST_LINE  246
enum { LDA = 0xA9, STA = 0x8D, WSYNC = 0xD40A, PRIOR = 0xD01B, COLPM0 = 0xD012, AUDC4 = 0xD207 };
static struct { uint16_t at; uint8_t count; } part[3];               // sample tables, last sample first
static int parts;
static uint8_t *code;

ACCEL_FLASH_CODE static void op(int instruction, int address) {
    *code++ = (uint8_t)instruction;
    *code++ = (uint8_t)address;
    *code++ = (uint8_t)(address >> 8);
}
ACCEL_FLASH_CODE static void set(int address, int value) {
    *code++ = LDA;
    *code++ = (uint8_t)value;
    op(STA, address);
}
ACCEL_FLASH_CODE static void write_program(uint8_t *win, int panel_line, int caption_line) {
    uint8_t *table[3] = { 0 };
    int line = FIRST_LINE;
    parts = 0;
    code = win + CODE_OFF;
    *code++ = 0x48; *code++ = 0x8A; *code++ = 0x48;                  // PHA, TXA, PHA
    op(STA, WSYNC);
    for (;;) {
        int event = panel_line > line ? panel_line : caption_line > line ? caption_line : LAST_LINE;
        if ((event - line) & 1) op(STA, WSYNC);
        int n = (event - line) / 2;
        if (n) {
            *code++ = 0xA2; *code++ = (uint8_t)n;                    // LDX #n
            uint8_t *loop = code;
            if (samples_on) {
                table[parts] = code + 1;
                part[parts++].count = (uint8_t)n;
                op(0xBD, 0);                                         // LDA table-1,X
                op(STA, AUDC4);
            }
            op(STA, WSYNC);
            op(STA, WSYNC);
            *code++ = 0xCA;                                          // DEX
            *code++ = 0xD0;                                          // BNE loop
            *code = (uint8_t)(loop - code - 1);
            code++;
        }
        line = event;
        if (event == panel_line) {
            set(COLPM0 + C_BK, panel_color[0]);
            set(PRIOR, 0);
            for (int i = 1; i < 4; i++) set(COLPM0 + C_PF0 + i - 1, panel_color[i]);
        } else if (event == caption_line) {
            set(COLPM0 + C_BK, caption_back);
            if (mode == GFX_GR10 && !panel_rows) set(PRIOR, 0);
            set(COLPM0 + C_PF2, caption_back);
            set(COLPM0 + C_PF1, caption_light);
        } else break;
    }
    *code++ = 0x68; *code++ = 0xAA; *code++ = 0x68; *code++ = 0x40;  // PLA, TAX, PLA, RTI
    // Tables go after the code. The one below the caption fits in the 16 bytes above the image.
    int at = (int)(code - win);
    for (int i = 0; i < parts; i++) {
        int low = i > 0 && i == parts - 1 && part[i].count <= IMG_OFF;
        part[i].at = (uint16_t)(low ? 0 : at);
        if (!low) at += part[i].count;
        int address = ATARI_ADDR(part[i].at) - 1;
        table[i][0] = (uint8_t)address;
        table[i][1] = (uint8_t)(address >> 8);
    }
    win[WIN_PAGE + PG_DLIVEC] = ATARI_ADDR(CODE_OFF) & 0xFF;
    win[WIN_PAGE + PG_DLIVEC + 1] = ATARI_ADDR(CODE_OFF) >> 8;
}
void gfx_put_samples(uint8_t *win, const uint8_t *samples) {
    int left = GFX_SAMPLES;
    for (int i = 0; i < parts; i++)
        for (int n = part[i].count; n-- && left; left--) win[part[i].at + n] = *samples++;
}

ACCEL_SMALL static void write_rest(uint8_t *win) {
    // frame page: initial colors and one DLI table entry per split row
    uint8_t *pg = win + WIN_PAGE, reg[9] = { 0 };
    uint8_t rows[PG_DLI_MAX];
    int nrows = 0, program = panel_rows || caption_on || samples_on;
    memset(pg, 0, 256);
    for (int i = 0; i < color_count(); i++) reg[reg_of(i)] = palette[i];
    memcpy(pg + PG_COLOR, reg, 9);
    pg[PG_DMACTL] = 0x22;                                            // normal width + DL DMA
    pg[PG_PRIOR] = mode == GFX_GR10 ? 0x80 : 0x00;
    pg[PG_CHBASE] = 0xE0;
    for (int i = 0; i < changes && !program; nrows++) {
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
    // A panel or a caption add a blank line above them, taken from the blank lines at the top.
    uint8_t *d = win + WIN_DL;
    int blank = 32 - (panel_rows ? 1 : 0) - (caption_on ? 9 : 0), panel_at = GFX_H - panel_rows;
    parts = 0;
    if (program) write_program(win, panel_rows ? 8 + blank + panel_at : 0, caption_on ? 215 : 0);
    for (int left = blank; left > 0; left -= 8) *d++ = (uint8_t)(((left > 8 ? 8 : left) - 1) << 4);
    if (program) win[WIN_DL] |= 0x80;
    for (int y = 0, n = 0; y < GFX_H; y++) {
        int addr = ATARI_ADDR(IMG_OFF + IMG_BPL * y);
        int lms = y == 0 || (addr & 0x0FFF) == 0;                    // first row and 4 KB boundary
        int dli = n < nrows && y + 1 == rows[n];
        n += dli;
        if (panel_rows && y == panel_at) *d++ = 0x00;                // one blank line
        *d++ = (uint8_t)((mode == GFX_GR10 && y < panel_at ? 0x0F : 0x0E) | (lms ? 0x40 : 0) | (dli ? 0x80 : 0));
        if (lms) { *d++ = addr & 0xFF; *d++ = (uint8_t)(addr >> 8); }
    }
    if (caption_on) {
        memcpy(win + TEXT_OFF, caption, 40);
        *d++ = 0x00;
        *d++ = 0x42;
        *d++ = ATARI_ADDR(TEXT_OFF) & 0xFF;
        *d++ = ATARI_ADDR(TEXT_OFF) >> 8;
    }
    *d++ = 0x41;                                                     // jump and wait for VBI
    *d++ = ATARI_ADDR(WIN_DL) & 0xFF;
    *d++ = ATARI_ADDR(WIN_DL) >> 8;
}
void gfx_present(uint8_t *win) {
    write_image(win + IMG_OFF);
    if (panel_rows) write_panel(win + IMG_OFF + (GFX_H - panel_rows) * IMG_BPL);
    write_rest(win);
}
