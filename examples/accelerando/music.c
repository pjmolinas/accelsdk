// music.c - the song: three POKEY voices plus a small synthesizer that runs on the Pico
//
// Bass (two sawtooth oscillators and a resonant filter) and drums are mixed into 4 bit samples,
// one per scan line (15.7 kHz). The DLI program writes them to AUDC4 in "volume only" mode.
// The key is chosen so that B1 is exactly the frame rate: the short gap without samples in
// every vertical blank then falls on a harmonic of the bass instead of sounding like a hum.
#include <math.h>
#include "demo.h"

Clock now;
uint8_t music_samples[LINE_SAMPLES], music_pokey[9];

// ---------------------------------------------------------------- score
// Two characters per 1/16: note and octave (capital letter = sharp), ".." holds, "--" stops.
static const char *const theme_a[8] = {
    "F5..........d5..e5..F5......b4..", "........d5..e5......d5..C5..b4..",
    "a4..........F4..a4..d5......F5..", "e5..........C5..........--......",
    "F5..........d5..e5..F5......a5..", "b5..........a5..g5......F5..e5..",
    "g5......F5..e5......d5..e5......", "F5..............C5......A4......",
};
static const char *const theme_b[8] = {
    "b5....a5....F5..e5..F5..a5..F5..", "g5....F5....d5..e5..d5..b4..d5..",
    "F5....e5....d5..a4..d5..e5..F5..", "e5......C5..e5..a5......e5......",
    "b5....a5....F5..e5..F5..a5..b5..", "d6....b5....g5..b5..a5..g5..F5..",
    "g5....e5....g5..b5..g5..e5..g5..", "F5....A4....C5..F5..e5..C5..A4..",
};
static const char *const theme_c[8] = {
    "b4..............F5..............", "e5......d5..............b4......",
    "a4..............d5......e5......", "C5..............................",
    "b4..............F5..............", "g5......F5......e5......d5......",
    "e5..............g5..............", "F5..............A4......C5......",
};
static const char *const *const themes[] = { 0, theme_a, theme_b, theme_c };

// chords: bass note (semitones from B1) and three tones (semitones from B3)
enum { BM, G, D, A, EM, FS };
static const int8_t chord_root[] = { 0, -4, 3, -2, 5, -5 };
static const int8_t chord_tone[][3] = { { 0, 3, 7 }, { 0, 3, 8 }, { -2, 3, 7 }, { -2, 2, 5 }, { 0, 5, 8 }, { -1, 2, 7 } };
static const uint8_t song_chords[2][8] = { { BM, G, D, A, BM, G, EM, FS }, { BM, BM, G, A, BM, BM, G, FS } };

// kick, snare, hats: one character per 1/16 ('o' = open hat, lower case = softer)
static const char *const drums[][3] = {
    { "................", "................", "................" },
    { "K.......K.......", "................", "h...h...h...h..." },
    { "K.....K...K.....", "....S.......S...", "h.h.h.h.h.h.h.o." },
    { "K...K...K...K...", "....S.......S...", "..o...o...o...oh" },
    { "K..K..K...K..K..", "....S..s.s..S...", "hhohhhohhhohhhoh" },
    { "K...K...K...K.K.", "....S.......S..s", "hhohhhohhhohhhoh" },
};
static const char fill[3][17] = { "K...K...K.K.K.K.", "....S.s.SsS.SSSS", "h.h.h.h.o...o..." };

// bass: semitones above the chord root as a letter ('a' = 0, 'm' = octave), '.' rest, '-' hold.
// A capital letter opens the filter.
static const char *const bass_line[] = {
    "................", "a---------------", "a-.a-.a-m-.a..m.", "..a...a...a...a.",
    "a.Ma.aMa.aMa.kMa", "aamaaamaakmaaHma",
};

typedef struct { uint8_t bars, bpm, bpm_end, drums, bass, arp, lead, wide, chords; } Part;
// arp: 1 = chord shimmer, 2 = plucked 1/16, 3 = soft pad. wide = lead with 16 bit pitch
// (exact and with smooth vibrato, uses two channels); otherwise the second channel is an echo.
static const Part parts[P_COUNT] = {
    [P_BOOT]    = {  4, 120, 120, 0, 0, 0, 0, 0, 0 },
    [P_RISE]    = {  4, 100, 104, 1, 1, 2, 0, 0, 0 },
    [P_TITLE]   = {  8, 104, 112, 2, 2, 3, 1, 1, 0 },
    [P_TUNNEL]  = {  8, 116, 116, 3, 4, 2, 0, 0, 1 },
    [P_VOXEL]   = {  8, 118, 120, 2, 2, 1, 1, 1, 0 },
    [P_KNOT]    = {  8, 124, 124, 3, 3, 2, 2, 0, 0 },
    [P_DOTS]    = {  8, 124, 126, 1, 1, 3, 3, 1, 0 },
    [P_RAY]     = {  8, 128, 130, 3, 5, 1, 1, 0, 0 },
    [P_CITY]    = {  8, 134, 136, 4, 2, 2, 2, 0, 0 },
    [P_JULIA]   = {  8, 140, 144, 5, 4, 1, 3, 0, 0 },
    [P_FINALE]  = {  8, 150, 160, 5, 5, 2, 2, 0, 0 },
    [P_CREDITS] = { 16, 104,  92, 2, 2, 3, 1, 1, 0 },
};

