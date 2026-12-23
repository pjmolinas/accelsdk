// catch - a complete little game: title, score, lives, sound. Built step by step in
// docs/tutorial.md.
#include "accel.h"
#include "accel_gfx.h"
#include "accel_pad.h"
#include "accel_snd.h"

enum { BACK, WHITE, YELLOW, RED, BROWN, GREEN };           // BACK is sky above, grass below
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

static const SndFx fx_miss = { .pitch = 100, .shape = SND_NOISE, .volume = 12, .slide = 3, .frames = 30 };

enum { GROUND = 160, FRUITS = 3, BASKET_Y = GROUND - 14 };
static struct { int x, y, speed; } fruit[FRUITS];          // y and speed in 1/16 of a row
static int playing, score, best, lives, basket_x, ticks;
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
    if (fruit[i].speed > 56) fruit[i].speed = 56;
}

static void start(void) {
    playing = 1;
    score = 0;
    lives = 3;
    basket_x = 66;
    for (int i = 0; i < FRUITS; i++) {
        drop(i);
        fruit[i].y -= i * 60 * 16;
    }
}

static void init(void) {
    gfx_mode(GFX_GR10);
    gfx_palette(colors, sizeof colors);
    for (int i = 1; i < 6; i++) gfx_split(i * 27, BACK, (uint8_t)(0x90 + 2 * i));   // dawn
    gfx_split(GROUND, BACK, 0xC6);                         // from here down it is grass
    snd_stop();
    playing = score = best = ticks = 0;
    clock_acc = 0;
}

static void step(void) {                                   // exactly 1/60 s of game
    ticks++;
    snd_tick();
    if (!playing) return;
    int held = pad_held(0);
    if (held & PAD_LEFT) basket_x -= 2;
    if (held & PAD_RIGHT) basket_x += 2;
    if (basket_x < 0) basket_x = 0;
    if (basket_x > GFX_W - 28) basket_x = GFX_W - 28;

    for (int i = 0; i < FRUITS; i++) {
        fruit[i].y += fruit[i].speed;
        int bottom = fruit[i].y / 16 + gfx_sprite_height(&apple);
        int center = fruit[i].x + 6;
        if (bottom >= BASKET_Y + 6 && bottom < BASKET_Y + 14 && center >= basket_x && center < basket_x + 28) {
            score++;
            if (score > best) best = score;
            snd_note(0, NOTE_C5 + score % 8, 10, 10);
            drop(i);
        } else if (bottom >= GROUND + 6) {
            snd_fx(1, &fx_miss);
            drop(i);
            if (--lives == 0) playing = 0;
        }
    }
}

static void update(const AccelInput *in, float dt) {
    pad_update(in);
    if (!playing && (pad_pressed(0) & (PAD_FIRE | PAD_START))) {
        seed += (unsigned)ticks;                           // depends on when you press: random enough
        start();
    }
    for (int n = pad_ticks(&clock_acc, dt); n > 0; n--) step();
}

static void render(uint8_t *win) {
    gfx_clear(BACK);
    for (int x = 0; x < GFX_W; x += 12) gfx_rect(x, GROUND + 4 + x % 5 * 4, 4, 3, GREEN);

    if (playing) {
        for (int i = 0; i < FRUITS; i++) gfx_sprite(&apple, fruit[i].x, fruit[i].y / 16, 0);
        gfx_sprite(&basket, basket_x, BASKET_Y, 0);
        gfx_number(4, 4, score, 3, WHITE);
        for (int i = 0; i < lives; i++) gfx_sprite(&apple, 144 - 16 * i, 4, 0);
    } else {
        gfx_text_ex(26, 36, "CATCH", YELLOW, 6, 8);
        gfx_sprite(&apple, 74, 86 + (ticks / 16 % 2), 0);
        if (ticks / 30 % 2) gfx_text_center(120, "PRESS FIRE", WHITE);
        gfx_text(4, 4, "BEST", WHITE);
        gfx_number(44, 4, best, 3, WHITE);
        if (score) {
            gfx_text(84, 4, "LAST", WHITE);
            gfx_number(124, 4, score, 3, WHITE);
        }
    }
    gfx_present(win);
    snd_present(win);
}

const AccelGame accel_game = { "Catch", init, update, render };
