# ACCEL SDK

Make games for the Atari XL/XE with a Raspberry Pi Pico in the cartridge slot as graphics
accelerator. You write C. The Pico draws every frame, and ANTIC shows it straight from the
cartridge at up to 60 frames per second. No 6502 assembly required.

It runs on the [A8PicoCart](https://github.com/robinhedwards/A8PicoCart), a multicart that
you can build at home. This SDK is a separate project with its own firmware.

To see how far the hardware can go, look at [REDLINE](#made-with-accel-redline), a polygon racing
game built on the same protocol.

| ![Hello](docs/img/hello.png) | ![Catch](docs/img/catch.png) | ![Video](docs/img/video.png) | [![Video of Accelerando](docs/img/accelerando.png)](https://youtu.be/wjYhWneF7H0) |
|---|---|---|---|
| [`hello`](examples/hello/main.c): the template | [`catch`](examples/catch/main.c): the tutorial game | [`video`](examples/video/main.c): a movie player | [`accelerando`](examples/accelerando/main.c): a demo with ten effects and music. [Watch the video](https://youtu.be/wjYhWneF7H0) |

These three games are also built with the SDK. Their source is not in this repository. Click a
picture to watch the game on YouTube:

| [![Video of Rough Tide](docs/img/rough_tide.png)](https://youtu.be/XJDuIPFzxPw) | [![Video of Pridegrave](docs/img/pridegrave.png)](https://youtu.be/Hsa_EI3XFKc) | [![Video of Accel Doom](docs/img/accel_doom.png)](https://youtu.be/XucJN8amfVY) |
|---|---|---|
| **Rough Tide**: a 3D fighting game with eight fighters and one button. [Watch the video](https://youtu.be/XJDuIPFzxPw) | **Pridegrave**: a third-person hack and slash in a gothic city. [Watch the video](https://youtu.be/Hsa_EI3XFKc) | **Accel Doom**: the first episode of Doom, all nine levels. [Watch the video](https://youtu.be/XucJN8amfVY) |

Accel Doom uses maps, graphics, sounds and music from the shareware version of Doom. They belong
to their authors, and the MIT license of this SDK does not cover them, including the screenshot above.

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
  color splits, a sharp panel for the score, sprites, polygons, text, music and sampled sound,
  input, integer math and saved games.
- **Tools** (`tools/accel`): create, preview, play, check, measure, build and flash. It also
  [turns movies](docs/tools.md#video) into cartridges and recordings into [sound effects](docs/tools.md#sound).
- **Examples** and **documentation**.

## Documentation

| | |
|---|---|
| [Getting started](docs/getting-started.md) | Install what you need and run the examples |
| [Tutorial](docs/tutorial.md) | Build a complete game in three steps |
| [API reference](docs/api.md) | Every function of the library |
| [Tools](docs/tools.md) | The `accel` command and its options |
| [Performance and limits](docs/performance.md) | What fits in a frame and in memory |
| [Hardware](docs/hardware.md) | The cartridge, flashing and what to do with a black screen |
| [Protocol](docs/protocol.md) | How it works inside, and how to drive ANTIC yourself |
| [Contributing](CONTRIBUTING.md) | Tests and rules for changes |

## Made with ACCEL: REDLINE

| ![REDLINE title screen](docs/img/redline_title.png) | ![Race start](docs/img/redline_race.png) | ![Suspension bridge](docs/img/redline_bridge.png) |
|---|---|---|
| Title screen, with both video modes | The start on COSTA | The bridge on OCHO |

REDLINE is an arcade racing game for the Atari XL/XE, and the best example so far of what this
hardware can do: a polygon engine, three circuits, eight cars, four cameras and four-voice POKEY
music. It has run on a real 800XL.

It came before this SDK and has its own renderer, so it does not use the library in `lib/`. What
it shares with your games is the foundation: the same cartridge and the same
[protocol](docs/protocol.md) between the Atari and the Pico. If you outgrow the library, you can
do as REDLINE does and [write the window yourself](docs/protocol.md#example-without-the-library).

## Status

This is an early version: the API can still change. Only NTSC machines and the
[A8PicoCart](https://github.com/robinhedwards/A8PicoCart) are supported.

The games made with the SDK that are shown above run on a real 800XL. The examples in this
repository and the newest parts of the library, such as saved games, have only been tested in
emulation so far.

## Disclaimer

Everything here is experimental: the SDK, its tools, the examples, the firmware you build with it
and this documentation. It is provided "as is", without warranty of any kind. You use it at your own
risk.

To the extent permitted by law, the author is not liable for errors in the design, the code or the
documentation, for faulty implementations or assemblies, or for any damage that results from using
them, including damage to your Atari, cartridge, Pico, other equipment or data. Check your hardware
and your wiring before you power it on.

This is an independent project. It is not affiliated with, sponsored or endorsed by Atari. Atari and
the names of its computers are trademarks of their respective owners, and are used here only to say
which machines the SDK works with.

## License

MIT (see [LICENSE](LICENSE)), including for the firmware of the games you make. The exception is
[`emulator/`](emulator/README.md), a development tool that links with atari800 and is under the
GNU GPL, version 2 or later. It is never part of your game.
`cmake/pico_sdk_import.cmake` comes from the Raspberry Pi Pico SDK (BSD 3-Clause).
