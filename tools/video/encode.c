// encode.c - converts a movie to the format of examples/video. Run it with "tools/accel video"
//
//   usage: encode <pictures> <sound> <clip.c> [notes]
// pictures: raw 8-bit gray, 144x184, 30 per second.  sound: raw 16-bit stereo at 22050 Hz.
// notes: the music, from midi.py. Without it, the notes are guessed from the sound.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------- range coder
static uint8_t *out;
static size_t out_len, out_cap;
static uint64_t low;
static uint32_t range = 0xFFFFFFFF;
static uint8_t cache;
static uint64_t pending;                       // bytes that a carry could still change
static int started;

static void put(uint8_t b) {
    if (out_len == out_cap) out = realloc(out, out_cap = out_cap ? out_cap * 2 : 1 << 16);
    out[out_len++] = b;
}
static void shift_low(void) {
    if (low < 0xFF000000u || low >> 32) {
        uint8_t carry = (uint8_t)(low >> 32);
        if (started) put((uint8_t)(cache + carry));
        for (; pending; pending--) put((uint8_t)(0xFF + carry));
        cache = (uint8_t)(low >> 24);
        started = 1;
    } else pending++;
    low = (low & 0x00FFFFFF) << 8;
}
static int write_bit(uint16_t *p, int bit) {
    uint32_t bound = (range >> 12) * *p;
    if (bit) {
        range = bound;
        *p = (uint16_t)(*p + ((4096 - *p) >> 5));
    } else {
        low += bound;
        range -= bound;
        *p = (uint16_t)(*p - (*p >> 5));
    }
    while (range < 1u << 24) { range <<= 8; shift_low(); }
    return bit;
}
#define CODE_BIT(p, bit) write_bit(p, (bit) != 0)

static int vid_same(const uint8_t *a, const uint8_t *b);
static int vid_flat(const uint8_t *a);
#include "../../examples/video/video.h"

static int vid_same(const uint8_t *a, const uint8_t *b) {
    for (int y = 0; y < 8; y++)
        if (memcmp(a + y * VID_STRIDE, b + y * VID_STRIDE, 8)) return 0;
    return 1;
}
static int vid_flat(const uint8_t *a) {
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            if (a[y * VID_STRIDE + x] != a[0]) return 0;
    return 1;
}

// ---------------------------------------------------------------- picture: 256 -> 4 grays
static int black, white = 255;
static void find_levels(const uint8_t *v, size_t n) {
    size_t h[256] = { 0 }, sum = 0;
    for (size_t i = 0; i < n; i++) h[v[i]]++;
    for (black = 0; black < 64 && (sum += h[black]) < n / 50; black++) ;
    sum = 0;
    for (white = 255; white > 160 && (sum += h[white]) < n / 50; white--) ;
}
// A pixel only changes when it is clearly closer to another gray: this hides the noise that
// video compression leaves, which would take a lot of space.
static void to_grays(const uint8_t *src, uint8_t *want) {
    for (int y = 0; y < VID_H; y++)
        for (int x = 0; x < VID_W; x++) {
            double v = (src[y * VID_W + x] - black) * 3.0 / (white - black);
            uint8_t *w = &want[y * VID_STRIDE + VID_X + x];
            if (fabs(v - *w) > 0.68) *w = (uint8_t)(v < 0.5 ? 0 : v < 1.5 ? 1 : v < 2.5 ? 2 : 3);
        }
}

// ---------------------------------------------------------------- sound: audio -> POKEY
// Channels 1+2 joined: bass, 16-bit pitch.  3: melody.  4: drums, or a second voice.
#define RATE 22050
#define TICK (RATE / 59.94)
#define N 4096
#define LOW_NOTE 28                            // MIDI numbers
#define NOTES 68
typedef struct { float level[NOTES]; } Spectrum;   // per note: strength of it with its harmonics

