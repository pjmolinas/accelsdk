# Tutorial: a game in three steps

You will build **Catch**: apples fall from the sky and you catch them in a basket. The finished
game is in [`examples/catch`](../examples/catch/main.c). You only need a C compiler and Python;
to play it you also need the emulator (see [Getting started](getting-started.md)).

Create a folder for the game:

```sh
tools/accel new ../catch
```

It contains one file, `main.c`. Replace it with the listing of each step.

## Step 1: a picture that moves

```c
// step 1 - a basket you can move
#include "accel.h"
#include "accel_gfx.h"
#include "accel_pad.h"

enum { BACK, WHITE, YELLOW, RED, BROWN, GREEN };
static const uint8_t colors[] = { 0x90, 0x0E, 0x1C, 0x44, 0x24, 0xC2 };

static const GfxSprite basket = { 14, 6, "44444444444444"
                                         "42424242424244"
                                         "44242424242424"
                                         ".424242424244."
                                         ".442424242424."
                                         "..4444444444..", .tall = 3 };
enum { GROUND = 160, BASKET_Y = GROUND - 14 };
static int basket_x;

static void init(void) {
    gfx_mode(GFX_GR10);
    gfx_palette(colors, sizeof colors);
    for (int i = 1; i < 6; i++) gfx_split(i * 27, BACK, (uint8_t)(0x90 + 2 * i));
    gfx_split(GROUND, BACK, 0xC6);
    basket_x = 66;
}

static void update(const AccelInput *in, float dt) {
    (void)dt;
    pad_update(in);
    if ((pad_held(0) & PAD_LEFT) && basket_x > 0) basket_x -= 2;
    if ((pad_held(0) & PAD_RIGHT) && basket_x < GFX_W - 28) basket_x += 2;
}

static void render(uint8_t *win) {
    gfx_clear(BACK);
    gfx_sprite(&basket, basket_x, BASKET_Y, 0);
    gfx_present(win);
}

const AccelGame accel_game = { "Catch", init, update, render };
```

Look at it, then play it:

```sh
tools/accel shot ../catch -i "10:R:30" -f 60    # holds right for 30 frames, saves frame 60
tools/accel play ../catch
```

What is going on:

- **A game is three functions.** `init` runs once. Then, for every frame, `update` reads the
  joystick and changes the state, and `render` draws the whole picture again.
- **Colors are indices.** `gfx_palette` gives each index an Atari color: the high digit is the
  hue and the low digit the brightness. `0x90` is dark blue and `0x9A` a light one. GR.10 has
  nine indices, 0 to 8.
- **Color 0 is special.** It is the background and also the border around the picture.
- **`gfx_split` changes a color from a row downwards.** Here index 0 is six blues for the sky
  and then green for the grass: seven colors on screen that use up a single index, and the border
  follows along.
- **Sprites are text.** Each digit is a color index and a dot is transparent. In GR.10 a pixel
  is much wider than it is tall. With `.tall = 3` every row is repeated three times, so the
  sprite looks on screen about as it does in the source.

## Step 2: something to catch

