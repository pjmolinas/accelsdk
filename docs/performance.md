# Performance and limits

## Time

The Atari takes a new frame at each vertical blank, 60 times per second, so `update` plus
`render` have **16.7 ms**. If a frame takes longer, the Atari shows the previous one again and the
game drops to 30 frames per second until it catches up. Aim for a worst case below 15 ms.

Measured with `tools/accel bench` at 250 MHz:

| Example | Average | Worst |
|---|---|---|
| `hello` | 1.0 ms | 1.0 ms |
| `catch` | 1.1 ms | 1.1 ms |
| `sky_clash` | 3.0 ms | 3.3 ms |

These are simulated figures, not measured on hardware. Most of the first two is
`gfx_clear` and `gfx_present`, which cost the same in any game.

Where time goes, and what to do:

- **Floats.** The RP2040 has no floating point unit. Use integers in 1/16 or 1/256 units, and
  leave floats for things that happen a few times per frame.
- **Pixels.** Large areas are fast, because every row is one `memset`. Many tiny shapes cost more
  than a few big ones.
- **Divisions** are cheap for a microcontroller: the RP2040 does them in hardware.
- **Slow setup.** `init` can take as long as it needs, but the Atari shows the boot screen until
  the first frame.

## Memory

| | RP2040 | RP2350 |
|---|---|---|
| RAM | 264 KB | 520 KB |
| Used by `hello`, all included | 62 KB | 62 KB |

About 46 KB of that are the image and the two windows. Code counts as well, because it runs from
RAM. `tools/accel build` prints the total. Move large tables to flash with `ACCEL_FLASH_DATA`.

## What the platform cannot do

- **The cartridge cannot write to the Atari's memory.** The Atari runs a small fixed program and
  shows what the Pico leaves in an 8 KB window.
- **The image uses almost all of the window:** 7,360 of the 7,424 free bytes. Adding player/missile
  graphics or character sets to a full image requires your own layout
  (see [Protocol](protocol.md)).
- **Two joysticks**, console keys and one keyboard key per frame. No paddles.
- **Nothing is saved** when the power goes off.
- **NTSC only.** Colors and timing assume 262 lines and 60 frames per second.
- **One game per cartridge.** To change games you flash another `.uf2`.