// ---------------------------------------------------------------- pitch
#define TONIC 59.9227f                                             // B1 = note 0
static uint32_t osc_step[12];                                       // B1..A#2
static uint16_t note_hz4[60];                                       // 4 x frequency, from B1

static int parse_note(const char *p) {                              // semitones from B1
    static const char names[] = "cCdDefFgGaAb";
    return (int)(strchr(names, p[0]) - names) + 12 * (p[1] - '0') - 23;
}
static int audf8(int note, int bend) {                              // bend: 1/1024 of the pitch
    int hz4 = note_hz4[clampi(note, 0, 59)];
    hz4 += hz4 * bend / 1024;
    return clampi((63920 * 2 + hz4 / 2) / hz4 - 1, 0, 255);
}
static int audf16(int note, int bend) {
    int hz4 = note_hz4[clampi(note, 0, 59)];
    hz4 += hz4 * bend / 1024;
    return 1789773 * 2 / hz4 - 7;
}

// ---------------------------------------------------------------- drum sounds
#define KICK_LEN  3400
#define SNARE_LEN 2800
static int8_t kick_wave[KICK_LEN], snare_wave[SNARE_LEN];
static uint32_t noise_state = 0xACCE1;
static inline int noise(void) {                                     // -128..127
    noise_state ^= noise_state << 13; noise_state ^= noise_state >> 17; noise_state ^= noise_state << 5;
    return (int8_t)noise_state;
}
ACCEL_FLASH_CODE void music_init(void) {
    for (int i = 0; i < 12; i++) osc_step[i] = (uint32_t)(4294967296.0f / LINE_SAMPLES * powf(2, i / 12.0f));
    for (int i = 0; i < 60; i++) note_hz4[i] = (uint16_t)(4 * TONIC * powf(2, i / 12.0f) + 0.5f);
    float phase = 0, env = 1, pitch = 1, low = 0;
    for (int i = 0; i < KICK_LEN; i++) {
        phase += (46 + 190 * pitch) / 15700;
        pitch *= 0.9965f;
        env *= 0.99915f;
        float click = i < 40 ? noise() / 400.0f : 0;
        float tail = i > KICK_LEN - 400 ? (KICK_LEN - i) / 400.0f : 1;
        kick_wave[i] = (int8_t)clampi((int)(150 * (sinf(phase * 6.2832f) * env + click) * tail), -127, 127);
    }
    phase = 0; env = 1; pitch = 1;
    for (int i = 0; i < SNARE_LEN; i++) {
        phase += (175 + 120 * pitch) / 15700;
        pitch *= 0.992f;
        env *= 0.9983f;
        low += (noise() / 128.0f - low) * 0.75f;
        float tail = i > SNARE_LEN - 300 ? (SNARE_LEN - i) / 300.0f : 1;
        snare_wave[i] = (int8_t)clampi((int)(127 * (low * env + sinf(phase * 6.2832f) * env * env * 0.7f) * tail), -127, 127);
    }
    music_go(0);
}

// ---------------------------------------------------------------- synthesizer
static uint32_t pos;                                                // 1/16 notes in 1/65536, inside the part
static int kick_at, snare_at, kick_vol, snare_vol;                  // sample to play; past the end = silent
static int hat, hat_decay, crash, riser;
static uint32_t osc1, osc2, osc_inc;
static int bass_env, bass_cut, bass_on, band, lowpass;

typedef struct { int at; int kick, snare, hat, open, bass, accent, crash, hold; } Event;   // starts inside this frame

