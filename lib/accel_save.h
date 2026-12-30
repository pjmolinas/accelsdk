// accel_save.h - keeps data in the cartridge when the power goes off
//
// There are 16 slots of up to 4,084 bytes, in the last 64 KB of the first megabyte of flash:
// after the game and before the drive of the A8PicoCart multicart. Loading another .uf2 does
// not erase them, so put a number in your data that tells your game and its version.
//
//   typedef struct { uint32_t id; int best; } Record;
//   static Record rec = { 0x4D594731, 0 };
//   ...
//   Record r;
//   if (save_read(0, &r, sizeof r) && r.id == rec.id) rec = r;     // in init()
//   ...
//   save_write(0, &rec, sizeof rec);                               // on GAME OVER
//
// Writing stops the game for some 50 ms (the picture stays on the screen) and wears the flash
// a little: do it when something ends, never on every frame. On the PC ("tools/accel shot",
// "play") the slots last until the program ends.
#pragma once

#define SAVE_SLOTS 16
#define SAVE_MAX   4084

int save_write(int slot, const void *data, int size);   // 1 = written and verified
int save_read(int slot, void *data, int size);          // 1 = the slot has valid data of that size
void save_erase(int slot);
