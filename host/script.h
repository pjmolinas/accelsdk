// script.h - scripted input shared by shot, check and bench
//
//   "frame:buttons:length,frame:buttons:length,..."      example: "10:S:5,60:RF:30"
//
// Player 1: U D L R = joystick, F = fire. Player 2: the same in lowercase.
// Console keys: S = START, E = SELECT, O = OPTION.
#pragma once
#include "accel.h"

static int script_number(const char **p) {
    int n = 0;
    while (**p >= '0' && **p <= '9') n = n * 10 + *(*p)++ - '0';
    return n;
}
static inline int script_valid(const char *p) {
    while (*p) {
        if (*p < '0' || *p > '9') return 0;
        script_number(&p);
        if (*p++ != ':') return 0;
        for (; *p && *p != ':'; p++)
            if (!strchr("UDLRFudlrfSEO", *p)) return 0;
        if (*p++ != ':' || *p < '0' || *p > '9') return 0;
        script_number(&p);
        while (*p == ',' || *p == '\n' || *p == ' ') p++;
    }
    return 1;
}
// Sets joy[] and consol for this frame, in the same format the Atari sends (0 = pressed)
static inline void script_input(const char *p, int frame, AccelInput *in) {
    in->joy[0] = in->joy[1] = 0x1F;
    in->consol = 0x07;
    while (*p) {
        int start = script_number(&p);
        if (*p) p++;
        const char *keys = p;
        while (*p && *p != ':') p++;
        const char *end = p;
        if (*p) p++;
        int length = script_number(&p);
        if (frame >= start && frame < start + length)
            for (; keys < end; keys++) {
                static const char buttons[] = "UDLRFudlrfSEO";
                const char *at = strchr(buttons, *keys);
                int b = (int)(at - buttons);
                if (!at) continue;
                if (b < 10) in->joy[b / 5] &= (uint8_t)~(1 << b % 5);
                else in->consol &= (uint8_t)~(1 << (b - 10));
            }
        while (*p == ',' || *p == '\n' || *p == ' ') p++;
    }
}