static void fft(double *re, double *im) {
    for (int i = 1, j = 0; i < N; i++) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j |= bit;
        if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= N; len <<= 1) {
        double a = -2 * M_PI / len;
        for (int k = 0; k < len / 2; k++) {
            double c = cos(a * k), s = sin(a * k);
            for (int i = k; i < N; i += len) {
                int j = i + len / 2;
                double r = re[j] * c - im[j] * s, m = re[j] * s + im[j] * c;
                re[j] = re[i] - r; im[j] = im[i] - m;
                re[i] += r; im[i] += m;
            }
        }
    }
}
static double note_hz(int n) { return 440 * pow(2, (n + LOW_NOTE - 69) / 12.0); }

// Magnitudes around sample 'center'. 'middle' (may be NULL) only keeps what sounds the same on
// both sides, which is where voices and melodies usually are.
static void spectrum(const int16_t *s, long n, double center, int window, double *mag, double *middle) {
    static double re[N], im[N];
    memset(re, 0, sizeof re);
    memset(im, 0, sizeof im);
    for (int i = 0; i < window; i++) {
        long at = (long)center - window / 2 + i;
        if (at < 0 || at >= n) continue;
        double w = (0.5 - 0.5 * cos(2 * M_PI * (i + 0.5) / window)) * 2 / window / 32768;
        re[i] = (s[2 * at] + s[2 * at + 1]) * w;               // both sides in a single transform
        im[i] = (s[2 * at] - s[2 * at + 1]) * w;
    }
    fft(re, im);
    for (int i = 0; i < N / 2; i++) {
        int j = (N - i) % N;
        mag[i] = hypot(re[i] + re[j], im[i] - im[j]) / 2;
        if (middle) middle[i] = fmax(0, mag[i] - 2 * hypot(im[i] + im[j], re[j] - re[i]) / 2);
    }
}
// Highest value within a third of a semitone of 'hz'
static double peak(const double *mag, double hz) {
    double at = hz * N / RATE, r = at * 0.02 + 0.5, best = 0;
    for (int b = (int)ceil(at - r); b <= at + r && b < N / 2; b++)
        if (mag[b] > best) best = mag[b];
    return best;
}
static void note_levels(const double *mag, Spectrum *o) {
    for (int n = 0; n < NOTES; n++) {
        double sum = 0, weight = 1;
        for (int h = 1; h <= 6; h++, weight *= 0.9) sum += weight * sqrt(peak(mag, note_hz(n) * h));
        // a note must have its own fundamental, or its octave below would win
        o->level[n] = (float)(sum * pow(peak(mag, note_hz(n)), 0.1));
    }
}

// The steadiest sequence of notes in [lo, hi] that follows the strong ones (Viterbi).
// -1 = silence. 'taken' (may be NULL) are the notes of another voice to avoid.
static void follow(const Spectrum *sp, long ticks, int lo, int hi, double jump, const int *taken, int *note) {
    int count = hi - lo + 2;                   // the last state is silence
    double *cost = calloc((size_t)count, sizeof *cost), *next = malloc((size_t)count * sizeof *next);
    uint8_t *from = malloc((size_t)(ticks * count));
    double all = 1e-9;
    for (long t = 0; t < ticks; t++) {
        double top = 0;
        for (int n = lo; n <= hi; n++) if (sp[t].level[n] > top) top = sp[t].level[n];
        all += top;
    }
    double quiet = all / (double)ticks * 0.25;
    for (long t = 0; t < ticks; t++) {
        int best = 0;
        double top = 1e-9;
        for (int i = 1; i < count; i++) if (cost[i] > cost[best]) best = i;
        for (int n = lo; n <= hi; n++) if (sp[t].level[n] > top) top = sp[t].level[n];
        for (int i = 0; i < count; i++) {
            double gain = i == count - 1 ? quiet / (top + quiet) : sp[t].level[lo + i] / (top + quiet);
            if (taken && i < count - 1 && taken[t] >= 0) {
                int d = abs(lo + i - taken[t]);
                if (d < 3 || d % 12 == 0) gain = 0;
            }
            int stay = cost[i] >= cost[best] - jump;
            from[t * count + i] = (uint8_t)(stay ? i : best);
            next[i] = (stay ? cost[i] : cost[best] - jump) + gain;
        }
        double *swap = cost; cost = next; next = swap;
    }
    int i = 0;
    for (int k = 1; k < count; k++) if (cost[k] > cost[i]) i = k;
    for (long t = ticks - 1; t >= 0; t--) {
        note[t] = i == count - 1 ? -1 : lo + i;
        i = from[t * count + i];
    }
    free(cost); free(next); free(from);
}

