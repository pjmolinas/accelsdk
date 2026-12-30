// accel_save.c - see accel_save.h
#include "accel_save.h"
#include <stdint.h>
#include <string.h>
#include "accel.h"

#define SLOT_SIZE 4096                         // one flash sector
#define PAGE      256
#define SAVE_AT   (0x100000 - SAVE_SLOTS * SLOT_SIZE)
#define MAGIC     0x56415341u                  // "ASAV"

typedef struct { uint32_t magic, size, crc; } Header;
_Static_assert(sizeof(Header) + SAVE_MAX == SLOT_SIZE, "slot size");

#ifdef PICO_ON_DEVICE
#include "pico/bootrom.h"
#include "hardware/sync.h"
#include "hardware/regs/addressmap.h"
static const uint8_t *slot_at(int slot) { return (const uint8_t *)XIP_BASE + SAVE_AT + slot * SLOT_SIZE; }

// Erases the sector (page = NULL) or writes a page, which must be in RAM. While it works the
// flash cannot be read. That does not matter to core 0: the bus loop runs from RAM.
static void __attribute__((noinline)) flash(uint32_t at, const uint8_t *page) {
    static uint32_t boot2[64];                 // the second stage boot turns reading on again
    void (*connect)(void) = (void (*)(void))rom_func_lookup_inline(ROM_FUNC_CONNECT_INTERNAL_FLASH);
    void (*exit_xip)(void) = (void (*)(void))rom_func_lookup_inline(ROM_FUNC_FLASH_EXIT_XIP);
    void (*erase)(uint32_t, size_t, uint32_t, uint8_t) =
        (void (*)(uint32_t, size_t, uint32_t, uint8_t))rom_func_lookup_inline(ROM_FUNC_FLASH_RANGE_ERASE);
    void (*program)(uint32_t, const uint8_t *, size_t) =
        (void (*)(uint32_t, const uint8_t *, size_t))rom_func_lookup_inline(ROM_FUNC_FLASH_RANGE_PROGRAM);
    void (*flush)(void) = (void (*)(void))rom_func_lookup_inline(ROM_FUNC_FLASH_FLUSH_CACHE);
    const volatile uint32_t *from = (const volatile uint32_t *)XIP_BASE;
    for (int i = 0; i < 64; i++) boot2[i] = from[i];
    uint32_t irq = save_and_disable_interrupts();
    __compiler_memory_barrier();
    connect();
    exit_xip();
    if (page) program(at, page, PAGE); else erase(at, SLOT_SIZE, 1u << 16, 0xD8);
    flush();
    ((void (*)(void))((uintptr_t)boot2 + 1))();
    __compiler_memory_barrier();
    restore_interrupts(irq);
}
static int room(void) {                        // the firmware does not reach the slots
    extern char __flash_binary_end;
    return (uintptr_t)&__flash_binary_end <= XIP_BASE + SAVE_AT;
}
#else
static uint8_t disk[SAVE_SLOTS * SLOT_SIZE];
static const uint8_t *slot_at(int slot) { return disk + slot * SLOT_SIZE; }
static void flash(uint32_t at, const uint8_t *page) {
    if (page) memcpy(disk + (at - SAVE_AT), page, PAGE); else memset(disk + (at - SAVE_AT), 0xFF, SLOT_SIZE);
}
static int room(void) { return 1; }
#endif

static uint32_t crc32(const uint8_t *p, int n) {
    uint32_t c = ~0u;
    while (n--) {
        c ^= *p++;
        for (int b = 0; b < 8; b++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}
static int valid(int slot, int size) {
    Header h;
    if (slot < 0 || slot >= SAVE_SLOTS || size < 1 || size > SAVE_MAX) return 0;
    memcpy(&h, slot_at(slot), sizeof h);
    return h.magic == MAGIC && h.size == (uint32_t)size && h.crc == crc32(slot_at(slot) + sizeof h, size);
}
int save_read(int slot, void *data, int size) {
    if (!valid(slot, size)) return 0;
    memcpy(data, slot_at(slot) + sizeof(Header), (size_t)size);
    return 1;
}
int save_write(int slot, const void *data, int size) {
    if (slot < 0 || slot >= SAVE_SLOTS || size < 1 || size > SAVE_MAX || !room()) return 0;
    const uint8_t *from = data;
    if (valid(slot, size) && !memcmp(slot_at(slot) + sizeof(Header), from, (size_t)size)) return 1;   // already there
    static uint8_t page[PAGE];
    Header h = { MAGIC, (uint32_t)size, crc32(from, size) };
    uint32_t at = (uint32_t)(SAVE_AT + slot * SLOT_SIZE);
    flash(at, NULL);
    int used = sizeof h;
    memcpy(page, &h, sizeof h);
    for (int done = 0; done < size; at += PAGE, used = 0) {
        int n = size - done < PAGE - used ? size - done : PAGE - used;
        memcpy(page + used, from + done, (size_t)n);
        memset(page + used + n, 0xFF, (size_t)(PAGE - used - n));
        flash(at, page);
        done += n;
    }
    return valid(slot, size) && !memcmp(slot_at(slot) + sizeof(Header), from, (size_t)size);
}
void save_erase(int slot) {
    if (slot >= 0 && slot < SAVE_SLOTS && room()) flash((uint32_t)(SAVE_AT + slot * SLOT_SIZE), NULL);
}
