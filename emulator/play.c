// SPDX-License-Identifier: GPL-2.0-or-later   (links with atari800, see README.md)
// play.c - play the game on an emulated Atari 800XL. usage: play <palette.act> [-s] [render_us]
//
//   Joystick 1   arrows, trigger Space, Ctrl or X        Enter  START
//   Joystick 2   W A S D, trigger F                      Tab    SELECT
//   Esc          quit                                    O, Z   OPTION
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "emu.h"
#include "colours.h"

#define W 336
#define H 224
#define W_TV (W * 6 / 7)       // on an NTSC TV a high resolution pixel is 6/7 as wide as it is tall

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    int sound = 1;
    for (int i = 2; i < argc; i++)
        if (!strcmp(argv[i], "-s")) sound = 0; else cart_render_us = atoi(argv[i]);
    if (!emu_start(argv[1])) return 1;
    if (SDL_Init(SDL_INIT_VIDEO | (sound ? SDL_INIT_AUDIO : 0)) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_Window *win = SDL_CreateWindow(accel_game.name, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       W_TV * 3, H * 3, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer *ren = win ? SDL_CreateRenderer(win, -1, 0) : NULL;
    if (!ren) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_RenderSetLogicalSize(ren, W_TV, H);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, W, H);

    SDL_AudioDeviceID dev = 0;
    int bps = libatari800_get_sound_sample_size(), channels = libatari800_get_num_sound_channels();
    int hz = libatari800_get_sound_frequency();
    if (sound) {
        SDL_AudioSpec want = { .freq = hz, .format = bps == 2 ? AUDIO_S16SYS : AUDIO_U8,
                               .channels = (Uint8)channels, .samples = 1024 };
        dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
        if (dev) SDL_PauseAudioDevice(dev, 0); else fprintf(stderr, "no sound: %s\n", SDL_GetError());
    }

    uint32_t pal[256];
    for (int c = 0; c < 256; c++)
        pal[c] = 0xFF000000u | (uint32_t)Colours_GetR(c) << 16 | (uint32_t)Colours_GetG(c) << 8 | (uint32_t)Colours_GetB(c);

    input_template_t in;
    libatari800_clear_input_array(&in);
    const double frame_s = 1.0 / 59.9227;                       // NTSC
    double t_next = (double)SDL_GetPerformanceCounter() / SDL_GetPerformanceFrequency();
    static uint32_t px[W * H];
    for (int running = 1, n = 1; running; n++) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) running = 0;
        const Uint8 *k = SDL_GetKeyboardState(NULL);
        in.joy0 = (UBYTE)(k[SDL_SCANCODE_UP] | k[SDL_SCANCODE_DOWN] << 1 | k[SDL_SCANCODE_LEFT] << 2 | k[SDL_SCANCODE_RIGHT] << 3);
        in.trig0 = k[SDL_SCANCODE_SPACE] | k[SDL_SCANCODE_LCTRL] | k[SDL_SCANCODE_RCTRL] | k[SDL_SCANCODE_X];
        in.joy1 = (UBYTE)(k[SDL_SCANCODE_W] | k[SDL_SCANCODE_S] << 1 | k[SDL_SCANCODE_A] << 2 | k[SDL_SCANCODE_D] << 3);
        in.trig1 = k[SDL_SCANCODE_F];
        in.start = k[SDL_SCANCODE_RETURN];
        in.select = k[SDL_SCANCODE_TAB];
        in.option = k[SDL_SCANCODE_O] | k[SDL_SCANCODE_Z];

        cart_poll();
        libatari800_next_frame(&in);

        const UBYTE *s = libatari800_get_screen_ptr();
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) px[y * W + x] = pal[s[(y + 8) * 384 + x + 24]];
        SDL_UpdateTexture(tex, NULL, px, W * 4);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        if (dev) {
            // if sound falls behind, drop it instead of accumulating delay
            if (SDL_GetQueuedAudioSize(dev) > (Uint32)(hz * bps * channels / 5)) SDL_ClearQueuedAudio(dev);
            SDL_QueueAudio(dev, libatari800_get_sound_buffer(), (Uint32)libatari800_get_sound_buffer_len());
        }
        if (n % 60 == 0) {
            char t[128];
            snprintf(t, sizeof t, "%s - %d fps", accel_game.name, cart_fps());
            SDL_SetWindowTitle(win, t);
        }
        t_next += frame_s;
        double t = (double)SDL_GetPerformanceCounter() / SDL_GetPerformanceFrequency();
        if (t_next > t) SDL_Delay((Uint32)((t_next - t) * 1000.0));
        else if (t - t_next > 0.25) t_next = t;                 // lost the pace: do not catch up
    }
    libatari800_exit();
    SDL_Quit();
    return 0;
}