static uint8_t audf(double hz) { return (uint8_t)fmin(255, fmax(0, lround(63920.4 / (2 * hz)) - 1)); }
static void set_bass(uint8_t *r, double hz, int volume) {
    int div = (int)lround(1789772.5 / (2 * hz)) - 7;
    r[0] = (uint8_t)div;
    r[2] = (uint8_t)(div >> 8);
    r[3] = (uint8_t)(volume ? 0xA0 | volume : 0);
}

static void guess_music(const int16_t *s, long n, long ticks, uint8_t (*reg)[9]) {
    Spectrum *deep = malloc((size_t)ticks * sizeof *deep), *high = malloc((size_t)ticks * sizeof *high);
    double (*loud)[NOTES] = malloc((size_t)ticks * sizeof *loud);      // fundamental, short window
    double *hiss = malloc((size_t)ticks * sizeof *hiss), *thump = malloc((size_t)ticks * sizeof *thump),
           *bright = malloc((size_t)ticks * sizeof *bright);
    int *bass = malloc((size_t)ticks * sizeof *bass), *lead = malloc((size_t)ticks * sizeof *lead),
        *second = malloc((size_t)ticks * sizeof *second);
    static double mag[N / 2], middle[N / 2];
    for (long t = 0; t < ticks; t++) {
        double at = (t + 0.5) * TICK;
        spectrum(s, n, at, 4096, mag, NULL);
        note_levels(mag, &deep[t]);
        for (int k = 0; k < 24; k++) loud[t][k] = peak(mag, note_hz(k));
        spectrum(s, n, at, 3000, mag, middle);
        note_levels(middle, &high[t]);
        for (int k = 24; k < NOTES; k++) loud[t][k] = peak(mag, note_hz(k)) + 0.5 * peak(mag, note_hz(k) * 2);
        spectrum(s, n, at, 512, mag, NULL);
        double h = 0, c = 0, l = 0;
        for (int b = 3500 * N / RATE; b < N / 2; b++) { h += mag[b] * mag[b]; c += mag[b] * mag[b] * b; }
        for (int b = 40 * N / RATE; b < 110 * N / RATE; b++) l += mag[b] * mag[b];
        hiss[t] = sqrt(h);
        bright[t] = h > 0 ? c / h * RATE / N : 0;
        thump[t] = sqrt(l);
    }
    follow(deep, ticks, 0, 26, 2.0, NULL, bass);           // MIDI 28-54
    follow(high, ticks, 29, 52, 1.0, NULL, lead);          // MIDI 57-80
    follow(high, ticks, 24, 60, 3.0, lead, second);

    double top_bass = 1e-9, top_lead = 1e-9, top_hiss = 1e-9, top_thump = 1e-9;
    for (long t = 0; t < ticks; t++) {
        if (bass[t] >= 0) top_bass = fmax(top_bass, loud[t][bass[t]]);
        if (lead[t] >= 0) top_lead = fmax(top_lead, loud[t][lead[t]]);
        top_hiss = fmax(top_hiss, hiss[t]);
        top_thump = fmax(top_thump, thump[t]);
    }
    double drum = 0, drum_pitch = 0;
    for (long t = 0; t < ticks; t++) {
        uint8_t *r = reg[t];
        memset(r, 0, 9);
        r[8] = 0x50;                                       // channel 1 at 1.79 MHz, joined with 2
        if (bass[t] >= 0) {
            set_bass(r, note_hz(bass[t]), (int)lround(8 * pow(loud[t][bass[t]] / top_bass, 0.6)));
        }
        if (lead[t] >= 0) {
            int v = (int)lround(10 * pow(loud[t][lead[t]] / top_lead, 0.6));
            r[4] = audf(note_hz(lead[t]));
            if (v) r[5] = (uint8_t)(0xA0 | v);
        }
        // a drum is a sudden rise of noise (snare, cymbal) or of very low sound (kick)
        double before_h = t > 1 ? hiss[t - 2] : 0, before_l = t > 1 ? thump[t - 2] : 0;
        double rise_h = (hiss[t] - 1.4 * before_h) / top_hiss, rise_l = (thump[t] - 1.4 * before_l) / top_thump;
        if (rise_h > 0.15 && drum < 7) {
            drum = 4 + 8 * fmin(1, hiss[t] / top_hiss);
            drum_pitch = bright[t] > 6500 ? 0 : 5;
        } else if (rise_l > 0.35 && drum < 3) {
            drum = 8;
            drum_pitch = 60;
        }
        if (drum >= 1) {
            r[6] = (uint8_t)drum_pitch;
            r[7] = (uint8_t)(0x80 | (int)drum);
            drum = drum * 0.72 - 0.3;
        } else if (second[t] >= 0) {
            int v = (int)lround(6 * pow(loud[t][second[t]] / top_lead, 0.6));
            r[6] = audf(note_hz(second[t]));
            if (v) r[7] = (uint8_t)(0xA0 | v);
        }
    }
    free(deep); free(high); free(loud); free(hiss); free(thump); free(bright); free(bass); free(lead); free(second);
}

