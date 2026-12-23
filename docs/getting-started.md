# Getting started

The tools work in layers. Install only what you need for what you want to do, and use
`tools/accel doctor` at any time to see what is missing.

| To... | You need |
|---|---|
| Create a game and see frames (`new`, `shot`) | A C compiler, Python 3.8+ |
| Play on an emulated Atari (`play`, `check`) | + git, autoconf, automake, make, SDL2, pkg-config |
| Build for the cartridge (`build`) | + CMake, Arm GNU toolchain, Pico SDK 2.x |
| Load it over USB (`flash`) | + picotool |
| Measure speed without hardware (`bench`) | the build tools + Node.js 18+ |

It is developed on macOS and should work on Linux, though it has not been tested there. On
Windows, use WSL.

## 1. See a frame

```sh
tools/accel shot examples/hello
```

It prints the path of a PNG. The game ran on your computer for 60 frames, with memory error
checks, and the picture is what ANTIC would show. This is the fastest way to work on graphics.

## 2. Play

```sh
brew install autoconf automake pkg-config sdl2                                  # macOS
sudo apt install build-essential git autoconf automake pkg-config libsdl2-dev   # Debian, Ubuntu

tools/accel setup emulator      # once: downloads atari800 and builds it inside build/
tools/accel play examples/catch
```

Arrows move, Space is the trigger, Enter is START, Tab is SELECT, O is OPTION and Esc quits. The
second joystick is W A S D with F as the trigger.

## 3. Build for the cartridge

1. Install CMake and the [Arm GNU toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
   (the `arm-none-eabi` one), and add its `bin` folder to your `PATH`.
2. Get the Pico SDK and tell the tools where it is:

   ```sh
   git clone --depth 1 -b 2.1.1 https://github.com/raspberrypi/pico-sdk ~/pico-sdk
   git -C ~/pico-sdk submodule update --init --depth 1
   export PICO_SDK_PATH=~/pico-sdk
   ```

3. Build:

   ```sh
   tools/accel build examples/catch
   ```

The result is `examples/catch/build/catch-a8picocart.uf2`. For other boards add `-b pico2` or
`-b accel_pcb`. **Read [Hardware](hardware.md) before you flash**: the wrong board's firmware can
make two outputs fight each other.

## 4. Your own game

```sh
tools/accel new ../my_game
```

A game is a folder with `.c` files (at the top level or in `src/`), and exactly one of them
defines `accel_game`. There are no project files to maintain. Go on with the
[tutorial](tutorial.md).

If you prefer your own CMake project, `cmake/accel_sdk.cmake` shows at the top how to use it.
