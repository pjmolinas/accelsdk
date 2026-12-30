// accel_snd.h - POKEY sound: notes, effects and direct register access
//
// There are 4 channels (0-3). The BIOS copies the registers once per frame.
//
//   static const SndFx jump = { .pitch = 120, .shape = SND_PURE, .volume = 10,
//                               .slide = -4, .frames = 15 };
//   snd_fx(0, &jump);
//   ...
//   snd_tick();              // once per 1/60 s step
//   ...
//   gfx_present(win);
//   snd_present(win);        // after gfx_present()
#pragma once
#include <stdint.h>
#include "accel.h"

enum {                         // POKEY distortion (high bits of AUDC)
    SND_NOISE = 0x80,          // explosions, wind
    SND_BUZZ  = 0xC0,          // engines
    SND_PURE  = 0xA0,          // notes
};

typedef struct {
    uint8_t pitch;             // AUDF at the start: lower is higher pitched
    uint8_t shape;             // SND_*
    uint8_t volume;            // 0-15 at the start; fades out evenly to silence
    int8_t  slide;             // added to the pitch on every tick
    uint8_t frames;            // length in ticks (60 per second)
} SndFx;

enum {                         // semitones; NOTE_A4 = 440 Hz. S = sharp.
    NOTE_C1 = 24, NOTE_CS1, NOTE_D1, NOTE_DS1, NOTE_E1, NOTE_F1, NOTE_FS1, NOTE_G1, NOTE_GS1, NOTE_A1, NOTE_AS1, NOTE_B1,   // snd_bass only
    NOTE_C2 = 36, NOTE_CS2, NOTE_D2, NOTE_DS2, NOTE_E2, NOTE_F2, NOTE_FS2, NOTE_G2, NOTE_GS2, NOTE_A2, NOTE_AS2, NOTE_B2,
    NOTE_C3 = 48, NOTE_CS3, NOTE_D3, NOTE_DS3, NOTE_E3, NOTE_F3, NOTE_FS3, NOTE_G3, NOTE_GS3, NOTE_A3, NOTE_AS3, NOTE_B3,
    NOTE_C4 = 60, NOTE_CS4, NOTE_D4, NOTE_DS4, NOTE_E4, NOTE_F4, NOTE_FS4, NOTE_G4, NOTE_GS4, NOTE_A4, NOTE_AS4, NOTE_B4,
    NOTE_C5 = 72, NOTE_CS5, NOTE_D5, NOTE_DS5, NOTE_E5, NOTE_F5, NOTE_FS5, NOTE_G5, NOTE_GS5, NOTE_A5, NOTE_AS5, NOTE_B5,
    NOTE_C6 = 84, NOTE_CS6, NOTE_D6, NOTE_DS6, NOTE_E6, NOTE_F6, NOTE_FS6, NOTE_G6, NOTE_GS6, NOTE_A6, NOTE_AS6, NOTE_B6
};

void snd_fx(int channel, const SndFx *fx);                        // replaces what was playing
// Same, but an effect with a higher priority that is still playing is not interrupted. Returns
// 1 if it plays. snd_fx, snd_note and snd_bass always play and have priority 0.
int  snd_play(int channel, const SndFx *fx, int priority);        // 0-255
void snd_note(int channel, int note, int volume, int frames);     // pure tone, NOTE_C3 to NOTE_B6
void snd_bass(int channel, int note, int volume, int frames);     // buzzing tone, NOTE_C1 to NOTE_B2
void snd_set(int channel, uint8_t audf, uint8_t audc);            // raw registers until changed
void snd_ctl(uint8_t audctl);                                     // raw AUDCTL
void snd_stop(void);                                              // silences everything
int  snd_busy(int channel);                                       // an effect or note is playing
void snd_tick(void);                                              // advances effects and notes
void snd_present(uint8_t *win);                                   // writes the registers to the frame

// ---------------------------------------------------------------- sampled sound
// Recorded sounds on channel 3, up to 4 at once, 4 bits at 7850 Hz. "tools/accel sound" turns
// .wav files into SndSample. A 6502 routine in the frame plays them, one value every two lines,
// so color splits (gfx_split) are not shown while this is on. Requires gfx_present().
typedef struct { const uint8_t *data; int length; } SndSample;   // two values per byte, low half first
void snd_samples(int on);                                        // takes channel 3 until turned off
void snd_sample(int voice, const SndSample *s, int volume);      // voice 0-3, volume 0-16
int  snd_sample_busy(int voice);