// ---------------------------------------------------------------- sound: MIDI -> POKEY
typedef struct { double on, off; int pitch, velocity, part; } Note;

// Finds the start and the speed of the music by listening to the movie: the best ones are those
// where more notes begin to sound when they should.
static void align(Note *note, int notes, const int16_t *s, long n, long ticks) {
    enum { STEP = 3 };                         // ticks between spectra: 50 ms
    long count = ticks / STEP, from = -100, to = 400;
    float (*level)[128] = calloc((size_t)count, sizeof *level);
    static double mag[N / 2];
    for (long t = 0; t < count; t++) {
        spectrum(s, n, (t + 0.5) * STEP * TICK, 2200, mag, NULL);
        float top = 1e-6f;
        for (int k = 36; k < 96; k++) {
            level[t][k] = (float)sqrt(peak(mag, note_hz(k - LOW_NOTE)));
            if (level[t][k] > top) top = level[t][k];
        }
        for (int k = 36; k < 96; k++) level[t][k] /= top;
    }
    double best = -1e9, best_speed = 1, first = note[0].on, second = 59.94 / STEP;
    long best_start = 0;
    for (double speed = 0.8; speed < 1.25; speed *= 1.00015)
        for (long start = from; start < to; start++) {
            double sum = 0;
            for (int i = 0; i < notes; i++) {
                if (note[i].part == 9 || note[i].pitch < 36 || note[i].pitch > 95) continue;
                long at = start + (long)((note[i].on - first) * speed * second);
                if (at >= 3 && at + 2 < count) sum += level[at + 1][note[i].pitch] - level[at - 2][note[i].pitch];
            }
            if (sum > best) { best = sum; best_speed = speed; best_start = start; }
        }
    for (int i = 0; i < notes; i++) {
        note[i].on = best_start / second + (note[i].on - first) * best_speed;
        note[i].off = best_start / second + (note[i].off - first) * best_speed;
    }
    printf("music: starts at %.2f s of the movie, at %.1f%% of its speed\n", best_start / second, 100 / best_speed);
    free(level);
}

