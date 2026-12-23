// accel_snd.c - see accel_snd.h
#include "accel_snd.h"
#include <string.h>

static uint8_t reg[9];                         // AUDF1, AUDC1 ... AUDF4, AUDC4, AUDCTL
static struct { SndFx fx; uint8_t left; } play[4];

// AUDF for each semitone with the 64 kHz clock: 63920 / (2 * f) - 1
static const uint8_t note_audf[] = {
    243, 230, 217, 204, 193, 182, 172, 162, 153, 144, 136, 128,
    121, 114, 108, 102,  96,  91,  85,  81,  76,  72,  68,  64,
     60,  57,  53,  50,  47,  45,  42,  40,  37,  35,  33,  31,
     30,  28,  26,  25,  23,  22,  21,  19,  18,  17,  16,  15,
};

static void write_channel(int c) {
    int left = play[c].left, total = play[c].fx.frames;
    int vol = left ? (play[c].fx.volume * left + total - 1) / total : 0;
    reg[2 * c] = play[c].fx.pitch;
    reg[2 * c + 1] = (uint8_t)(play[c].fx.shape | (vol > 15 ? 15 : vol));
}
void snd_fx(int c, const SndFx *fx) {
    c &= 3;
    play[c].fx = *fx;
    play[c].left = fx->frames;
    write_channel(c);
}
void snd_note(int c, int note, int volume, int frames) {
    if (note < NOTE_C3) note = NOTE_C3;
    if (note > NOTE_B6) note = NOTE_B6;
    SndFx fx = { note_audf[note - NOTE_C3], SND_PURE, (uint8_t)volume, 0,
                 (uint8_t)(frames > 255 ? 255 : frames) };
    snd_fx(c, &fx);
}
void snd_set(int c, uint8_t audf, uint8_t audc) {
    c &= 3;
    play[c].left = 0;
    reg[2 * c] = audf;
    reg[2 * c + 1] = audc;
}
void snd_ctl(uint8_t audctl) { reg[8] = audctl; }
void snd_stop(void) {
    memset(reg, 0, sizeof reg);
    memset(play, 0, sizeof play);
}
int snd_busy(int c) { return play[c & 3].left != 0; }
void snd_tick(void) {
    for (int c = 0; c < 4; c++) {
        if (!play[c].left) continue;
        play[c].left--;
        int p = play[c].fx.pitch + play[c].fx.slide;
        play[c].fx.pitch = (uint8_t)(p < 0 ? 0 : p > 255 ? 255 : p);
        write_channel(c);
    }
}
void snd_present(uint8_t *win) { memcpy(win + WIN_PAGE + PG_AUDIO, reg, 9); }
