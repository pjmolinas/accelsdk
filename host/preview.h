// preview.h - minimal ANTIC/GTIA model that turns a cartridge window into an image
//
// Covers what the ACCEL protocol is normally used for: blank lines, modes 2 (text), D, E and F
// (with GTIA modes 9, 10 and 11), LMS, JVB, table DLIs, DLI code written by the Pico (PG_DLIVEC)
// and players/missiles without DMA. It is an ideal view: it does not model at which cycle of the
// line each register write lands. The emulator does (tools/accel check compares both).
#pragma once
#include <stdint.h>
#include <string.h>
#include "accel.h"
#include "atari_palette.h"

#define PREVIEW_W 160          // color clocks 48-207 (normal playfield)
#define PREVIEW_LINES 232      // scan lines 8-239

// Mode 2 pixels are half a color clock wide. out[] gets the background of those lines, and
// preview_pixel() adds the letters. The Atari's own character set is not in the window: point
// preview_font to its first 1024 bytes ($E000). Without it, text in that set is blank.
static const uint8_t *preview_font;
static struct { uint8_t bits[40], color, on; } pv_text[PREVIEW_LINES];
static inline uint8_t preview_pixel(uint8_t out[PREVIEW_LINES][PREVIEW_W], int line, int x) {   // x: 0-319
    return pv_text[line].on && pv_text[line].bits[x >> 3] >> (7 - (x & 7)) & 1 ? pv_text[line].color : out[line][x >> 1];
}

enum {                         // register file: the first nine follow PG_COLOR order
    R_HPOSP = 9, R_SIZEP = 13, R_GRAFP = 17, R_HPOSM = 21, R_SIZEM = 25, R_GRAFM, R_PRIOR, R_COUNT
};
typedef struct { int line; uint8_t reg, val; } PreviewWrite;
static PreviewWrite pv_write[8192];      // register writes made by DLI code, in order
static int pv_writes;

// Interprets the usual 6502 subset found in generated DLI code. Writes that follow the k-th
// STA WSYNC take effect from line first + k - 1.
static const char *preview_dli_code(const uint8_t *win, uint16_t pc, int first) {
    uint8_t a = 0, x = 0, y = 0, stack[16];
    int sp = 0, k = 0;
    pv_writes = 0;
    for (int steps = 0; steps < 200000; steps++) {
        if (pc < 0xA000 || pc >= 0xBF00) return "DLI code leaves the window";
        const uint8_t *m = win + (pc - 0xA000);
        uint16_t abs = (uint16_t)(m[1] | m[2] << 8);
        switch (m[0]) {
        case 0x48: stack[sp++ & 15] = a; pc++; break;           // PHA
        case 0x68: a = stack[--sp & 15]; pc++; break;           // PLA
        case 0x8A: a = x; pc++; break;                          // TXA
        case 0x98: a = y; pc++; break;                          // TYA
        case 0xAA: x = a; pc++; break;                          // TAX
        case 0xA8: y = a; pc++; break;                          // TAY
        case 0xA9: a = m[1]; pc += 2; break;                    // LDA #
        case 0xA2: x = m[1]; pc += 2; break;                    // LDX #
        case 0xA0: y = m[1]; pc += 2; break;                    // LDY #
        case 0xBD: case 0xBC: {                                 // LDA, LDY absolute,X
            uint16_t at = (uint16_t)(abs + x);
            if (at < 0xA000 || at >= 0xC000) return "DLI code reads outside the window";
            if (m[0] == 0xBD) a = win[at - 0xA000]; else y = win[at - 0xA000];
            pc += 3;
            break;
        }
        case 0xAD:                                              // LDA absolute
            if (abs < 0xA000 || abs >= 0xC000) return "DLI code reads outside the window";
            a = win[abs - 0xA000]; pc += 3; break;
        case 0xCA: x--; pc++; break;                            // DEX
        case 0xD0: pc += 2; if (x) pc = (uint16_t)(pc + (int8_t)m[1]); break;   // BNE (after DEX only)
        case 0x4C: pc = abs; break;                             // JMP
        case 0x40: return sp == 0 ? NULL : "DLI code: unbalanced stack at RTI";
        case 0x8D: case 0x8E: case 0x8C: {                      // STA, STX, STY absolute
            uint8_t v = m[0] == 0x8D ? a : m[0] == 0x8E ? x : y;
            pc += 3;
            if (abs == 0xD40A) { k++; break; }                  // WSYNC
            if (abs >= 0xD200 && abs <= 0xD208) break;          // POKEY: nothing to see
            int r = abs >= 0xD012 && abs <= 0xD01A ? abs - 0xD012 :
                    abs >= 0xD000 && abs <= 0xD003 ? R_HPOSP + (abs - 0xD000) :
                    abs >= 0xD008 && abs <= 0xD00B ? R_SIZEP + (abs - 0xD008) :
                    abs >= 0xD00D && abs <= 0xD010 ? R_GRAFP + (abs - 0xD00D) :
                    abs >= 0xD004 && abs <= 0xD007 ? R_HPOSM + (abs - 0xD004) :
                    abs == 0xD00C ? R_SIZEM : abs == 0xD011 ? R_GRAFM : abs == 0xD01B ? R_PRIOR : -1;
            if (r < 0) return "DLI code writes a register the preview does not know";
            if (pv_writes == 8192) return "DLI code: too many writes";
            pv_write[pv_writes++] = (PreviewWrite){ first + k - 1, (uint8_t)r, v };
            break;
        }
        default: return "DLI code uses an instruction the preview does not know";
        }
    }
    return "DLI code never ends";
}

