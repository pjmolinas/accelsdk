// pinout.h - Atari bus pins on the A8PicoCart, https://github.com/robinhedwards/A8PicoCart
//
// It uses a "purple" Pico clone that exposes GP0-GP29. An official Raspberry Pi Pico does not
// work: it has other functions on some of these pins.
#pragma once

#define ADDR_MASK      0x00001FFFu            // GP0-12  = A0-A12
#define DATA_SHIFT     13                     // GP13-20 = D0-D7
#define DATA_MASK      (0xFFu << DATA_SHIFT)
#define CCTL_MASK      (1u << 21)
#define PHI2_PIN       22
#define PHI2_MASK      (1u << PHI2_PIN)
#define RW_MASK        (1u << 23)
#define S4_MASK        (1u << 24)
#define S5_MASK        (1u << 25)
#define RD4_PIN        26
#define RD5_PIN        27
#define INIT_GPIO_MASK 0x3FFFFFFFu
