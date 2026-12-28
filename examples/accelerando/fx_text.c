// fx_text.c - boot screen, logo with a water reflection, and credits. All in mode E.
#include "demo.h"

static void fill_rows(int bk, int c1, int c2, int c3) {
    for (int y = 0; y < PAIRS; y++) {
        row_reg[0][y] = (uint8_t)bk; row_reg[1][y] = (uint8_t)c1; row_reg[2][y] = (uint8_t)c2; row_reg[3][y] = (uint8_t)c3;
    }
}

// ---------------------------------------------------------------- boot screen
// Text appears letter by letter from 'frame' on, 'speed' frames for each letter
typedef struct { int frame, line, speed; const char *text; } Typed;
static const Typed typed[] = {
    {   0, 0, 0, "ATARI 800XL  1983" },
    {   0, 2, 0, "READY" },
    {  50, 3, 6, "HOW FAST CAN I GO" },
    { 165, 4, 0, "1.79 MHZ" },
    { 200, 6, 0, "CARTRIDGE FOUND:" },
    { 225, 7, 3, "ACCEL  250 MHZ X 2" },
    { 300, 9, 0, "HOLD ON" },
};
#define TUBE_OFF 400                      // the picture collapses into a line
void boot_draw(int t) {
    video = V_FOUR;
    gfx_clear(0);
    int dx = 0;
    if (t > 340 && t < TUBE_OFF) dx = (int)(hash2((uint32_t)t, 1) % (uint32_t)((t - 330) / 6 + 1)) - (t - 330) / 12;
    fill_rows(0x94, 0x9A, 0x9A, 0x9E);
    if (t < TUBE_OFF) {
        int cx = 0, cy = 0;
        for (unsigned i = 0; i < sizeof typed / sizeof *typed; i++) {
            const Typed *p = &typed[i];
            if (t < p->frame) break;
            char line[24];
            int n = p->speed ? (t - p->frame) / p->speed : 23, len = (int)strlen(p->text);
            if (n > len) n = len;
            memcpy(line, p->text, (size_t)n);
            line[n] = 0;
            gfx_text_ex(6 + dx, 10 + p->line * 14, line, 1, 2, 2);
            cx = p->speed ? 6 + n * 8 : 6; cy = 10 + p->line * 14 + (p->speed && n < len ? 0 : 15);
        }
        if (t & 16 || t < 170) gfx_rect(cx + dx, cy, 7, 11, 1);
        if (t > 340) {                                              // interference
            int from = (int)(hash2((uint32_t)t, 2) % PAIRS);
            for (int y = from; y < from + (t - 340) / 4 && y < PAIRS; y++) row_reg[0][y] = (uint8_t)hash2((uint32_t)t, (uint32_t)y);
        }
        return;
    }
    int k = t - TUBE_OFF;                                           // 16 frames to a line, then to a dot
    int half = k < 14 ? 84 - k * 6 : 1, wide = k < 14 ? 80 : 80 - (k - 14) * 7;
    fill_rows(0, 0x9A, 0x9C, 0x0F);
    if (wide > 0) gfx_rect(80 - wide, 84 - half, 2 * wide, 2 * half, k < 8 ? 2 : 3);
}
void boot_sound(int t, uint8_t *r, uint8_t *samples) {
    memset(samples, 0x18, LINE_SAMPLES);
    for (unsigned i = 0; i < sizeof typed / sizeof *typed; i++) {
        int k = t - typed[i].frame, len = (int)strlen(typed[i].text) * typed[i].speed;
        if (k >= 0 && k < len && k % typed[i].speed < 2) { r[0] = 0x20; r[1] = 0x86; }   // key click
        if (!typed[i].speed && t > 5 && k >= 0 && k < 5) { r[0] = 0x28; r[1] = 0xA6; }    // beep
    }
    if (t > 340 && t < TUBE_OFF) { r[2] = (uint8_t)hash2((uint32_t)t, 3); r[3] = (uint8_t)(0x80 | (t - 330) / 9); }
    if (t >= TUBE_OFF && t < TUBE_OFF + 40) { r[2] = (uint8_t)(10 + (t - TUBE_OFF) * 6); r[3] = (uint8_t)(0xA0 | (40 - t + TUBE_OFF) / 4); }
}

