// video.c - four video formats on the bare protocol, with colors and sound samples per line
//
// Window layout: $A010 picture (168 x 40 bytes), $BA50 tables, $BE20 (frame page) tables of the
// blank areas and code. The DLI fires on scan line 8 and keeps the 6502 busy until line 247:
//   lines   9-43    one sample per line
//   lines  44-211   the picture, in pairs of lines: registers and one sample per line
//   lines 212-246   one sample per line
#include "demo.h"

#define IMG   0x0010
#define TAB   (IMG + ROWS * 40)
#define EDGE  35                          // sample lines above and below the picture
#define CODE  (WIN_PAGE + 0x20 + 2 * EDGE)

Video video;
uint8_t c8[PAIRS][CW];
uint8_t row_reg[4][PAIRS];
uint8_t nine[9];

enum { WSYNC = 0xD40A, PRIOR = 0xD01B, COLPM0 = 0xD012, COLPF0 = 0xD016, COLPF1, COLPF2, COLPF3, COLBK, AUDC4 = 0xD207 };

static uint8_t *out;
static uint8_t *image(int y) { return out + IMG + y * 40; }

// ---------------------------------------------------------------- 6502 code
static uint8_t *pc;
static void op1(int o) { *pc++ = (uint8_t)o; }
static void op2(int o, int v) { *pc++ = (uint8_t)o; *pc++ = (uint8_t)v; }
static void op3(int o, int a) { *pc++ = (uint8_t)o; *pc++ = (uint8_t)a; *pc++ = (uint8_t)(a >> 8); }
#define LDA_X(a) op3(0xBD, a)
#define LDY_X(a) op3(0xBC, a)
#define LDA_I(v) op2(0xA9, v)
#define LDX_I(v) op2(0xA2, v)
#define LDY_I(v) op2(0xA0, v)
#define STA(a)   op3(0x8D, a)
#define STY(a)   op3(0x8C, a)
static void loop_to(uint8_t *top) { op1(0xCA); op2(0xD0, 0); pc[-1] = (uint8_t)(top - pc); }   // DEX, BNE

// Tables are read from the last entry to the first, with X = count..1
static int table_at;
static int new_table(int count) { int t = table_at; table_at += count; return t; }
#define AT(t) (ATARI_ADDR(t) - 1)

static void edge_code(int table) {
    LDX_I(EDGE);
    uint8_t *top = pc;
    LDA_X(AT(table)); STA(WSYNC); STA(AUDC4);
    loop_to(top);
}

static void dli_code(const int reg[4], int s0, int s1) {
    static const uint16_t four[4] = { COLBK, COLPF0, COLPF1, COLPF2 }, ten[4] = { COLBK, COLPM0, COLPF0, COLPF1 };
    pc = out + CODE;
    op1(0x48); op1(0x8A); op1(0x48); op1(0x98); op1(0x48);           // save A, X, Y
    edge_code(WIN_PAGE + 0x20);
    LDX_I(PAIRS);
    uint8_t *top = pc;
    if (video <= V_16) {
        for (int l = 0; l < 2; l++) {
            LDA_X(AT(reg[l]));
            LDY_I(video == V_256 && l ? 0xC0 : 0x40);
            STA(WSYNC); STY(PRIOR); STA(COLBK);
            LDA_X(AT(l ? s1 : s0)); STA(AUDC4);
        }
    } else {
        const uint16_t *to = video == V_FOUR ? four : ten;
        LDA_X(AT(reg[0])); LDY_X(AT(reg[1]));
        STA(WSYNC); STA(to[0]); STY(to[1]);
        LDA_X(AT(reg[2])); STA(to[2]);
        LDA_X(AT(reg[3])); STA(to[3]);
        LDA_X(AT(s0)); STA(AUDC4);
        STA(WSYNC);
        LDA_X(AT(s1)); STA(AUDC4);
    }
    loop_to(top);
    LDA_I(0); STA(WSYNC); STA(COLBK); STA(COLPM0);                    // back to a black border
    edge_code(WIN_PAGE + 0x20 + EDGE);
    op1(0x68); op1(0xA8); op1(0x68); op1(0xAA); op1(0x68); op1(0x40);
}

// ---------------------------------------------------------------- pictures
static uint8_t level[16];                                           // brightness after fade and flash
static uint8_t tint(uint8_t c) {
    int l = level[c & 15];
    return (uint8_t)(l ? (c & 0xF0) | (l & 14) : 0);             // color registers ignore bit 0
}

