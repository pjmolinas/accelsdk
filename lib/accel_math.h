// accel_math.h - integer math for games: the RP2040 has no floating point unit
//
// Angles are integers with 65536 per turn, so they wrap around by themselves (keep them in a
// uint16_t, or let them grow). 0 points to +x and 16384 (a quarter turn) to +y.
#pragma once
#include <stdint.h>

#define MATH_ONE 16384                         // 1.0 in the results of math_sin and math_cos

int math_sin(int angle);                       // -MATH_ONE to MATH_ONE. Interpolated: slow
int math_cos(int angle);                       //   turns are smooth, without steps
int math_atan2(int y, int x);                  // 0 to 65535, within 0.02 degrees; (0, 0) gives 0
int math_turn(int from, int to);               // shortest way between two angles, -32768 to 32767
uint32_t math_sqrt(uint32_t v);                // rounded down

void     math_seed(uint32_t seed);             // same seed, same sequence
uint32_t math_random(void);                    // 32 random bits
int      math_range(int low, int high);        // low to high, both included