// ---------------------------------------------------------------- logo
typedef struct { int8_t x[4], y[4]; } Piece;                        // convex, y down
#define BOX(l, t, r, b) { { l, r, r, l }, { t, t, b, b } }
static const Piece letter_a[] = { { { 3, 7, 3, 0 }, { 0, 0, 14, 14 } }, { { 5, 7, 10, 7 }, { 0, 0, 14, 14 } }, BOX(3, 8, 7, 11) };
static const Piece letter_c[] = { { { 2, 10, 10, 1 }, { 0, 0, 3, 3 } }, BOX(0, 2, 3, 12), { { 1, 10, 10, 2 }, { 11, 11, 14, 14 } } };
static const Piece letter_e[] = { BOX(0, 0, 10, 3), BOX(0, 2, 3, 12), BOX(0, 5, 8, 8), BOX(0, 11, 10, 14) };
static const Piece letter_l[] = { BOX(0, 0, 3, 14), BOX(2, 11, 10, 14) };
static const struct { const Piece *piece; int count; } word[5] = { { letter_a, 3 }, { letter_c, 3 }, { letter_c, 3 }, { letter_e, 4 }, { letter_l, 2 } };

static int rs, rc, ts, tc;
static GfxPoint logo_point(int x, int y, int z, int cx, int cy, int cz) {   // 1/16 units, turned and in perspective
    int x1 = (x * rc + z * rs) >> 12, z1 = (z * rc - x * rs) >> 12;
    int y1 = (y * tc - z1 * ts) >> 12, z2 = (z1 * tc + y * ts) >> 12;
    int k = (200 << 12) / clampi(z2 + 1000 + cz, 120, 100000);
    return (GfxPoint){ (cx << 8) + (x1 * k >> 4), (cy << 8) + (y1 * k * 7 >> 6) };
}
#define WATER 112
static void bars(int t, int b) {                                    // copper bars behind the logo
    for (int y = 0; y < PAIRS; y++) row_reg[0][y] = 0;
    for (int i = 0; i < 6; i++) {
        int c = 26 + (isin(t * 6 + i * 90) * 22 >> 12), hue = 1 + (i * 2 + (b >> 10)) % 15;
        for (int d = -5; d <= 5; d++) {
            int l = 10 - 2 * (d < 0 ? -d : d);
            if (c + d >= 0 && c + d < WATER / 2 && (row_reg[0][c + d] & 15) < l) row_reg[0][c + d] = (uint8_t)(hue << 4 | l);
        }
    }
}
void title_draw(int t, int b, int rising) {
    video = V_FOUR;
    gfx_clear(0);
    for (int i = 0; i < 70; i++) {                                  // stars in three layers
        uint32_t h = hash2((uint32_t)i, 11);
        int x = (int)((h & 255) + (uint32_t)(t * (1 + i % 3))) % 160;
        gfx_pixel(159 - x, (int)(h >> 8) % WATER, 3);
    }
    int yaw = isin(t * 6) * (rising ? 40 : 80) >> 12, pitch = isin(t * 4 + 100) * 40 >> 12, cy = 50 + (isin(t * 8) * 5 >> 12);
    rs = isin(yaw); rc = icos(yaw); ts = isin(pitch); tc = icos(pitch);
    for (int pass = 0; pass < 2; pass++)
        for (int n = 0; n < 5; n++) {
            int far = 0, hop = 0;
            if (rising) {                                           // each letter falls into place on a beat
                int at = b - n * 512;
                if (at < 0) continue;
                far = (256 - ease(at * 3 / 2)) * 12;
            } else { int at = (b - n * 64) & 1023; hop = at < 256 ? isin(at * 2) * 26 >> 12 : 0; }
            for (int i = 0; i < word[n].count; i++) {
                const Piece *p = &word[n].piece[i];
                GfxPoint f[4], k[4];
                for (int j = 0; j < 4; j++) {
                    int x = ((n * 12 - 29) + p->x[j]) * 12, y = (p->y[j] - 7) * 14 - hop;
                    f[j] = logo_point(x, y, -40, 80, cy, far); k[j] = logo_point(x, y, 44, 80, cy, far);
                }
                if (pass) { gfx_poly_q8(f, 4, 1); continue; }
                for (int j = 0; j < 4; j++) {
                    int m = (j + 1) & 3;
                    GfxPoint side[4] = { f[j], f[m], k[m], k[j] };
                    gfx_poly_q8(side, 4, 2);
                }
            }
        }
    int sweep = (b & 2047) * 260 / 1024 - 40;                       // a shine crosses the letters
    for (int y = 10; y < 92; y++)
        for (int x = clampi(sweep - y / 2, 0, 160), e = clampi(sweep - y / 2 + 7, 0, 160); x < e; x++)
            if (gfx_pixels[y][x] == 1) gfx_pixels[y][x] = 3;
    bars(t, b);
    static const uint8_t chrome[] = { 0x9E, 0x9C, 0x9A, 0x98, 0x96, 0x94, 0x0E, 0x22, 0x24, 0x26, 0x28, 0x1A, 0x1C, 0x1E, 0x1E };
    for (int y = 0; y < PAIRS; y++) {
        row_reg[1][y] = chrome[clampi((2 * y - cy + 28) / 4, 0, 14)];
        row_reg[2][y] = 0x72;
        row_reg[3][y] = 0x0E;
    }
    if (!rising) {
        gfx_text_ex(36, 96, "ACCELERANDO", 3, 2, 2);
        for (int y = 48; y < WATER / 2; y++) row_reg[0][y] = 0;
    }
    // the water shows the rows above the shore upside down, squeezed and moved by the waves
    for (int y = WATER; y < ROWS; y++) {
        int d = y - WATER, from = WATER - 1 - d * 2 + (isin(d * 34 - t * 22) * (d + 6) >> 16);
        int dx = isin(d * 50 + t * 16) * (d + 8) >> 15;
        from = clampi(from, 0, WATER - 1);
        for (int x = 0; x < GFX_W; x++) gfx_pixels[y][x] = (unsigned)(x + dx) < GFX_W ? gfx_pixels[from][x + dx] : 0;
        if (y & 1) continue;
        for (int r = 0; r < 4; r++) {                               // same colors, darker and bluer
            int c = row_reg[r][from / 2], l = c & 15;
            row_reg[r][y / 2] = (uint8_t)(r == 0 ? (l > 4 ? (c & 0xF0) | (l / 3) : 0x80) : (r == 3 ? 0x80 : c & 0xF0) | clampi(l * 5 / 8, 1, 15));
        }
    }
}