// The note of a voice: the highest or the lowest one that sounds, except 'taken'
static const Note *pick(const Note *note, int notes, double now, int bass, const Note *taken) {
    const Note *best = NULL;
    for (int i = 0; i < notes && note[i].on <= now; i++) {
        const Note *k = &note[i];
        if (k->off <= now || k->part == 9 || k == taken || (taken && k->pitch == taken->pitch)) continue;
        if (bass ? k->part != 0 : k->part == 0) continue;
        if (!best || (bass ? k->pitch < best->pitch : k->pitch > best->pitch)) best = k;
    }
    return best;
}
static int loudness(const Note *k, double now, int top) {
    double age = (now - k->on) * 59.94, left = (k->off - now) * 59.94;
    double v = top * (0.65 + 0.35 * exp(-age / 6)) * (0.6 + 0.4 * k->velocity / 127);
    return (int)lround(left < 1.5 ? v * 0.4 : v);          // a dip, so repeated notes are heard
}

static void play_music(Note *note, int notes, long ticks, uint8_t (*reg)[9]) {
    double sum = 0;
    int low = 0, drum = 0, first = 0;
    for (int i = 0; i < notes; i++) if (note[i].part == 0) { sum += note[i].pitch; low++; }
    int octave = low && sum / low > 50 ? 12 : 0;           // as low as a bass should be
    double hit = -9;
    for (long t = 0; t < ticks; t++) {
        uint8_t *r = reg[t];
        double now = (double)t / 59.94 + 0.001;
        memset(r, 0, 9);
        r[8] = 0x50;
        while (first < notes && note[first].on < now - 30) first++;      // long gone
        const Note *w = note + first;
        int left = notes - first;
        const Note *bass = pick(w, left, now, 1, NULL), *lead = pick(w, left, now, 0, NULL);
        const Note *second = lead ? pick(w, left, now, 0, lead) : NULL;
        if (bass) set_bass(r, 440 * pow(2, (bass->pitch - octave - 69) / 12.0), loudness(bass, now, 9));
        if (lead) {
            int age = (int)((now - lead->on) * 59.94);
            int shake = age > 16 ? (int)lround(sin((age - 16) * 0.62)) : 0;             // vibrato
            r[4] = (uint8_t)(audf(440 * pow(2, (lead->pitch - 69) / 12.0)) + shake);
            r[5] = (uint8_t)(0xA0 | loudness(lead, now, 11));
        }
        // drums borrow the channel of the second voice for a moment. The kick wins over a hat.
        for (int i = 0; i < left && w[i].on <= now; i++) {
            if (w[i].part != 9 || w[i].on <= now - 1 / 59.94) continue;
            int p = w[i].pitch, kind = p == 35 || p == 36 ? 2 : p == 42 || p == 44 || p == 46 ? 1 : p >= 49 || p < 41 ? 3 : 4;
            if (hit < now - 0.5 / 59.94 || kind > drum) drum = kind;
            hit = now;
        }
        int age = (int)lround((now - hit) * 59.94);
        static const uint8_t sound[5][8][2] = {            // AUDF, AUDC
            { { 0 } },
            { { 0, 0x85 }, { 0, 0x82 } },                                               // hi-hat
            { { 90, 0xAC }, { 150, 0xAB }, { 220, 0xA8 }, { 255, 0xA4 } },              // kick
            { { 12, 0x8A }, { 6, 0x89 }, { 4, 0x87 }, { 3, 0x86 }, { 3, 0x84 }, { 3, 0x83 }, { 3, 0x82 }, { 3, 0x81 } },
            { { 80, 0xAA }, { 100, 0xA9 }, { 125, 0xA7 }, { 150, 0xA5 }, { 180, 0xA3 } } };   // toms
        if (age < 8 && sound[drum][age][1]) {
            r[6] = sound[drum][age][0];
            r[7] = sound[drum][age][1];
        } else if (second) {
            r[6] = audf(440 * pow(2, (second->pitch - 69) / 12.0));
            r[7] = (uint8_t)(0xA0 | loudness(second, now, 6));
        }
    }
}