static void pack_256(uint8_t *t0, uint8_t *t1) {
    int main_hue = 1;
    for (int y = 0; y < PAIRS; y++) {
        const uint8_t *s = c8[y], *end = s + CW;
        uint8_t *bright = image(2 * y), *hue = bright + 40;
        uint16_t weight[16] = { 0 };
        int sum = 0;
        for (; s < end; s++) { int l = *s & 15; weight[*s >> 4] += (uint16_t)(l < 4 ? 4 : l); sum += l; }
        // The brightness line takes the main hue of the row, and the hue line its average
        // brightness: that keeps the colors saturated. A hue has to win clearly to replace the
        // one of the row above, or similar rows would show stripes.
        int best = 1;
        for (int h = 2; h < 16; h++) if (weight[h] > weight[best]) best = h;
        if (weight[best] * 3 > weight[main_hue] * 4) main_hue = best;
        int average = level[clampi(sum / CW + 2, 3, 12)];
        // pixels much darker than that stay black in the hue line too
        int dark = average >> 1;
        s = c8[y];
        for (int x = 0; x < 40; x++, s += 2) {
            int a = s[0], b = s[1], la = level[a & 15], lb = level[b & 15];
            int ha = a >> 4, hb = b >> 4;
            if (!ha) ha = main_hue;
            if (!hb) hb = main_hue;
            if (la < dark) ha = 0;
            if (lb < dark) hb = 0;
            bright[x] = (uint8_t)(la << 4 | lb);
            hue[x] = (uint8_t)(ha << 4 | hb);
        }
        t0[PAIRS - 1 - y] = (uint8_t)(average ? main_hue << 4 : 0);
        t1[PAIRS - 1 - y] = (uint8_t)(average & 14);
    }
}
static void pack_nibbles(const uint8_t *map) {
    for (int y = 0; y < ROWS; y++) {
        const uint8_t *s = gfx_pixels[y];
        uint8_t *d = image(y);
        for (int x = 0; x < 40; x++, s += 4) d[x] = (uint8_t)(map[s[0]] << 4 | map[s[2]]);
    }
}
static void pack_four(void) {
    for (int y = 0; y < ROWS; y++) {
        const uint32_t *s = (const uint32_t *)(const void *)gfx_pixels[y];
        uint8_t *d = image(y);
        for (int x = 0; x < 40; x++) {                              // 4 bytes with 2 bits each -> 1 byte
            uint32_t v = s[x] & 0x03030303;
            d[x] = (uint8_t)(v << 6 | v >> 4 | v >> 14 | v >> 24);
        }
    }
}

void video_present(uint8_t *win, int fade, int flash, const uint8_t *samples) {
    static const uint8_t same[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    out = win;
    for (int i = 0; i < 16; i++) level[i] = (uint8_t)clampi((i * fade >> 4) + flash, 0, 15);
    uint8_t *pg = win + WIN_PAGE;
    memset(pg, 0, 0x20);
    memset(win, 0, IMG);
    pg[PG_DMACTL] = 0x22;
    pg[PG_PRIOR] = video <= V_16 ? 0x40 : video == V_NINE ? 0x80 : 0;
    pg[PG_CHBASE] = 0xE0;
    pg[PG_DLIVEC] = ATARI_ADDR(CODE) & 0xFF;
    pg[PG_DLIVEC + 1] = ATARI_ADDR(CODE) >> 8;

    table_at = TAB;
    int s0 = new_table(PAIRS), s1 = new_table(PAIRS), reg[4], regs = video <= V_16 ? 2 : 4;
    for (int i = 0; i < regs; i++) reg[i] = new_table(PAIRS);
    switch (video) {
    case V_256: pack_256(win + reg[0], win + reg[1]); break;
    case V_16:
        pack_nibbles(level);
        for (int y = 0; y < PAIRS; y++)
            win[reg[0] + PAIRS - 1 - y] = win[reg[1] + PAIRS - 1 - y] = fade ? row_reg[0][y] & 0xF0 : 0;
        break;
    default:
        if (video == V_FOUR) pack_four(); else pack_nibbles(same);
        for (int r = 0; r < 4; r++)
            for (int y = 0; y < PAIRS; y++) win[reg[r] + PAIRS - 1 - y] = tint(row_reg[r][y]);
        if (video == V_NINE)
            for (int i = 1; i < 8; i++) pg[PG_COLOR + i] = tint(nine[i]);
    }
    // samples in screen order: 35 lines, the picture, 35 lines. The sound copied at the VBI
    // carries one more, in the middle of the gap.
    for (int i = 0; i < EDGE; i++) {
        pg[0x20 + EDGE - 1 - i] = samples[i];
        pg[0x20 + 2 * EDGE - 1 - i] = samples[EDGE + ROWS + i];
    }
    for (int y = 0; y < PAIRS; y++) {
        win[s0 + PAIRS - 1 - y] = samples[EDGE + 2 * y];
        win[s1 + PAIRS - 1 - y] = samples[EDGE + 2 * y + 1];
    }
    dli_code(reg, s0, s1);

    uint8_t *dl = win + WIN_DL;
    *dl++ = 0x80;                                                   // scan line 8, with the DLI
    for (int i = 0; i < 4; i++) *dl++ = 0x70;
    *dl++ = 0x20;
    int mode = video == V_FOUR ? 0x0E : 0x0F;
    for (int y = 0; y < ROWS; y++) {
        int a = ATARI_ADDR(IMG + y * 40);
        if (y && a != 0xB000) { *dl++ = (uint8_t)mode; continue; }
        *dl++ = (uint8_t)(mode | 0x40); *dl++ = (uint8_t)a; *dl++ = (uint8_t)(a >> 8);
    }
    *dl++ = 0x41; *dl++ = ATARI_ADDR(WIN_DL) & 0xFF; *dl++ = ATARI_ADDR(WIN_DL) >> 8;
}

// Text for V_256: drawn with the library in a corner of gfx_pixels, which that format does not use
void c8_text(int x, int y, const char *s, uint8_t color) {
    gfx_rect(0, 0, GFX_W, 5, 0);
    gfx_text_ex(0, 0, s, 1, 2, 1);
    for (int v = 0; v < 5; v++)
        for (int u = 0; u < CW; u++)
            if (gfx_pixels[v][2 * u] && x + u >= 0 && x + u < CW && y + v >= 0 && y + v < PAIRS) c8[y + v][x + u] = color;
}