// ---------------------------------------------------------------- credits
void credits_draw(int t) {
    static const char *const text[] = {
        "ACCELERANDO", "", "RUNNING LIVE", "ON AN ATARI 800XL", "", "NOT A MOVIE",
        "EVERY FRAME IS", "DRAWN BY A PICO", "IN THE CARTRIDGE", "AND SHOWN BY ANTIC", "", "ANTIC . GTIA . POKEY",
        "STILL DO THE WORK", "", "3 POKEY VOICES", "1 SOFTWARE SYNTH", "15700 SAMPLES A SEC", "", "MADE WITH", "ACCEL SDK", "",
        "NOW MAKE YOURS", "", "", "START TO REPLAY",
    };
    enum { LINES = sizeof text / sizeof *text, PITCH = 26 };
    video = V_FOUR;
    gfx_clear(0);
    dots_sphere(t, 84, 700);
    int top = ROWS - t * 7 / 18;
    if (top < 78 - (LINES - 1) * PITCH) top = 78 - (LINES - 1) * PITCH;   // the last line stays in the middle
    for (int i = 0; i < LINES; i++) {
        int y = top + i * PITCH, x = (GFX_W - gfx_text_width(text[i], 2)) / 2;
        if (y < -12 || y >= ROWS) continue;
        gfx_text_ex(x + 1, y + 2, text[i], 2, 2, 2);
        gfx_text_ex(x, y, text[i], 3, 2, 2);
    }
    for (int y = 0; y < PAIRS; y++) {
        int d = y < 42 ? y : 83 - y, l = clampi(d * 3 / 4, 0, 15), hue = 1 + ((y * 2 + t) >> 4) % 15;
        row_reg[0][y] = 0;
        row_reg[1][y] = (uint8_t)(hue << 4 | clampi(l, 0, 6));
        row_reg[2][y] = 0;
        row_reg[3][y] = (uint8_t)((y & 1 ? 0x90 : 0x00) | l);
    }
}
