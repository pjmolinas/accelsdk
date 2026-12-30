# Tools

`tools/accel <command> <game folder>`. Every command has `--help`. Results go to the `build/`
folder inside the game.

| Command | What it does |
|---|---|
| `new <folder>` | Creates a game from the `hello` example |
| `shot <game>` | Runs the game on the PC and saves one frame as PNG |
| `play <game>` | Opens a window with the game on an emulated 800XL |
| `check <game>` | Compares every frame on the emulated Atari with the ideal picture |
| `bench <game>` | Measures frame times on a simulated RP2040 |
| `build <game>` | Builds `<game>-a8picocart.uf2` and shows the RAM used |
| `flash <game>` | Builds and loads it with picotool |
| `sound <wav...> -o <header>` | Turns `.wav` files into samples |
| `video <movie> <folder>` | Turns a movie into a game folder that plays it |
| `setup emulator`, `setup bench` | Downloads and prepares the optional tools |
| `doctor` | Shows which requirements are installed |

## Scripted input

`shot`, `check` and `bench` take `-i` with the buttons to press: `frame:buttons:length`, separated
by commas.

```sh
tools/accel shot my_game -i "10:S:5,60:RF:30" -f 80
```

This presses START at frame 10 for 5 frames, and right plus the trigger from frame 60 to 89.

| | Buttons |
|---|---|
| Joystick 1 | `U` `D` `L` `R`, trigger `F` |
| Joystick 2 | `u` `d` `l` `r`, trigger `f` |
| Console | `S` START, `E` SELECT, `O` OPTION |

## shot

- `-f 80` chooses the frame (60 by default), `-o file.png` the output and `--scale 3` the zoom.
- The game is compiled with address and undefined behavior checks: an array overrun stops with
  the line number instead of corrupting memory. `--fast` turns them off.
- It also stops if a frame is not valid, for example if the game writes over the BIOS.
- The preview only draws ANTIC modes 2 (with stand-in letters), D, E and F. For the others use `play`.

## check

The preview is ideal, while the emulator reproduces ANTIC and GTIA cycle by cycle. If a color
change arrives too late, both differ:

```
frame 1: 1888 pixels differ, first at scan line 60 (image row 20), column 1
```

This usually means a `gfx_split` on an index that does not change cleanly
([see which ones do](api.md#color-splits)).

`-s 20` sets the seconds. `--frames folder` also saves every frame and the sound, which you can
turn into a video:

```sh
ffmpeg -framerate 60 -i folder/f%05d.ppm -i folder/sound.wav -pix_fmt yuv420p game.mp4
```

## play and render time

Your computer is much faster than the Pico, so `play` and `check` assume a fixed time per frame:
12 ms unless you pass `--render-ms`. Pass the worst case reported by `bench` to feel the real
speed. The title bar shows the frames per second.

## bench

It runs the actual RP2040 code in [rp2040js](https://github.com/wokwi/rp2040js) and scales the
result to the cartridge's 250 MHz. Give it a script that reaches the busiest part of the game,
and use `-n` for more frames. It is an estimate: the simulator does not model the flash cache, so
code and data kept in flash will be slower on the real chip.

To find out where the time goes, put marks in `render`. Each one adds up the time since the previous
mark, and `bench` lists them. In the cartridge they are nothing.

```c
draw_floor();
ACCEL_MARK("floor");
draw_enemies();
ACCEL_MARK("enemies");
```

## sound

Turns uncompressed `.wav` files of any rate, with 8, 16 or 24 bits, into a header with one `SndSample` per file,
named after it. Play them with [`snd_sample`](api.md#sampled-sound). The volume is raised to the
maximum, so set the balance with the volume of `snd_sample`.

## video

Converts any movie that `ffmpeg` can read into a game that plays it from the cartridge, with 4
grays, 144x184 pixels and 30 pictures per second:

```sh
tools/accel video movie.mp4 ../my_movie
tools/accel play ../my_movie
```

- Movies with large black and white shapes work best. Color is lost, and photographic video turns
  into noisy grays.
- The audio becomes notes for POKEY: a bass, a melody and drums or a second voice. It is a guess,
  not a recording: voices are followed as if they were an instrument.
- `--midi song.mid` takes the notes from a MIDI file, which sounds much better. The start and the
  speed are found by comparing it with the sound of the movie, so they do not have to match.
- `--start 30 --seconds 60` converts only a part.
- The picture is compressed to about 300 bytes, so a movie of three and a half minutes takes some
  2 MB of the 16 MB of flash. It stays there, out of RAM. **Firmware larger than 1 MB overwrites the drive
  where the A8PicoCart multicart keeps its files.**
- The folder gets a copy of the player, `main.c` and `video.h`, that you can change. Converting
  again only replaces `clip.c`.
- Movies belong to their authors. Ask for permission before you share a cartridge file with one.

[`examples/video`](../examples/video/main.c) plays an original clip, drawn by
[`tools/video/shadows.c`](../tools/video/shadows.c).

## Environment variables

| Variable | Use |
|---|---|
| `PICO_SDK_PATH` | Pico SDK folder, required by `build`, `flash` and `bench` |
| `ACCEL_ATARI800` | An atari800 folder already patched and built, instead of `build/atari800` |
| `CC` | C compiler for the PC programs |
| `CMAKE_BUILD_PARALLEL_LEVEL` | Limits how many files are compiled at once |
