// accel_snd.c - see accel_snd.h
#include "accel_snd.h"
#include <string.h>
#include "accel_gfx.h"

static uint8_t reg[9];                         // AUDF1, AUDC1 ... AUDF4, AUDC4, AUDCTL
static struct { SndFx fx; uint8_t left, priority; } play[4];

// AUDF for each semitone with the 64 kHz clock: 63920 / (2 * f) - 1
static const uint8_t note_audf[] = {
    243, 230, 217, 204, 193, 182, 172, 162, 153, 144, 136, 128,
    121, 114, 108, 102,  96,  91,  85,  81,  76,  72,  68,  64,
     60,  57,  53,  50,  47,  45,  42,  40,  37,  35,  33,  31,
     30,  28,  26,  25,  23,  22,  21,  19,  18,  17,  16,  15,
};

// With distortion $C0 a note sounds 15 times lower than AUDF tells: 63920 / (15 * f) - 1. The
// waveform is lost if AUDF + 1 is a multiple of 3 or 5, so the nearest value that is not.
static const uint8_t bass_audf[] = {
    130, 121, 115, 108, 102,  97,  91,  85,  81,  76,  72,  67,
     63,  60,  57,  55,  51,  48,  45,  42,  40,  37,  36,  33,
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
    play[c].priority = 0;
    write_channel(c);
}
int snd_play(int c, const SndFx *fx, int priority) {
    c &= 3;
    if (play[c].left && play[c].priority > priority) return 0;
    snd_fx(c, fx);
    play[c].priority = (uint8_t)priority;
    return 1;
}
void snd_bass(int c, int note, int volume, int frames) {
    if (note < NOTE_C1) note = NOTE_C1;
    if (note > NOTE_B2) note = NOTE_B2;
    SndFx fx = { bass_audf[note - NOTE_C1], SND_BUZZ, (uint8_t)volume, 0,
                 (uint8_t)(frames > 255 ? 255 : frames) };
    snd_fx(c, &fx);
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

// ---------------------------------------------------------------- sampled sound
// A frame lasts 262 lines: 131 samples. The first 16 fall in the vertical blank and the lines
// above the DLI, where nobody can write them: AUDC4 stays at the value in the frame page.
#define PER_FRAME 131
#define BLANK     (PER_FRAME - GFX_SAMPLES)
static struct { SndSample s; int at, volume; } voice[4];
static uint8_t sampling;

void snd_samples(int on) {
    sampling = on != 0;
    memset(voice, 0, sizeof voice);
    snd_set(3, 0, 0);
    gfx_samples(on);
}
void snd_sample(int v, const SndSample *s, int volume) {
    v &= 3;
    voice[v].s = *s;
    voice[v].at = 0;
    voice[v].volume = volume < 0 ? 0 : volume > 16 ? 16 : volume;
}
int snd_sample_busy(int v) { return voice[v & 3].at < voice[v & 3].s.length; }
ACCEL_SMALL static void mix_samples(uint8_t *out) {
    static int carry;                          // rounding error, goes to the next sample
    for (int i = 0; i < PER_FRAME; i++) {
        int sum = 0, on = 0;
        for (int v = 0; v < 4; v++) {
            int at = voice[v].at;
            if (at >= voice[v].s.length) continue;
            int b = voice[v].s.data[at >> 1];
            sum += ((at & 1 ? b >> 4 : b & 15) - 8) * voice[v].volume;
            voice[v].at = at + 1;
            on = 1;
        }
        if (!on) carry = 0;
        int want = 128 + (sum < -128 ? -128 : sum > 119 ? 119 : sum) + carry, level = (want + 8) >> 4;
        level = level < 0 ? 0 : level > 15 ? 15 : level;
        carry = want - level * 16;
        out[i] = (uint8_t)(0x10 | level);      // $10: volume only
    }
}

void snd_present(uint8_t *win) {
    memcpy(win + WIN_PAGE + PG_AUDIO, reg, 9);
    if (!sampling) return;
    uint8_t out[PER_FRAME];
    mix_samples(out);
    win[WIN_PAGE + PG_AUDIO + 7] = out[BLANK / 2];
    gfx_put_samples(win, out + BLANK);
}
