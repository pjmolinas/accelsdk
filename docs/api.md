# API reference

| Header | Contents |
|---|---|
| [`accel.h`](../core/accel.h) | The game interface and the protocol |
| [`accel_gfx.h`](../lib/accel_gfx.h) | Video modes, colors and drawing |
| [`accel_pad.h`](../lib/accel_pad.h) | Joysticks, console keys and fixed time step |
| [`accel_snd.h`](../lib/accel_snd.h) | Notes, effects, sampled sound and POKEY registers |
| [`accel_math.h`](../lib/accel_math.h) | Sines, angles, square root and random numbers, without floats |
| [`accel_save.h`](../lib/accel_save.h) | Records and saved games that survive power off |

## The game

```c
const AccelGame accel_game = { "Name", init, update, render };
```

| Function | When | What to do |
|---|---|---|
| `void init(void)` | Once, at power-up | Choose the video mode, build tables, set the initial state |
| `void update(const AccelInput *in, float dt)` | Before every frame | Read input and advance the game. `dt` is the time since the last frame, in seconds |
| `void render(uint8_t *win)` | After `update` | Draw the whole frame and finish with `gfx_present(win)` and `snd_present(win)` |

`AccelInput` has the raw joysticks and console keys (use `accel_pad.h` instead), `key`, the last
keyboard key as an Atari `CH` code or `$FF`, and `fps`, the measured frames per second. `play`
does not send keyboard keys yet.

Keep the state in static variables. There is no file system, and `malloc` is best avoided.

## Video

You draw on an image of **160 columns by 184 rows**, `gfx_pixels[row][column]`, with one color
index per byte. (0, 0) is the top left corner. `gfx_present` converts it for the chosen mode:

| | `GFX_GR10` | `GFX_MODE_E` |
|---|---|---|
| Colors | 9 (indices 0-8) | 4 (indices 0-3) |
| Pixels across | 80: each pair of columns is one | 160 |
| Good for | Color, sprites, 3D | Fine detail, text |

Coordinates are the same in both, so you can switch and compare.

| Function | |
|---|---|
| `gfx_mode(mode)` | Selects the mode and resets palette, splits, remap, pair rule and clip |
| `gfx_current_mode()` | The current mode |
| `gfx_palette(colors, count)` | Atari colors for indices 0 to count - 1 |
| `gfx_color(index, color)` | Changes one index |
| `gfx_remap(map)` | Translates the 16 possible values before showing them. `NULL` turns it off |
| `gfx_pair(rule)` | GR.10: which column of each pair wins. By default the left one, unless it is color 0 |
| `gfx_present(win)` | Writes the frame. Call it once, at the end of `render` |

An **Atari color** is `$HL`: `H` is the hue (0 gray, 1 yellow, 3 orange, 4 red, 6 purple, 9 blue,
C green) and `L` the brightness, an even number from 0 to E.

### Color splits

`gfx_split(row, index, color)` changes what an index shows from that row to the bottom. That is
how you get skies with gradients, a separate palette for the score, or far more than nine colors
on screen. Splits stay until `gfx_splits_clear()` or `gfx_mode()`. You can move one in every frame
by clearing and setting them again.

- Up to 16 different rows and 64 changes in total. It returns 0 if one does not fit or is not
  valid.
- Rows go from 1 to 183. For the top of the screen use `gfx_color`.
- **Only some indices change cleanly:** 0, 1 and 2 in mode E; 0, 4, 5 and 8 in GR.10. The others
  are written while the row is already being shown, so part of that row keeps the old color. That
  is harmless if the row does not use them there.

### A sharp panel under the view

`gfx_panel(rows, colors)` shows the last `rows` rows of a GR.10 image in mode E: 160 pixels across
and four colors of their own. Use it for a score panel with small text under a colorful view.

```c
static const uint8_t panel[4] = { 0x00, 0x0E, 0x28, 0x44 };
gfx_panel(24, panel);                                  // once, after gfx_mode
...
gfx_rect(0, 160, GFX_W, 24, 0);                        // in render: rows 160-183
gfx_text_ex(4, 166, "SCORE 1200", 1, 1, 2);            // one column per font pixel
```