```c
// step 2 - falling apples and a score
#include "accel.h"
#include "accel_gfx.h"
#include "accel_pad.h"

enum { BACK, WHITE, YELLOW, RED, BROWN, GREEN };
static const uint8_t colors[] = { 0x90, 0x0E, 0x1C, 0x44, 0x24, 0xC2 };

static const GfxSprite apple = { 6, 6, "...5.."
                                       ".3333."
                                       "313333"
                                       "333333"
                                       "333333"
                                       ".3333.", .tall = 3 };
static const GfxSprite basket = { 14, 6, "44444444444444"
                                         "42424242424244"
                                         "44242424242424"
                                         ".424242424244."
                                         ".442424242424."
                                         "..4444444444..", .tall = 3 };
enum { GROUND = 160, BASKET_Y = GROUND - 14, FRUITS = 3 };
static struct { int x, y, speed; } fruit[FRUITS];          // y and speed in 1/16 of a row
static int basket_x, score;
static float clock_acc;
static unsigned seed = 1;

static int random_below(int n) {
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 16) % (unsigned)n);
}

static void drop(int i) {
    fruit[i].x = random_below((GFX_W - 12) / 2) * 2;
    fruit[i].y = -(18 + random_below(60)) * 16;
    fruit[i].speed = 14 + random_below(8) + score / 2;
}

static void init(void) {
    gfx_mode(GFX_GR10);
    gfx_palette(colors, sizeof colors);
    for (int i = 1; i < 6; i++) gfx_split(i * 27, BACK, (uint8_t)(0x90 + 2 * i));
    gfx_split(GROUND, BACK, 0xC6);
    basket_x = 66;
    for (int i = 0; i < FRUITS; i++) drop(i);
}

static void step(void) {                                   // exactly 1/60 s of game
    if ((pad_held(0) & PAD_LEFT) && basket_x > 0) basket_x -= 2;
    if ((pad_held(0) & PAD_RIGHT) && basket_x < GFX_W - 28) basket_x += 2;
    for (int i = 0; i < FRUITS; i++) {
        fruit[i].y += fruit[i].speed;
        int bottom = fruit[i].y / 16 + gfx_sprite_height(&apple);
        int center = fruit[i].x + 6;
        if (bottom >= BASKET_Y + 6 && bottom < BASKET_Y + 14 && center >= basket_x && center < basket_x + 28) {
            score++;
            drop(i);
        } else if (bottom >= GROUND + 6) drop(i);
    }
}

static void update(const AccelInput *in, float dt) {
    pad_update(in);
    for (int n = pad_ticks(&clock_acc, dt); n > 0; n--) step();
}

static void render(uint8_t *win) {
    gfx_clear(BACK);
    for (int i = 0; i < FRUITS; i++) gfx_sprite(&apple, fruit[i].x, fruit[i].y / 16, 0);
    gfx_sprite(&basket, basket_x, BASKET_Y, 0);
    gfx_number(4, 4, score, 3, WHITE);
    gfx_present(win);
}

const AccelGame accel_game = { "Catch", init, update, render };
```

- **Fixed steps.** `pad_ticks` tells how many 1/60 s steps have gone by. If a frame ever takes
  too long, the game runs two steps instead of slowing down.
- **Fractions without floats.** The RP2040 has no floating point unit, so floats are slow.
  Keeping positions in 1/16 of a row gives smooth speeds using integers only.
- **Nothing needs erasing.** `render` starts from an empty picture every time.

## Step 3: a real game

A title screen, lives, a best score and sound turn it into a game. Copy
[`examples/catch/main.c`](../examples/catch/main.c) over yours. The new parts:

- **States.** `playing` tells whether to show the title or the game. `update` starts a game with
  `pad_pressed(0) & (PAD_FIRE | PAD_START)`: *pressed* is true only in the frame the button goes
  down, while *held* is true all along.
- **Use `pad_pressed` in `update`, not inside `step`.** A frame can run zero steps, and the
  press would be lost, or two, and it would count twice.
- **Sound.** `snd_note` plays a note when you catch an apple; the pitch climbs with the score.
  `snd_fx` plays noise when you miss. `snd_tick` in `step` makes both fade away, and
  `snd_present(win)` after `gfx_present(win)` sends them to POKEY.

## On to the real thing

```sh
tools/accel check ../catch -i "10:F:3,40:R:30"   # is every color change on time?
tools/accel bench ../catch -i "10:F:3,40:R:30"   # does it fit in a frame?
tools/accel build ../catch                       # creates the .uf2
```

[Hardware](hardware.md) explains how to load it on the cartridge. The
[API reference](api.md) lists everything the library offers, and
[`examples/sky_clash`](../examples/sky_clash/main.c) shows a bigger game with its own 3D.