static void apply(const Event *e) {
    if (e->kick) { kick_at = 0; kick_vol = e->kick; }
    if (e->snare) { snare_at = 0; snare_vol = e->snare; }
    if (e->hat) { hat = e->hat; hat_decay = e->open ? 11 : 8; }
    if (e->crash) crash = 1000 << 8;
    if (e->bass > -100) {
        int n = e->bass + 24;
        osc_inc = n >= 24 ? osc_step[n % 12] << (n / 12 - 2) : osc_step[n % 12] >> (2 - n / 12);
        bass_env = 4096;
        bass_cut = e->accent ? 3600 : 2000;
        bass_on = 1;
    } else if (!e->hold) bass_on = 0;
}
static void synth(const Event *e) {
    int f = 0, last_noise = 0;
    for (int i = 0; i < LINE_SAMPLES; i++) {
        if (i == e->at) apply(e);
        if ((i & 15) == 0) {                                        // slow controls
            f = 260 + bass_cut * 5 / 8;                             // filter cutoff, 4096 = unstable
            bass_cut -= bass_cut >> 6;
            if (!bass_on) bass_env -= bass_env >> 3; else bass_env -= bass_env >> 9;
        }
        osc1 += osc_inc;
        osc2 += osc_inc + (osc_inc >> 7);
        int saw = ((int32_t)osc1 >> 21) + ((int32_t)osc2 >> 21);    // +-2048
        int high = saw - lowpass - (band * 1300 >> 12);
        band = clampi(band + (high * f >> 12), -8000, 8000);
        lowpass = clampi(lowpass + (band * f >> 12), -8000, 8000);
        int mix = (lowpass * bass_env >> 12) * 5 >> 3;
        if (kick_at < KICK_LEN) {
            int left = KICK_LEN - kick_at;                          // the kick pushes the bass down
            mix = mix * (4096 - clampi(left * 2 - 3400, 0, 3000)) >> 12;
            mix += kick_wave[kick_at++] * kick_vol >> 4;
        }
        if (snare_at < SNARE_LEN) mix += snare_wave[snare_at++] * snare_vol >> 4;
        int n = noise(), bright = n - last_noise;
        last_noise = n;
        mix += bright * (hat >> 4) >> 8;
        hat -= (hat >> hat_decay) + 1;
        if (hat < 0) hat = 0;
        if (crash > 0) { mix += (n + bright) * (crash >> 8) >> 8; crash -= (crash >> 12) + 4; }
        if (riser) mix += n * riser >> 8;
        music_samples[i] = (uint8_t)(0x10 | clampi((mix + 2048 + 128) >> 8, 0, 15));
    }
}

// ---------------------------------------------------------------- POKEY voices
static int lead_note, lead_age, lead_off, echo_ring[8], ring_at, echo_note, echo_age;
static int arp_note, arp_age, chord;

static void step_events(const Part *p, Event *e) {
    int s = now.step & 15, bar = now.step >> 4, last = bar == p->bars - 1;
    if (now.part == P_BOOT) return;
    chord = song_chords[p->chords][bar & 7];
    const char *const *d = drums[p->drums];
    int filling = last && now.part != P_CREDITS;
    char k = filling ? fill[0][s] : d[0][s], sn = filling ? fill[1][s] : d[1][s], h = filling ? fill[2][s] : d[2][s];
    if (now.part == P_CREDITS && bar >= 12) k = sn = h = '.';
    if (k == 'K') { e->kick = 210; now.kick = 255; }
    if (sn != '.') { e->snare = sn == 'S' ? 165 : 80; if (sn == 'S') now.snare = 255; }
    if (h != '.') { e->hat = h == 'o' ? 12000 : 8000; e->open = h == 'o'; }
    if (now.step == 0) e->crash = 1;
    if (now.part == P_CREDITS && bar == 15) { e->hold = 1; if (s == 0) e->bass = 0; return; }
    char b = bass_line[p->bass][s];
    e->hold = b == '-';
    if (b != '.' && b != '-') {
        e->accent = b < 'a';
        e->bass = chord_root[chord] + (b | 32) - 'a';
    }
    // lead
    int was = 0;
    if (p->lead) {
        const char *n = themes[p->lead][bar & 7] + 2 * s;
        if (n[0] == '-') lead_off = 1;
        else if (n[0] != '.') { lead_note = parse_note(n); lead_age = 0; lead_off = 0; was = lead_note; }
    } else lead_off = 1;
    ring_at = (ring_at + 1) & 7;
    echo_ring[ring_at] = was;
    int old = echo_ring[(ring_at - 3) & 7];
    if (old) { echo_note = old; echo_age = 0; }
    // arpeggio
    if (p->arp == 2) {
        static const uint8_t order[16] = { 0, 1, 2, 3, 4, 3, 2, 1, 0, 2, 4, 5, 4, 2, 1, 2 };
        int o = order[s];
        arp_note = 24 + chord_tone[chord][o % 3] + 12 * (o / 3);
        arp_age = 0;
    } else if (p->arp == 1 && (0xB6DB >> (15 - s) & 1)) arp_age = 0;
    else if (p->arp == 3 && s == 0) arp_age = 0;
}

