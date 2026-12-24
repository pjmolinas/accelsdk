// shadows.c - draws the original silhouette animation of examples/video, with its music
//
//   cc -O2 -o build/shadows tools/video/shadows.c -lm
//   build/shadows build/shadows.gray build/shadows.pcm
//   ffmpeg -f rawvideo -pix_fmt gray -s 480x360 -r 30000/1001 -i build/shadows.gray \
//          -f s16le -ar 22050 -ac 1 -i build/shadows.pcm -crf 12 build/shadows.mp4
//   tools/accel video build/shadows.mp4 examples/video
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define W 480
#define H 360
#define FPS 29.97
#define SECONDS 20
#define TAU 6.2831853f

// Shapes give the distance in pixels to their edge, negative inside. The screen is 480x360.
typedef struct { float x, y; } P;
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float ease(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static float circle(P p, float x, float y, float r) { return hypotf(p.x - x, p.y - y) - r; }
static float limb(P p, P a, P b, float ra, float rb) {          // a segment with two thicknesses
    float dx = b.x - a.x, dy = b.y - a.y, len = dx * dx + dy * dy + 1e-6f;
    float t = clampf(((p.x - a.x) * dx + (p.y - a.y) * dy) / len, 0, 1);
    return hypotf(p.x - a.x - t * dx, p.y - a.y - t * dy) - (ra + (rb - ra) * t);
}
static float blend(float a, float b, float k) {                  // union with a rounded joint
    float h = clampf(0.5f + 0.5f * (b - a) / k, 0, 1);
    return b + (a - b) * h - k * h * (1 - h);
}
static P turn(P p, float cx, float cy, float angle) {
    float c = cosf(angle), s = sinf(angle), x = p.x - cx, y = p.y - cy;
    return (P){ x * c + y * s, -x * s + y * c };
}
static P from(P a, float angle, float len) { return (P){ a.x + sinf(angle) * len, a.y + cosf(angle) * len }; }

// An apple of radius 60 around 0,0. squash 1 = round; narrow = cosine of the turn seen from above
static float apple(P p, float x, float y, float size, float squash, float narrow, float tilt) {
    P q = turn(p, x, y, tilt);
    float wide = fabsf(narrow) * 0.85f + 0.15f;
    q.x /= size * (narrow < 0 ? -wide : wide) / sqrtf(squash);
    q.y /= size * squash;
    float d = blend(circle(q, -21, -6, 41), circle(q, 21, -6, 41), 6);
    d = blend(d, blend(circle(q, -12, 28, 30), circle(q, 12, 28, 30), 4), 26);
    d = fminf(d, limb(q, (P){ 0, -30 }, (P){ 7, -70 }, 3.5f, 4.5f));
    P leaf = turn(q, 26, -66, -0.5f);
    d = fminf(d, fmaxf(circle(leaf, 0, 12, 22), circle(leaf, 0, -12, 22)));
    return d * size * fminf(wide, squash);
}

// Somebody walking with an umbrella. x, y = hip; 'step' = phase of the walk
static float walker(P p, float x, float y, float s, float step) {
    P hip = { x, y - 2.5f * s * fabsf(sinf(step)) }, neck = { hip.x + 3 * s, hip.y - 44 * s }, head = { neck.x + 2 * s, neck.y - 15 * s };
    float d = limb(p, hip, neck, 9 * s, 7 * s);
    d = fminf(d, circle(p, head.x, head.y, 11 * s));
    d = fminf(d, limb(p, (P){ head.x - 6 * s, head.y - 3 * s }, (P){ head.x - 16 * s, head.y + (24 + 3 * sinf(step * 2)) * s }, 7 * s, 3 * s));
    for (int k = 0; k < 2; k++) {
        float a = step + k * TAU / 2, thigh = 0.55f * sinf(a), knee = 0.9f * fmaxf(0, cosf(a)) + 0.08f;
        P j = from(hip, thigh, 27 * s), foot = from(j, thigh - knee, 27 * s);
        d = fminf(d, limb(p, hip, j, 8 * s, 5.5f * s));
        d = fminf(d, limb(p, j, foot, 5.5f * s, 3.5f * s));
        d = fminf(d, limb(p, foot, (P){ foot.x + 9 * s, foot.y + 1 * s }, 3.5f * s, 2.5f * s));
    }
    // coat
    float t = clampf((p.y - neck.y) / (62 * s), 0, 1), half = (7 + 13 * t) * s, sway = 4 * s * sinf(step * 2) * t;
    d = fminf(d, fmaxf(fabsf(p.x - (neck.x + (hip.x - neck.x) * t) - sway) - half, fabsf(p.y - neck.y - 31 * s) - 31 * s));
    // umbrella
    P hand = { neck.x + 19 * s, neck.y + 17 * s }, tip = { neck.x + 10 * s, neck.y - 62 * s };
    d = fminf(d, limb(p, (P){ neck.x, neck.y + 6 * s }, (P){ neck.x + 9 * s, neck.y + 24 * s }, 4.5f * s, 4 * s));
    d = fminf(d, limb(p, (P){ neck.x + 9 * s, neck.y + 24 * s }, hand, 4 * s, 3.5f * s));
    d = fminf(d, limb(p, hand, tip, 1.7f * s, 1.7f * s));
    P u = turn(p, tip.x, tip.y + 38 * s, -0.12f);
    float dome = fmaxf(circle(u, 0, 0, 44 * s), u.y + 8 * s);
    for (int k = -2; k <= 2; k++) dome = fmaxf(dome, -circle(u, k * 17.0f * s, -3 * s, 9.5f * s));
    return fminf(d, dome);
}
static float bird(P p, float x, float y, float s, float flap) {
    float d = 1e9f;
    for (int k = -1; k <= 1; k += 2) {
        P elbow = { x + k * 11 * s, y - 9 * s * flap }, end = { x + k * 24 * s, y + 3 * s * flap };
        d = fminf(d, fminf(limb(p, (P){ x, y }, elbow, 3 * s, 2.4f * s), limb(p, elbow, end, 2.4f * s, 0.6f * s)));
    }
    return d;
}
// Umbrella seen from above: 'n' alternating panels, turning
static float panels(P p, float cx, float cy, float angle, float r, int n, float twist) {
    float x = p.x - cx, y = p.y - cy, d = hypotf(x, y);
    float a = atan2f(y, x) + angle + twist * d / 100, cell = TAU / (float)n;
    float in = fmodf(a + 100 * TAU, cell) - cell / 2;                         // -cell/2..cell/2
    float edge = (fabsf(in) - cell / 4) * fmaxf(d, 1);
    float scallop = r * (1 - 0.07f * fabsf(sinf((a + cell / 4) * (float)n)));
    return fmaxf(edge, d - scallop);
}

static float cover(float d) { return clampf(0.5f - d, 0, 1); }                // 1 inside, soft edge
static float mix(float a, float b, float t) { return a + (b - a) * t; }

// Brightness (0-1) of the picture at time t
static float scene(P p, float t) {
    if (t < 5) {                               // an apple falls, bounces, swaps black and white, and hops
        float y, squash = 1, ground = 286;
        if (t < 0.9f) y = -80 + (ground - 58 + 80) * (t / 0.9f) * (t / 0.9f);
        else {
            float u = t - 0.9f, height = 0, start = 0, len = 1.1f, h = 150;
            for (int k = 0; k < 5; k++, start += len, len *= 0.66f, h *= 0.42f)
                if (u >= start && u < start + len) {
                    float v = (u - start) / len;
                    height = 4 * h * v * (1 - v);
                    squash = 1 - 0.3f * h / 150 * expf(-v * 14) * cosf(v * 20);
                }
            y = ground - 58 * squash - height;
        }
        float r = t < 0.9f ? 0 : 900 * ease((t - 0.9f) / 1.5f);
        float hop = t > 3.7f && t < 4.5f ? (t - 3.7f) / 0.8f : 0;
        y -= 4 * 70 * hop * (1 - hop);
        float bg = mix(1, 0, cover(circle(p, 240, ground, r)));
        float floor = cover(fmaxf(fabsf(p.y - ground - 3) - 1.5f, fabsf(p.x - 240) - 150 * ease(t)));
        float a = cover(apple(p, 240, y, 1, squash, 1, 0.1f * sinf(t * 5) * expf(-t) + TAU * ease(hop)));
        float v = mix(bg, 1 - bg, floor);
        v = mix(v, 1 - bg, a);
        return v;
    }
    if (t < 11) {                              // a walk in front of the moon
        float u = t - 5, moon = 118 + 6 * u;
        float v = cover(circle(p, 290 - 6 * u, 150, moon));
        float far = 262 + 16 * sinf((p.x + 24 * u) / 57) + 8 * sinf((p.x + 24 * u) / 23);
        v = mix(v, 0.36f, cover(far - p.y));                                        // hills in dark gray
        for (int k = 0; k < 5; k++)
            v = mix(v, 0, cover(bird(p, 520 - 62 * u + 34 * abs(k - 2) + 6 * k, 84 + 22 * k - 6 * u, 0.9f, sinf(u * 11 + k))));
        float near = 312 + 7 * sinf((p.x + 95 * u) / 71);
        float grass = near - 9 * fabsf(sinf((p.x + 95 * u) / 6)) * fabsf(sinf((p.x + 95 * u) / 31));
        v = mix(v, 0, cover(grass - p.y));
        v = mix(v, 0, cover(walker(p, 215 + 8 * u, 258, 1.25f, u * TAU / 1.0f)));
        return mix(v, 0, 1 - ease(u / 0.5f));
    }
    if (t < 15.5f) {                           // the umbrella from above fills the screen
        float u = t - 11, r = 40 + 420 * ease(u / 1.6f);
        float twist = 1.6f * sinf(u * 1.4f), v = cover(panels(p, 240, 180, u * 2.2f, r, 8, twist));
        if (u > 2.6f) v = mix(v, 1 - v, cover(circle(p, 240, 180, 420 * ease((u - 2.6f) / 1.5f))));
        return v;
    }
    float u = t - 15.5f;                       // the apple turns, and everything becomes white
    float v = 0.68f * cover(circle(p, 240, 180, 150));
    v = mix(v, 0.36f, cover(fmaxf(circle(p, 240, 180, 150), -circle(p, 214, 160, 150))));
    float s = 1.25f + 14 * ease((u - 3.1f) / 1.3f);
    v = mix(v, 0, cover(apple(p, 240, 190, 1.4f, 1, cosf(u * 2.6f), 0)));
    if (u > 3.0f) v = mix(v, 1, cover(apple(p, 240, 190, s - 1.25f + 0.01f, 1, 1, 0)));
    return mix(1, v, ease(u / 0.35f));
}

// ---------------------------------------------------------------- music: 120 BPM, 10 bars
#define RATE 22050
static const int chords[10][4] = {             // bass, and the three notes of the second voice
    { 45, 60, 64, 69 }, { 41, 60, 65, 69 }, { 48, 60, 64, 67 }, { 43, 59, 62, 67 }, { 45, 60, 64, 69 },
    { 41, 60, 65, 69 }, { 50, 62, 65, 69 }, { 40, 59, 64, 68 }, { 41, 60, 65, 69 }, { 45, 60, 64, 69 },
};
static const int8_t melody[80] = {             // eighth notes; 0 = keep the last one, -1 = rest
    76, 0, 74, 72, 74, 0, 72, 69,   72, 0, 0, 69, 65, 0, 67, 69,   67, 0, 72, 0, 76, 0, 74, 72,   74, 0, 0, 0, -1, 0, 71, 74,
    76, 0, 77, 76, 72, 0, 69, 72,   74, 0, 72, 0, 69, 0, 0, -1,    77, 0, 76, 74, 77, 0, 81, 0,   80, 0, 76, 0, 71, 0, 74, 0,
    72, 74, 76, 0, 77, 76, 74, 72,  69, 0, 0, 0, 0, 0, -1, 0,
};
static float hz(int n) { return 440 * powf(2, (float)(n - 69) / 12); }
static float voice(float phase, int harmonics) {
    float v = 0;
    for (int h = 1; h <= harmonics; h++) v += sinf(TAU * phase * (float)h) / (float)(h * h) * (h % 2 ? 1.0f : 0.6f);
    return v;
}
static int note_at(int step, int *age) {
    for (*age = 0; step > 0 && melody[step] == 0; step--) ++*age;
    return melody[step];
}
static float music(long i) {
    static float ph[3], hold;
    static uint32_t rnd = 1;
    float t = (float)i / RATE, st = t / 0.25f;
    int step = (int)st % 80, bar = step / 8, age;
    float in = st - floorf(st), v = 0;
    int n = note_at(step, &age);
    if (n > 0) { ph[0] += hz(n) / RATE; v += 0.30f * voice(ph[0], 5) * expf(-0.35f * (in + (float)age)) * clampf(in * 40 + (float)age, 0, 1); }
    int b = chords[bar][0] + (step % 4 == 3 ? 12 : 0) - 12 * (chords[bar][0] > 47);
    ph[1] += hz(b) / RATE;
    v += 0.32f * voice(ph[1], 4) * expf(-0.9f * in) * clampf(in * 30, 0, 1);
    ph[2] += hz(chords[bar][1 + (int)(st * 2) % 3]) / RATE;
    v += 0.08f * voice(ph[2], 3);
    rnd = rnd * 1664525u + 1013904223u;
    float noise = (float)(rnd >> 16) / 32768 - 1;
    if (step % 4 == 2) v += 0.22f * noise * expf(-9 * in);                         // snare
    else if (step % 2) { v += 0.07f * (noise - hold) * expf(-22 * in); }           // hi-hat
    if (step % 4 == 0) v += 0.5f * sinf(40 * expf(-14 * in * 0.25f) * -1) * expf(-7 * in);   // kick
    hold = noise;
    return clampf(v, -1, 1);
}

int main(int argc, char **argv) {
    FILE *v = argc == 3 ? fopen(argv[1], "wb") : NULL, *a = v ? fopen(argv[2], "wb") : NULL;
    if (!a) { fprintf(stderr, "usage: shadows <pictures> <sound>\n"); return 2; }
    static uint8_t row[W];
    for (int n = 0; n < (int)(SECONDS * FPS); n++)
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++)
                row[x] = (uint8_t)lroundf(255 * clampf(scene((P){ (float)x + 0.5f, (float)y + 0.5f }, (float)(n / FPS)), 0, 1));
            fwrite(row, 1, W, v);
        }
    for (long i = 0; i < SECONDS * RATE; i++) {
        int s = (int)(music(i) * 30000);
        fputc(s & 255, a);
        fputc(s >> 8 & 255, a);
    }
    return fclose(v) || fclose(a);
}
