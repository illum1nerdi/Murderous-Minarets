/* Reads the original game's data straight out of the player's own ROM image.
 * Nothing from the ROM is stored in this repository or in the built program. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { ROM_PRG_SIZE = 0x20000, ROM_BANK_SIZE = 0x8000, CHR_SIZE = 0x2000 };

/* The Japanese release is called Mashou. */
typedef enum { ROM_USA, ROM_JAPAN } RomRelease;

typedef struct Rom {
    uint8_t release; /* RomRelease */
    uint8_t prg[ROM_PRG_SIZE];
} Rom;

/* Accepts the 128 KiB image of either release with its 16-byte header. */
bool rom_load(Rom *rom, const uint8_t *image, size_t size, const char **error);

/* A byte / little-endian word at a CPU address (0x8000-0xFFFF) in a 32 KiB bank. All
 * addresses are the USA release's. The Japanese one has much of bank 0 a little lower,
 * which these make up for. */
uint8_t rom_byte(const Rom *rom, int bank, unsigned addr);
unsigned rom_word(const Rom *rom, int bank, unsigned addr);

/* A pointer that is stored in bank 0 and leads into it, as an address for these. */
unsigned rom_pointer(const Rom *rom, unsigned addr);

/* Expands one compressed pattern list into pattern memory. */
void rom_unpack_tiles(const Rom *rom, int bank, unsigned list, uint8_t chr[CHR_SIZE]);