In those rows the values are 0 to 3, one per column, and `gfx_remap` does not apply. A blank line
separates both parts. Sprites keep the width they have in GR.10. 0 rows turns the panel off.

### A line of text under the image

`gfx_caption(text, background, brightness)` shows up to 40 characters, centered, in the Atari's own
character set: twice as fine as mode E and with lowercase. It is meant for dialogue and hints. It
stays until you change it, and `NULL` removes it. The image moves up 9 lines while it is there.
`shot` draws it with a stand-in font, because the real one belongs to the Atari's ROM.

**Color splits are not shown while there is a panel, a caption or sampled sound.** They come back
when the last of them is turned off. `gfx_mode` turns off the panel and the caption.

### Drawing

| Function | |
|---|---|
| `gfx_clear(c)` | Fills the image |
| `gfx_pixel(x, y, c)` | One pixel |
| `gfx_rect(x, y, w, h, c)` | Filled rectangle |
| `gfx_line(x0, y0, x1, y1, c)` | Line. Keep the ends near the screen: it walks through every point |
| `gfx_poly(points, n, c)` | Filled convex polygon of 3 to 16 vertices, in either direction |
| `gfx_poly_q8(points, n, c)` | Same, with coordinates in 1/256 of a pixel, for smooth motion |
| `gfx_clip(x, y, w, h)`, `gfx_clip_reset()` | Limits everything above except `gfx_clear` |

`gfx_mix(second, level)` mixes a second color into rectangles and polygons, in eighths: 0 is off, 4
is half and half. It gives you shades between two colors of the palette. It stays on until you change it, and
text and sprites ignore it. The pattern is fixed to the screen, so moving shapes do not shimmer.

Everything can be partly or completely off the screen. Shapes that share an edge neither overlap
nor leave gaps.

### Sprites

```c
static const GfxSprite ball = { 4, 3, ".11."
                                      "1221"
                                      ".11.", .tall = 3 };
gfx_sprite(&ball, x, y, 0);
```

Width, height and one character per pixel: `0`-`9` and `A`-`F` are color indices, anything else
is transparent. `.tall` repeats every row, to make up for the wide pixels: 3 looks right in GR.10
and 2 in mode E. Leave it out to use all the vertical detail.

- The last argument can be `GFX_FLIP_X`, `GFX_FLIP_Y` or both with `|`.
- In GR.10 a sprite pixel covers two columns and the position is rounded to an even column.
- `gfx_sprite_width(&s)` and `gfx_sprite_height(&s)` return the size on the image.

### Text

| Function | |
|---|---|
| `gfx_text(x, y, s, c)` | 20 characters per line, 15 rows tall |
| `gfx_text_center(y, s, c)` | Centered |
| `gfx_number(x, y, value, digits, c)` | With leading zeros. Negative numbers show as 0 |
| `gfx_text_ex(x, y, s, c, sx, sy)` | Any size: columns and rows per font pixel (3 x 5 font) |
| `gfx_text_width(s, sx)` | Width in columns. `gfx_text` uses `sx` = 2 |

The font has letters (always uppercase), digits, space and `! & ' + , - . / : < >`. Any other character
is left blank.

## Input

Call `pad_update(in)` once, at the start of `update`.

| Function | |
|---|---|
| `pad_held(joystick)` | Buttons that are down. `joystick` is 0 or 1 |
| `pad_pressed(joystick)` | Buttons that went down in this frame |
| `pad_ticks(&accumulator, dt)` | How many 1/60 s steps to simulate in this frame |

Buttons: `PAD_UP`, `PAD_DOWN`, `PAD_LEFT`, `PAD_RIGHT`, `PAD_FIRE` and, on joystick 0,
`PAD_START`, `PAD_SELECT` and `PAD_OPTION`. RESET belongs to the Atari and restarts only its side.

Read `pad_pressed` in `update` and not inside the steps counted by `pad_ticks`: a frame can have
zero or two steps.

## Sound