static void voices(const Part *p) {
    uint8_t *r = music_pokey;
    memset(r, 0, 9);
    // lead: short attack, then a held level with vibrato
    int vol = lead_age < 2 ? 9 : lead_age < 6 ? 8 : lead_age < 40 ? 7 : lead_age < 90 ? 6 : 5;
    if (lead_off) vol = 0;
    int vib = lead_age > 14 ? isin(lead_age * 100) * (lead_age > 40 ? 7 : 4) >> 12 : 0;
    if (p->wide) {
        int n = audf16(lead_note, vib);
        r[0] = (uint8_t)n; r[2] = (uint8_t)(n >> 8); r[3] = (uint8_t)(0xA0 | vol);
        r[8] = 0x50;                                                // channels 1+2 joined, 1.79 MHz
    } else {
        r[0] = (uint8_t)audf8(lead_note, lead_note < 40 ? vib * 2 : 0);
        r[1] = (uint8_t)(0xA0 | vol);
        int ev = echo_age < 4 ? 4 : echo_age < 12 ? 3 : echo_age < 24 ? 2 : echo_age < 36 ? 1 : 0;
        if (p->lead && echo_note) { r[2] = (uint8_t)audf8(echo_note, 0); r[3] = (uint8_t)(0xA0 | ev); }
        else if (!p->lead && p->arp == 2) {                         // no lead: the arpeggio gets a fifth voice
            r[2] = (uint8_t)audf8(arp_note + 12, 0);
            r[3] = (uint8_t)(0xA0 | clampi(4 - arp_age, 0, 4));
        }
    }
    int note = arp_note, av = 0;
    if (p->arp == 2) av = clampi(6 - arp_age / 2, 1, 6);
    if (p->arp == 1) { note = 24 + chord_tone[chord][now.frame / 2 % 3] + 12; av = clampi(5 - arp_age / 3, 1, 5); }
    if (p->arp == 3) { note = 24 + chord_tone[chord][now.frame / 3 % 3]; av = 3; }
    if (p->arp) { r[4] = (uint8_t)audf8(note, 0); r[5] = (uint8_t)(0xA0 | av); }
    if (now.part == P_CREDITS && now.beat > 60 * 256)               // the last chord dies away
        for (int c = 0; c < 3; c++) {
            int v = clampi((r[2 * c + 1] & 15) * (64 * 256 - now.beat) / 1024, 0, 15);
            r[2 * c + 1] = (uint8_t)(0xA0 | v);
        }
    lead_age++; echo_age++; arp_age++;
}

// The boot scene has no music, only the click of the keys and the picture tube
void boot_sound(int t, uint8_t *r, uint8_t *samples);

void music_go(int part) {
    memset(&now, 0, sizeof now);
    now.part = part;
    now.beats = parts[part].bars * 4;
    now.step = -1;
    pos = 0xFFFF0000u;                                              // the first tick starts step 0
    kick_at = KICK_LEN; snare_at = SNARE_LEN;
    lead_off = 1; lead_age = echo_age = arp_age = 99;
    echo_note = 0;
    bass_on = 0;
    riser = 0;
    memset(echo_ring, 0, sizeof echo_ring);
}

void music_tick(void) {
    const Part *p = &parts[now.part];
    int steps = p->bars * 16;
    Event e = { .at = -1, .bass = -100 };
    now.kick = now.kick * 225 >> 8;
    now.snare = now.snare * 215 >> 8;
    now.frame++;
    int first = now.step < 0;
    // speed: 1/16 notes per frame in 1/65536 = bpm * 4 / 60 / 59.92 * 65536
    int bpm16 = p->bpm * 16 + (first ? 0 : (p->bpm_end - p->bpm) * 16 * now.step / steps);
    uint32_t inc = (uint32_t)bpm16 * 4557 / 1000;               // 65536 * 4 / 3595.4 / 16 = 4.557
    inc = first ? 0x10000 : inc;
    uint32_t before = pos;
    pos += inc;
    if (first) { pos = 0; now.frame = 0; }
    if (first || pos >> 16 != before >> 16) {
        e.at = first ? 0 : (int)(((0x10000 - (before & 0xFFFF)) * LINE_SAMPLES) / inc);
        if (e.at >= LINE_SAMPLES) e.at = LINE_SAMPLES - 1;
        now.step = (int)(pos >> 16);
        if (now.step >= steps) {
            now.part = now.part + 1 < P_COUNT ? now.part + 1 : P_RISE;
            p = &parts[now.part];
            pos &= 0xFFFF;
            now.step = now.frame = 0;
            now.beats = p->bars * 4;
            riser = 0;
        }
        step_events(p, &e);
    }
    now.beat = (int)(pos >> 10);
    int left = p->bars * 16 * 64 - now.beat;                        // noise that grows in the last half bar
    riser = now.part != P_BOOT && now.part != P_CREDITS && left < 512 ? (512 - left) * 5 / 4 : 0;
    synth(&e);
    if (now.part == P_BOOT) { memset(music_pokey, 0, 9); boot_sound(now.frame, music_pokey, music_samples); }
    else voices(p);
    music_pokey[6] = 0;
    music_pokey[7] = music_samples[242];                            // written by the VBI, around line 249
}