// ---------------------------------------------------------------- files
static Note *read_notes(const char *path, int *notes) {
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); exit(1); }
    Note *list = NULL, k;
    for (*notes = 0; fscanf(f, "%lf %lf %d %d %d", &k.on, &k.off, &k.pitch, &k.velocity, &k.part) == 5; list[(*notes)++] = k)
        if (*notes % 1024 == 0) list = realloc(list, (size_t)(*notes + 1024) * sizeof *list);
    fclose(f);
    if (!*notes) { fprintf(stderr, "%s has no notes\n", path); exit(1); }
    return list;
}
static void *read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    *size = (size_t)ftell(f);
    rewind(f);
    void *d = malloc(*size + 1);
    if (!d || fread(d, 1, *size, f) != *size) { fprintf(stderr, "cannot read %s\n", path); exit(1); }
    fclose(f);
    return d;
}

int main(int argc, char **argv) {
    if (argc != 4 && argc != 5) { fprintf(stderr, "usage: encode <pictures> <sound> <clip.c> [notes]\n"); return 2; }
    size_t video_size, audio_size;
    uint8_t *video = read_file(argv[1], &video_size);
    int16_t *audio = read_file(argv[2], &audio_size);
    uint32_t pictures = (uint32_t)(video_size / (VID_W * VID_H));
    if (!pictures) { fprintf(stderr, "the movie has no pictures\n"); return 1; }
    long ticks = (long)pictures * VID_TICKS;
    uint8_t (*reg)[9] = malloc((size_t)ticks * 9);
    if (argc == 5) {
        int notes;
        Note *note = read_notes(argv[4], &notes);
        if (audio_size) align(note, notes, audio, (long)(audio_size / 4), ticks);
        play_music(note, notes, ticks, reg);
        free(note);
    } else guess_music(audio, (long)(audio_size / 4), ticks, reg);
    find_levels(video, video_size);

    static VidModel model;
    static uint8_t shown[VID_H * VID_STRIDE], want[VID_H * VID_STRIDE];
    uint8_t pokey[9] = { 0 };
    vid_model_reset(&model);
    size_t biggest = 0;
    for (long t = 0; t < ticks; t++) {
        size_t before = out_len;
        vid_sound(&model, pokey, reg[t]);
        if (t % VID_TICKS) continue;
        to_grays(video + (size_t)(t / VID_TICKS) * VID_W * VID_H, want);
        vid_picture(&model, shown, want);
        if (memcmp(shown, want, sizeof shown)) { fprintf(stderr, "internal error in picture %ld\n", t / VID_TICKS); return 1; }
        if (out_len - before > biggest) biggest = out_len - before;
    }
    for (int i = 0; i < 5; i++) shift_low();
    for (int i = 0; i < 4; i++) put(0);                    // the player reads a little ahead

    FILE *f = fopen(argv[3], "w");
    if (!f) { perror(argv[3]); return 1; }
    size_t total = out_len + VID_HEADER;
    fprintf(f, "// Generated by \"tools/accel video\": %u pictures, %zu bytes\n#include \"accel.h\"\n\n"
               "extern const uint8_t clip[];\nconst uint8_t ACCEL_FLASH_DATA(clip)[%zu] =", (unsigned)pictures, total, total + 1);
    for (size_t i = 0; i < total; i++) {
        const uint8_t head[VID_HEADER] = { 'A', 'V', '1', 0, (uint8_t)pictures, (uint8_t)(pictures >> 8),
                                           (uint8_t)(pictures >> 16), (uint8_t)(pictures >> 24) };
        if (i % 32 == 0) fputs(i ? "\"\n    \"" : "\n    \"", f);
        fprintf(f, "\\%03o", i < VID_HEADER ? head[i] : out[i - VID_HEADER]);
    }
    fputs("\";\n", f);
    if (fclose(f)) { perror(argv[3]); return 1; }
    printf("%u pictures (%.1f s), %.1f KB: %.0f bytes per picture, the biggest %zu\n",
           (unsigned)pictures, pictures / 29.97, total / 1024.0, (double)total / pictures, biggest);
    return 0;
}
