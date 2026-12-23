// pinout.h - Atari bus pins for each board (chosen at build time with PICO_BOARD)
//
//   a8picocart          A8PicoCart, https://github.com/robinhedwards/A8PicoCart
//   pico2               the same cartridge with an RP2350 clone that has the same pins. Not an
//                       official Pico 2, which does not expose GP23-25
//   accel_pcb           ACCEL board: Pico 2 behind 74LVC bus buffers
//
// WARNING: never flash one board's firmware onto the other. The A8PicoCart build drives
// GP26 and GP27 as outputs; on the ACCEL board those pins RECEIVE R/W and /S5 from a
// buffer, so two outputs would fight each other.
#pragma once

#define ADDR_MASK      0x00001FFFu            // GP0-12  = A0-A12
#define DATA_SHIFT     13                     // GP13-20 = D0-D7
#define DATA_MASK      (0xFFu << DATA_SHIFT)
#define CCTL_MASK      (1u << 21)
#define PHI2_PIN       22
#define PHI2_MASK      (1u << PHI2_PIN)

#ifdef ACCEL_BOARD_PCB

#define RW_MASK        (1u << 26)
#define S5_MASK        (1u << 27)
#define S4_MASK        0                      // not connected
#define RD5_PIN        28
#define RD4_PIN        (-1)                   // not connected
// Only touch connected pins: GP23-25 are internal to the Pico 2.
#define INIT_GPIO_MASK (ADDR_MASK | DATA_MASK | CCTL_MASK | PHI2_MASK | RW_MASK | S5_MASK | (1u << RD5_PIN))

#else   // A8PicoCart

#define RW_MASK        (1u << 23)
#define S4_MASK        (1u << 24)
#define S5_MASK        (1u << 25)
#define RD4_PIN        26
#define RD5_PIN        27
#define INIT_GPIO_MASK 0x3FFFFFFFu

#endif

// Output pins can never coincide with a signal that enters the Pico.
#define INPUT_MASK (ADDR_MASK | CCTL_MASK | PHI2_MASK | RW_MASK | S4_MASK | S5_MASK)
_Static_assert(!((1u << RD5_PIN) & (INPUT_MASK | DATA_MASK)), "RD5 clashes with an input");
#if RD4_PIN >= 0
_Static_assert(!((1u << RD4_PIN) & (INPUT_MASK | DATA_MASK)), "RD4 clashes with an input");
#endif