static void preview_object(uint8_t *line, const uint8_t *front, int hpos, unsigned bits, int count, int size, uint8_t color) {
    int w = (size & 3) == 3 ? 4 : (size & 3) == 1 ? 2 : 1;
    for (int b = 0; b < count; b++)
        if (bits >> (count - 1 - b) & 1)
            for (int c = 0; c < w; c++) {
                int x = hpos - 48 + b * w + c;
                if (x >= 0 && x < PREVIEW_W && !front[x]) line[x] = color;
            }
}

// Fills out[] with Atari color values. Returns NULL, or a message if the window is not valid.
static const char *preview_frame(const uint8_t *win, uint8_t out[PREVIEW_LINES][PREVIEW_W]) {
    const uint8_t *pg = win + WIN_PAGE;
    uint8_t reg[R_COUNT] = { 0 };
    memcpy(reg, pg + PG_COLOR, 9);
    reg[R_PRIOR] = pg[PG_PRIOR];
    int width = (pg[PG_DMACTL] & 3) == 1 ? 128 : (pg[PG_DMACTL] & 3) == 3 ? 192 : 160;
    int left = (160 - width) / 2, fetch = width / 4;
    uint8_t chbase = pg[PG_CHBASE];
    int pc = WIN_DL, line = 0, dli = 0, next = 0;
    uint16_t scan = 0, vector = (uint16_t)(pg[PG_DLIVEC] | pg[PG_DLIVEC + 1] << 8);
    pv_writes = 0;
    memset(pv_text, 0, sizeof pv_text);
    if (!(pg[PG_DMACTL] & 0x20)) return "PG_DMACTL has display list DMA off (use $22)";
#define PV_APPLY() for (; next < pv_writes && pv_write[next].line <= line; next++) reg[pv_write[next].reg] = pv_write[next].val
#define PV_BORDER  (reg[R_PRIOR] >> 6 == 2 ? reg[C_PM0] : reg[R_PRIOR] >> 6 == 3 ? reg[C_BK] & 0xF0 : reg[C_BK])
    while (line < PREVIEW_LINES) {
        if (pc < 0 || pc >= WIN_BIOS) return "the display list leaves the window";
        uint8_t ins = win[pc++];
        int mode = ins & 0x0F, n = 1;
        if (mode == 1) {
            if (ins & 0x40) break;                              // JVB: wait for the VBI
            pc = (win[pc] | win[pc + 1] << 8) - 0xA000;
            PV_APPLY();
            memset(out[line++], PV_BORDER, PREVIEW_W);          // JMP shows one blank line
            continue;
        }
        if (mode == 0) n = (ins >> 4 & 7) + 1;
        else if (mode < 0x0D && mode != 2) return "the preview only draws ANTIC modes 2, D, E and F (use the emulator for the others)";
        else {
            if (mode == 0x0D) n = 2;
            if (mode == 2) n = 8;
            if (mode == 2 && width != 160) return "the preview only draws text in normal width (PG_DMACTL $22)";
            if (ins & 0x40) { scan = (uint16_t)(win[pc] | win[pc + 1] << 8); pc += 2; }
            if (scan < 0xA000 || scan + fetch > 0xC000) return "screen memory outside the window";
            if ((scan & 0x0FFF) + fetch > 0x1000) return "a line crosses a 4 KB boundary (add an LMS there)";
        }
        for (int k = 0; k < n && line < PREVIEW_LINES; k++, line++) {
            PV_APPLY();
            int gtia = reg[R_PRIOR] >> 6;
            uint8_t front[PREVIEW_W] = { 0 };                   // playfield in front of players
            memset(out[line], PV_BORDER, PREVIEW_W);
            if (mode == 0x0F && gtia == 0) return "ANTIC mode F needs a GTIA mode (9, 10 or 11) in PG_PRIOR";
            if (mode == 2) {
                if (gtia) return "text needs PRIOR without a GTIA mode";
                const uint8_t *font = chbase == 0xE0 ? preview_font :
                                      chbase >= 0xA0 && chbase < 0xC0 ? win + ((chbase & 0xFC) - 0xA0) * 256 : NULL;
                memset(out[line], reg[C_PF2], PREVIEW_W);
                pv_text[line].on = 1;
                pv_text[line].color = (uint8_t)((reg[C_PF2] & 0xF0) | (reg[C_PF1] & 0x0F));
                for (int i = 0; i < 40; i++) {
                    uint8_t c = win[scan - 0xA000 + i], bits = font ? font[(c & 127) * 8 + k] : 0;
                    pv_text[line].bits[i] = c & 128 ? (uint8_t)~bits : bits;
                }
            } else if (mode) {
                int gx = left + (gtia == 2);                    // GR.10 sits one color clock to the right
                for (int x = gx < 0 ? 0 : gx; x < left + width && x < PREVIEW_W; x++) {
                    int p = x - gx, b = win[scan - 0xA000 + p / 4], r;
                    if (mode != 0x0F) {
                        int c = b >> (6 - 2 * (p & 3)) & 3;
                        r = c == 0 ? C_BK : C_PF0 + c - 1;
                    } else {
                        int c = p / 2 & 1 ? b & 15 : b >> 4;
                        if (gtia == 1) { out[line][x] = (uint8_t)((reg[C_BK] & 0xF0) | c); continue; }
                        if (gtia == 3) { out[line][x] = (uint8_t)(c ? c << 4 | (reg[C_BK] & 15) : reg[C_BK] & 0xF0); continue; }
                        r = c <= 8 ? c : C_PF0 + (c & 3);
                    }
                    out[line][x] = reg[r];
                    front[x] = (reg[R_PRIOR] & 0x0F) == 8 && (r == C_PF0 || r == C_PF1);
                }
            }
            for (int m = 3; m >= 0; m--)
                preview_object(out[line], front, reg[R_HPOSM + m], reg[R_GRAFM] >> (2 * m) & 3, 2, reg[R_SIZEM] >> (2 * m), reg[m]);
            for (int p = 3; p >= 0; p--)
                preview_object(out[line], front, reg[R_HPOSP + p], reg[R_GRAFP + p], 8, reg[R_SIZEP + p], reg[p]);
            if (reg[R_PRIOR] & 0x20)                            // players 0+1 and 2+3 mix their colors
                for (int p = 2; p >= 0; p -= 2) {
                    uint8_t hit[2][PREVIEW_W] = { { 0 } };
                    for (int q = 0; q < 2; q++)
                        preview_object(hit[q], front, reg[R_HPOSP + p + q], reg[R_GRAFP + p + q], 8, reg[R_SIZEP + p + q], 1);
                    for (int x = 0; x < PREVIEW_W; x++)
                        if (hit[0][x] && hit[1][x]) out[line][x] = reg[p] | reg[p + 1];
                }
        }
        if (mode) scan = (uint16_t)(scan + fetch);
        if (!(ins & 0x80)) continue;
        if (vector >> 8) {
            const char *error = preview_dli_code(win, vector, line);
            if (error) return error;
            next = 0;
        } else if (dli < PG_DLI_MAX) {
            reg[C_BK] = pg[DLI_TAB_BK + dli];
            for (int r = 0; r < 4; r++) {
                reg[C_PF0 + r] = pg[DLI_TAB_PF(r) + dli];
                reg[C_PM0 + r] = pg[DLI_TAB_PM(r) + dli];
            }
            chbase = pg[DLI_TAB_CHBASE + dli];
            dli++;
        }
    }
    for (; line < PREVIEW_LINES; line++) {
        PV_APPLY();
        memset(out[line], PV_BORDER, PREVIEW_W);
    }
#undef PV_APPLY
#undef PV_BORDER
    return NULL;
}
