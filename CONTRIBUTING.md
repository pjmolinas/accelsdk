# Contributing

## Tests

```sh
tests/run.sh               # a C compiler and Python are enough
tests/run.sh --emulator    # also compares the examples on the emulated Atari
```

They cover the library, the examples, every listing in the tutorial, the movie converter and
`accel new`. `tests/features` is a small game that goes through every combination of panel, caption,
sampled sound and video mode. Three examples are compared with a fingerprint of everything they write (`tests/golden.txt`).
If you meant to change the picture or the sound, look at the result with `tools/accel shot` and then
run `tests/run.sh --update`.

## Manual

`docs/manual.html` is generated from the Markdown files. After you edit them, run
`tools/build_manual.py` (requires [pandoc](https://pandoc.org)). The tests tell you if you forget.

## Layout

| Folder | |
|---|---|
| `core/` | BIOS, bus loop, protocol and pins. Games never change it |
| `lib/` | What games use. Only depends on `core/accel.h` |
| `host/` | ANTIC preview and scripted input for the PC |
| `emulator/` | Cartridge model for atari800. **GPL**: do not copy code from here to other folders |
| `tools/`, `cmake/` | The `accel` command and the Pico build |
| `examples/`, `docs/`, `tests/` | |

## Rules

- **`bus_loop` in `core/main.c` is timing critical.** Changes to it, to the pins or to the BIOS must
  be tried on a real Atari. Say which machine you used.
- Library functions must not allocate memory or use floats per pixel.
- Everything that a game can see is documented in its header and in `docs/api.md`.
- C11, four spaces, English names and comments. NTSC only.
- Contribute only work of your own, or with a license compatible with MIT. No commercial ROMs, and
  no graphics, music or code taken from existing games.
