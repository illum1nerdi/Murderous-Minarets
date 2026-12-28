#include "rom.h"

#include <string.h>

static const uint32_t release_hash[] = { [ROM_USA] = 0xF4DAD166u, [ROM_JAPAN] = 0xA2E4208Fu };

bool rom_load(Rom *rom, const uint8_t *image, size_t size, const char **error) {
    if (size != 16 + ROM_PRG_SIZE || memcmp(image, "NES\x1A", 4) != 0) {
        *error = "This is not the ROM of Deadly Towers, which is a .nes file of 128 KiB.";
        return false;
    }
    /* FNV-1a over the program data tells the releases apart. */
    uint32_t hash = 2166136261u;
    for (size_t i = 16; i < size; i++) hash = (hash ^ image[i]) * 16777619u;
    int release = ROM_USA;
    while (release <= ROM_JAPAN && release_hash[release] != hash) release++;
    if (release > ROM_JAPAN) {
        *error = "This is an NES game, but not the USA or Japanese release of Deadly Towers, or it was changed.";
        return false;
    }
    rom->release = (uint8_t)release;
    memcpy(rom->prg, image + 16, ROM_PRG_SIZE);
    return true;
}

/* How much lower the Japanese release has what lies below each address in bank 0, down to
 * the entry before. From A2E1 to A556 each has the texts of its own title, so title.c knows
 * where they are in both. */
typedef struct { unsigned end, lower; } Shift;
static const Shift japan[] = { { 0xA556, 0 }, { 0xE5CB, 66 }, { 0xF2C0, 76 }, { 0xF576, 75 }, { 0xFBEC, 102 }, { 0x10000, 0 } };

uint8_t rom_byte(const Rom *rom, int bank, unsigned addr) {
    if (rom->release == ROM_JAPAN && bank == 0) {
        const Shift *s = japan;
        while ((addr & 0xFFFF) >= s->end) s++;
        addr -= s->lower;
    }
    return rom->prg[(size_t)bank * ROM_BANK_SIZE + (addr & 0x7FFF)];
}

unsigned rom_word(const Rom *rom, int bank, unsigned addr) {
    return rom_byte(rom, bank, addr) | (unsigned)rom_byte(rom, bank, addr + 1) << 8;
}

unsigned rom_pointer(const Rom *rom, unsigned addr) {
    const unsigned to = rom_word(rom, 0, addr);
    if (rom->release != ROM_JAPAN) return to;
    const Shift *s = japan;
    while (to + s->lower >= s->end) s++;
    return to + s->lower;
}

/* Format: destination address (high, low), then bytes. In the background bank
 * A9 stands for eight zeros. AA 55 ends the list; any other AA is literal. */
void rom_unpack_tiles(const Rom *rom, int bank, unsigned list, uint8_t chr[CHR_SIZE]) {
    const bool zero_runs = bank == 3;
    unsigned dest = (unsigned)rom_byte(rom, bank, list) << 8 | rom_byte(rom, bank, list + 1);
    list += 2;
    while (list <= 0xFFFF && dest < CHR_SIZE) {
        uint8_t value = rom_byte(rom, bank, list++);
        if (value == 0xAA) {
            if (rom_byte(rom, bank, list) == 0x55) return;
            chr[dest++] = value;
            continue; /* the byte after AA is an ordinary value or run */
        }
        if (zero_runs && value == 0xA9) {
            for (int i = 0; i < 8 && dest < CHR_SIZE; i++) chr[dest++] = 0;
        } else {
            chr[dest++] = value;
        }
    }
}
