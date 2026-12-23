// accel_pad.h - joysticks and console keys with "just pressed" detection
//
//   static void update(const AccelInput *in, float dt) {
//       pad_update(in);                              // once, first thing in update()
//       if (pad_held(0) & PAD_LEFT) x--;
//       if (pad_pressed(0) & PAD_FIRE) shoot();
//   }
#pragma once
#include "accel.h"

enum {
    PAD_UP = 1, PAD_DOWN = 2, PAD_LEFT = 4, PAD_RIGHT = 8, PAD_FIRE = 16,
    PAD_START = 32, PAD_SELECT = 64, PAD_OPTION = 128,        // console keys: joystick 0 only
};

void pad_update(const AccelInput *in);
int  pad_held(int joystick);          // buttons down now
int  pad_pressed(int joystick);       // buttons that went down in this frame

// Fixed time step: how many 1/60 s steps to simulate this frame. Keeps the game speed the
// same when a frame takes too long. 'accumulator' is a float of yours that starts at 0.
//   for (int n = pad_ticks(&acc, dt); n > 0; n--) step();
int pad_ticks(float *accumulator, float dt);