POKEY has four channels, 0 to 3.

| Function | |
|---|---|
| `snd_note(channel, note, volume, frames)` | A pure tone that fades out. `NOTE_C3` to `NOTE_B6`, sharps with S: `NOTE_FS4` |
| `snd_bass(channel, note, volume, frames)` | A buzzing tone two octaves lower: `NOTE_C1` to `NOTE_B2` |
| `snd_fx(channel, &fx)` | An effect, see below |
| `snd_play(channel, &fx, priority)` | An effect that does not interrupt one with a higher priority. Returns 1 if it plays |
| `snd_tick()` | Advances everything that is playing. Once per 1/60 s |
| `snd_present(win)` | Sends the registers. After `gfx_present` |
| `snd_busy(channel)` | Whether something is still playing |
| `snd_stop()` | Silence |
| `snd_set(channel, audf, audc)`, `snd_ctl(audctl)` | Raw registers, for your own engine |

```c
static const SndFx laser = { .pitch = 20, .shape = SND_PURE, .volume = 12, .slide = 5, .frames = 20 };
```

`pitch` is POKEY's divider, so **lower values sound higher**. `slide` is added on every tick. The
volume fades evenly from `volume` to silence in `frames` ticks. `shape` is `SND_PURE` for notes,
`SND_BUZZ` for engines or `SND_NOISE` for explosions.

POKEY's divider has 8 bits, so high notes are only approximate: up to a third of a semitone off
at `NOTE_C6`, and more above it.

### Sampled sound

Recorded voices and effects, up to four at once, on channel 3: 4 bits at 7850 Hz.

```sh
tools/accel sound shot.wav scream.wav -o my_game/sounds.h
```

```c
#include "sounds.h"
snd_samples(1);                      // once: channel 3 now belongs to the samples
snd_sample(0, &scream, 16);          // voice 0-3, volume 0-16
```

- `snd_sample_busy(voice)` tells whether it is still playing. `snd_samples(0)` gives the channel back.
- `snd_present` mixes one frame of sound, so a frame that takes too long repeats a piece of it.
- About an eighth of the samples fall in the vertical blank and are not heard: a slight 60 Hz buzz
  remains in sustained tones.
- One second takes about 4 KB, in flash. Color splits are not shown while samples are on.

## Math

Angles have 65,536 units per turn, so they wrap around by themselves.

| Function | |
|---|---|
| `math_sin(angle)`, `math_cos(angle)` | From -16384 to 16384 (`MATH_ONE`) |
| `math_atan2(y, x)` | Angle of a direction |
| `math_turn(from, to)` | Shortest way between two angles, with sign |
| `math_sqrt(v)` | Integer square root |
| `math_random()`, `math_range(low, high)`, `math_seed(seed)` | Random numbers. The same seed gives the same sequence |

The sine is interpolated. With a plain table a slow camera turns in visible steps.

## Saving

16 slots of up to 4,084 bytes stay in the cartridge when the power goes off, also after you
install a new version of the game.

| Function | |
|---|---|
| `save_write(slot, &data, size)` | 1 if it was written and verified |
| `save_read(slot, &data, size)` | 1 if the slot has valid data of exactly that size |
| `save_erase(slot)` | Empties it |

- Start your data with a number of your own. All the games you install on the cartridge share the slots.
- Writing takes some 50 ms, during which the last picture stays on the screen. Do it when something ends,
  never on every frame. Writing the same data again does nothing.
- The slots take the last 64 KB of the first megabyte. If the firmware reaches them, `save_write` returns 0.
- On the PC they last until the program ends.
- **Not tried yet on a real cartridge**, only on a simulated RP2040.

## Keeping things in flash

The whole program is copied to RAM at power-up because it runs faster there. Large tables, or code
that only runs at the start, can stay in flash:

```c
static const uint8_t ACCEL_FLASH_DATA(level_map)[8192] = { ... };
ACCEL_FLASH_CODE static void build_tables(void) { ... }
```

`ACCEL_SMALL` keeps a function in RAM but compiles it for size, not for speed. See
[Memory](performance.md#memory).
