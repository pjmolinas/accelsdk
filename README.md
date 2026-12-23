# ACCEL SDK

Make games for the Atari 800XL with a Raspberry Pi Pico in the cartridge slot as graphics
accelerator. You write C. The Pico draws every frame, and ANTIC shows it straight from the
cartridge at up to 60 frames per second. No 6502 assembly required.

It runs on the [A8PicoCart](https://github.com/robinhedwards/A8PicoCart), the multicart by Robin Edwards that you can
build at home. This SDK is a separate project that uses it as its main board.

| ![Hello](docs/img/hello.png) | ![Catch](docs/img/catch.png) | ![Sky Clash](docs/img/sky_clash.png) |
|---|---|---|
| [`hello`](examples/hello/main.c): the template | [`catch`](examples/catch/main.c): the tutorial game | [`sky_clash`](examples/sky_clash/main.c): polygon fighters |

```c
static void render(uint8_t *win) {
    gfx_clear(SKY);
    gfx_text_center(12, "HELLO ATARI", WHITE);
    gfx_sprite(&face, x, y, 0);
    gfx_present(win);          // screen memory, display list, colors and DLIs
    snd_present(win);          // POKEY
}
```

## Try it

With a C compiler and Python 3 you can already run a game and see a frame:

```sh
tools/accel new ../my_game
tools/accel shot ../my_game        # saves ../my_game/build/shot.png
```

To read everything in one page, open [`docs/manual.html`](docs/manual.html) in your browser.
[Getting started](docs/getting-started.md) covers the rest: playing on an emulated Atari and
building the cartridge firmware.

## What you get

- **Core** (`core/`): the Atari BIOS, the bus loop and the protocol between both machines. Games
  never touch it.
- **Library** (`lib/`): two video modes (9 colors in GR.10, or 160 pixels across in 4 colors),
  color splits, sprites, polygons, text, sound and input.
- **Tools** (`tools/accel`): create, preview, play, check, measure, build and flash.
- **Examples** and **documentation**.

## Documentation

| | |
|---|---|
| [Getting started](docs/getting-started.md) | Install what you need and run the examples |
| [Tutorial](docs/tutorial.md) | Build a complete game in three steps |
| [API reference](docs/api.md) | Every function of the library |
| [Tools](docs/tools.md) | The `accel` command and its options |
| [Performance and limits](docs/performance.md) | What fits in a frame and in memory |
| [Hardware](docs/hardware.md) | Boards, flashing and what to do with a black screen |
| [Protocol](docs/protocol.md) | How it works inside, and how to drive ANTIC yourself |
| [Contributing](CONTRIBUTING.md) | Tests and rules for changes |

## Status

This is an early version: the API can still change. Only NTSC machines are supported.

| Board | Chip | Status |
|---|---|---|
| [A8PicoCart](https://github.com/robinhedwards/A8PicoCart) | RP2040 | The BIOS and bus loop have run on a real 800XL. The SDK's own builds have only been tested in emulation so far |
| An RP2350 clone with the same pins as the A8PicoCart's Pico | RP2350 | Builds, not tested on hardware |
| ACCEL board (`accel_pcb`) | RP2350 | Builds, not tested on hardware |

## License

MIT (see [LICENSE](LICENSE)), including for the firmware of the games you make. The exception is
[`emulator/`](emulator/README.md), a development tool that links with atari800 and is under the
GNU GPL, version 2 or later. It is never part of your game.
`cmake/pico_sdk_import.cmake` comes from the Raspberry Pi Pico SDK (BSD 3-Clause).
