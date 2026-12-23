# Hardware

## Boards

| `-b` | Board | Chip |
|---|---|---|
| `a8picocart` (default) | A8PicoCart: a "purple" Pico clone that exposes GP0-GP29 | RP2040 |
| `pico2` | The same wiring with an RP2350 | RP2350 |
| `accel_pcb` | ACCEL board: a standard Pico 2 behind 74LVC buffers | RP2350 |

> **Never flash one board's firmware onto another.** The A8PicoCart build drives GP26 and GP27.
> On the ACCEL board those pins receive R/W and /S5 from a buffer: two outputs would fight each
> other and could be damaged. The board is in the file name for this reason.

The pins are in [`core/pinout.h`](../core/pinout.h). See the [README](../README.md#status) for what
has been tested on real hardware.

## Flashing

Flashing replaces the firmware in the cartridge, including the original A8PicoCart multicart. To go
back you flash the original `.uf2`, so **keep a copy of it, and back up the files on the
cartridge's drive, before you start**.

1. Turn off the Atari and take the cartridge out.
2. Hold BOOTSEL while you connect the USB cable. A drive called `RPI-RP2` appears (`RP2350` with a
   Pico 2). Once an ACCEL game is installed, connecting USB with the cartridge out of the Atari is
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
