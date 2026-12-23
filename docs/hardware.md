# Hardware

## Boards

| `-b` | Board | Chip |
|---|---|---|
| `a8picocart` (default) | [A8PicoCart](https://github.com/robinhedwards/A8PicoCart), with its "purple" Pico clone | RP2040 |
| `pico2` | An A8PicoCart with an RP2350 clone that has the same pins as the purple one | RP2350 |
| `accel_pcb` | ACCEL board: a standard Pico 2 behind 74LVC buffers | RP2350 |

> **Never flash one board's firmware onto another.** The A8PicoCart build drives GP26 and GP27.
> On the ACCEL board those pins receive R/W and /S5 from a buffer: two outputs would fight each
> other and could be damaged. The board is in the file name for this reason.

> **Do not put an official Raspberry Pi Pico or Pico 2 in an A8PicoCart.** It fits, but some pins
> have other functions (the cartridge needs GP23-GP25, which the official boards do not expose), and
> it can damage the Pico and the Atari. The official Pico 2 is only for the ACCEL board.

The pins are in [`core/pinout.h`](../core/pinout.h). See the [README](../README.md#status) for what
has been tested on real hardware.

### The A8PicoCart

It was designed by Robin Edwards. The [A8PicoCart repository](https://github.com/robinhedwards/A8PicoCart)
has what you need to build one: board and case files, assembly notes, which Pico clone to buy, its
manual and the original multicart firmware, which you will need to go back.

## Flashing

> **Never have the cartridge connected to USB and to the Atari at the same time.** It can damage both
> the Atari and the computer.

Flashing replaces the firmware in the cartridge, including the original A8PicoCart multicart. To go
back you flash the original `.uf2`, so **keep a copy of it, and back up the files on the
cartridge's drive, before you start**.

1. Turn off the Atari and take the cartridge out.
2. Hold BOOTSEL while you connect the USB cable. A drive called `RPI-RP2` appears (`RP2350` with
   that chip). Once an ACCEL game is installed, connecting USB with the cartridge out of the Atari is
   enough.
3. Run `tools/accel flash my_game`, or copy the `.uf2` to the drive.
4. Disconnect USB, insert the cartridge with the Atari off, and turn it on.

If copying the file seems to fail, check with `picotool verify my_game-a8picocart.uf2` before you
blame the file: some systems report an error when the board restarts by itself.

## The screen stays black

Until the first frame arrives, the Atari shows a text screen that tells how far it got. With a
game that works it is gone almost at once.

| What you see | Meaning |
|---|---|
| `FIRST FRAME: READY, NOT TAKEN BY VBI` | The game works, but the Atari does not ask for frames |
| `GAME: IN INIT` | The game is stuck, or still working, in its `init` |
| `GAME: INIT OK`, `FIRST FRAME: NO` | It is stuck in the first `update` or `render` |
| `CORE 1: NOT STARTED` | The second core did not start |
| Red background, no text | The BIOS started but the vertical blank routine did not run |
| Yellow background | The Atari does not read the `$D5xx` registers correctly: check the contacts |
| Nothing at all, or BASIC | The Atari does not see the cartridge |

Then try, in this order:

1. The same game with `tools/accel check`. If it fails there, it is not the hardware.
2. `examples/hello`, to rule out your game.
3. The original firmware of the cartridge. If that fails as well, clean the contacts and reseat it.

Some TVs take a few seconds to lock on to the signal, and composite video shifts colors: trust the
text rather than the exact hue.
