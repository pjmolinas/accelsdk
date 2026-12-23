// accel_pad.c - see accel_pad.h
#include "accel_pad.h"

static int held[2], pressed[2];

void pad_update(const AccelInput *in) {
    for (int i = 0; i < 2; i++) {
        int now = ~in->joy[i] & 0x1F;
        if (i == 0) now |= (~in->consol & 7) << 5;
        pressed[i] = now & ~held[i];
        held[i] = now;
    }
}
int pad_held(int joystick) { return held[joystick & 1]; }
int pad_pressed(int joystick) { return pressed[joystick & 1]; }

int pad_ticks(float *acc, float dt) {
    int n = 0;
    *acc += dt > 0.1f ? 0.1f : dt;            // after a long pause, do not try to catch up
    while (*acc >= 1.0f / 60) {
        *acc -= 1.0f / 60;
        n++;
    }
    return n;
}
