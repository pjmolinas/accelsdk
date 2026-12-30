// accel_math.c - see accel_math.h
#include "accel_math.h"

static const int16_t sine[65] = {              // a quarter turn
    0, 402, 804, 1205, 1606, 2006, 2404, 2801, 3196, 3590, 3981, 4370, 4756,
    5139, 5520, 5897, 6270, 6639, 7005, 7366, 7723, 8076, 8423, 8765, 9102, 9434,
    9760, 10080, 10394, 10702, 11003, 11297, 11585, 11866, 12140, 12406, 12665, 12916, 13160,
    13395, 13623, 13842, 14053, 14256, 14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557,
    15679, 15791, 15893, 15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384,
};
static const uint16_t arctan[65] = {           // atan(i / 64), 4 units per angle step
    0, 652, 1303, 1954, 2604, 3253, 3900, 4545, 5188, 5829, 6467, 7101, 7733,
    8361, 8985, 9605, 10221, 10832, 11439, 12040, 12637, 13228, 13814, 14394, 14968, 15537,
    16100, 16656, 17206, 17750, 18288, 18819, 19344, 19862, 20374, 20879, 21378, 21870, 22355,
    22834, 23306, 23771, 24230, 24682, 25128, 25568, 26001, 26427, 26848, 27262, 27670, 28072,
    28467, 28857, 29241, 29619, 29991, 30357, 30718, 31073, 31423, 31767, 32106, 32439, 32768,
};

int math_sin(int angle) {
    int a = angle & 0x7FFF;                    // half a turn; the other half is the same, negative
    if (a > 0x4000) a = 0x8000 - a;
    int i = a >> 8, v = sine[i];
    if (a & 255) v += ((sine[i + 1] - v) * (a & 255) + 128) >> 8;
    return angle & 0x8000 ? -v : v;
}
int math_cos(int angle) { return math_sin((int)((unsigned)angle + 0x4000u)); }

int math_atan2(int y, int x) {
    uint32_t ax = x < 0 ? 0u - (uint32_t)x : (uint32_t)x, ay = y < 0 ? 0u - (uint32_t)y : (uint32_t)y;
    uint32_t small = ax < ay ? ax : ay, big = ax < ay ? ay : ax;
    if (!big) return 0;
    while (big >> 18) { big >>= 1; small >>= 1; }          // the product below must fit
    uint32_t r = (small << 14) / big, i = r >> 8;          // 0 to 1 in 1/16384
    int a = arctan[i];
    if (r & 255) a += (int)((arctan[i + 1] - arctan[i]) * (r & 255) + 128) >> 8;
    a = (a + 2) >> 2;
    if (ay > ax) a = 0x4000 - a;
    if (x < 0) a = 0x8000 - a;
    if (y < 0) a = -a;
    return a & 0xFFFF;
}
int math_turn(int from, int to) { return (int16_t)(uint16_t)((unsigned)to - (unsigned)from); }

uint32_t math_sqrt(uint32_t v) {
    uint32_t root = 0;
    for (uint32_t bit = 1u << 30; bit; bit >>= 2) {
        if (v >= root + bit) {
            v -= root + bit;
            root = (root >> 1) + bit;
        } else root >>= 1;
    }
    return root;
}

static uint32_t state = 0x2545F491;            // xorshift32
void math_seed(uint32_t seed) { state = seed ? seed : 0x2545F491; }
uint32_t math_random(void) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}
int math_range(int low, int high) {
    uint32_t n = (uint32_t)high - (uint32_t)low + 1;
    if (high <= low) return low;
    return (int)((uint32_t)low + (n ? (uint32_t)((uint64_t)math_random() * n >> 32) : math_random()));
}
