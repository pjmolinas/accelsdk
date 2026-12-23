# Protocol, version 3

This is how the two machines work together. Games that use the library do not need it. Read it to
drive ANTIC yourself or to change the core.

```
Atari 800XL (fixed BIOS)                     Pico (cartridge)
------------------------                     ----------------
ANTIC <- display list and screen by DMA ---- core 0: serves the bus cycle by cycle
VBI   -> joysticks, console, key --------->  registers $D501-$D504
VBI   -> if $D508 = 1, writes $D500 ------>  swaps the two windows
VBI   <- sound, 9 colors, width, PRIOR, CHBASE
DLI   <- 9 colors and CHBASE for each band
                                             core 1: update + render into the back window
```

The 6502 never copies any part of the picture. Display list, colors and sound travel inside the
window, so they always change together with the image.

## The window: `$A000-$BFFF`

There are two windows of 8 KB. The Atari sees the *front* one, while the game writes the *back* one.

| Atari | Offset | Contents |
|---|---|---|
| `$A000-$BCFF` | `WIN_FREE` | 7,424 bytes for the game: screen memory, character sets, DLI code |
| `$BD00-$BDFF` | `WIN_DL` | Display list. SDLSTL always points here |
| `$BE00-$BEFF` | `WIN_PAGE` | Frame page |
| `$BF00-$BFFF` | `WIN_BIOS` | BIOS and cartridge header. Read only |

- A display list must end with `$41` (JVB) back to `$BD00`.
- ANTIC cannot cross a 4 KB boundary while it reads a line: use an LMS at `$B000`. The library puts
  the image at `$A010` so that row 102 starts exactly there.
- A back window still holds the frame from two swaps ago. Write everything you use.

## Frame page

| Offset | Name | Contents |
|---|---|---|
| `$00-$08` | `PG_AUDIO` | AUDF1, AUDC1 ... AUDF4, AUDC4, AUDCTL |
| `$10-$18` | `PG_COLOR` | COLPM0-3, COLPF0-3, COLBK: the colors at the top of the screen |
| `$19` | `PG_DMACTL` | SDMCTL: `$21` narrow, `$22` normal, `$23` wide playfield |
| `$1A` | `PG_PRIOR` | GPRIOR. Bits 6-7 choose the GTIA mode: `$80` is GR.10 |
| `$1B` | `PG_CHBASE` | CHBAS. `$E0` is the character set in ROM |
| `$1E-$1F` | `PG_DLIVEC` | Address of your own DLI code, or 0 to use the tables |
| `$20-$2F` | `DLI_TAB_BK` | COLBK for each DLI |
| `$30-$6F` | `DLI_TAB_PF(0..3)` | COLPF0-3 for each DLI |
| `$70-$AF` | `DLI_TAB_PM(0..3)` | COLPM0-3 for each DLI |
| `$B0-$BF` | `DLI_TAB_CHBASE` | CHBASE for each DLI |

Leave the remaining bytes at 0.

### Table DLIs

Set bit 7 on a display list instruction to get a DLI on its last line. The BIOS takes the next entry
of every table, up to 16 per frame, waits for WSYNC and writes, in this order: COLBK, COLPM0,
COLPF0, COLPF1, COLPF2, COLPF3, COLPM1, COLPM2, COLPM3 and CHBASE. In a 40 byte wide bitmap mode the
first four arrive before the line becomes visible. In GR.10 the border and blank lines show COLPM0,
not COLBK.

### Your own DLI code

If the high byte of `PG_DLIVEC` is not 0, the DLIs of that frame run the 6502 code at that address,
which the game wrote into the free area. It can change colors on every line or use player graphics.
The code must:

- save and restore A, X and Y, and end with RTI,
- finish before scan line 248,
- make at most six register writes per line. More than that arrive late.

## Registers: `$D5xx`

| Address | | |
|---|---|---|
| `$D500` | W | Swap windows, if a frame is ready |
| `$D501`, `$D502` | W | Joysticks 0 and 1: bits 0-3 STICK, bit 4 STRIG (0 = pressed) |
| `$D503` | W | CONSOL: START, SELECT and OPTION in bits 0-2 (0 = pressed) |
| `$D504` | W | Keyboard code (`CH`), or `$FF`. The Pico keeps the last key until the next frame |
| `$D508` | R | Bit 0: a frame is ready |
| `$D509` | R | Protocol version: 3 |

Any other read returns `$FF`.

## Example without the library

A text screen with the characters in the Atari's ROM:

```c
static void render(uint8_t *win) {
    static const uint8_t dl[] = {
        0x70, 0x70, 0x70,                                                // 24 blank lines
        0x42, ATARI_ADDR(WIN_FREE) & 0xFF, ATARI_ADDR(WIN_FREE) >> 8,    // GR.0 line at $A000
        0x41, ATARI_ADDR(WIN_DL) & 0xFF, ATARI_ADDR(WIN_DL) >> 8,        // wait for the VBI
    };
    memcpy(win + WIN_DL, dl, sizeof dl);
    memset(win + WIN_FREE, 0, 40);
    const char *text = "RAW ANTIC";
    for (int i = 0; text[i]; i++) win[WIN_FREE + i] = (uint8_t)(text[i] - 32);   // screen codes
    uint8_t *pg = win + WIN_PAGE;
    memset(pg, 0, 256);
    pg[PG_COLOR + C_PF1] = 0x0E;
    pg[PG_COLOR + C_PF2] = 0x94;
    pg[PG_DMACTL] = 0x22;
    pg[PG_CHBASE] = 0xE0;
}
```

## Changing the protocol

`ACCEL_PROTOCOL_VERSION` is stored in the core and checked by the BIOS, which turns the background
yellow if they differ. The BIOS and the core travel in the same `.uf2`, so they always match, but a
change also affects `core/bios.s`, `core/main.c`, `emulator/cart.c` and `host/preview.h`. After you
edit the BIOS, run `tools/build_bios.sh` (requires [cc65](https://cc65.github.io)).
