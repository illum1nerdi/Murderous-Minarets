/* Reads the original game's data straight out of the player's own ROM image.
 * Nothing from the ROM is stored in this repository or in the built program. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { ROM_PRG_SIZE = 0x20000, ROM_BANK_SIZE = 0x8000, CHR_SIZE = 0x2000 };

typedef struct Rom {
    uint8_t prg[ROM_PRG_SIZE];
} Rom;

/* Accepts the 128 KiB USA cartridge image with its 16-byte header. */
bool rom_load(Rom *rom, const uint8_t *image, size_t size, const char **error);

/* A byte / little-endian word at a CPU address (0x8000-0xFFFF) in a 32 KiB bank. */
uint8_t rom_byte(const Rom *rom, int bank, unsigned addr);
unsigned rom_word(const Rom *rom, int bank, unsigned addr);

/* Expands one compressed pattern list into pattern memory. */
void rom_unpack_tiles(const Rom *rom, int bank, unsigned list, uint8_t chr[CHR_SIZE]);
