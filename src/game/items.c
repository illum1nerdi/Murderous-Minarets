#include "items.h"

int item_defense(const Rom *rom, int helmet, int shield, int armor) {
    enum { BANK = 0, DEFENSE = 0xF07C };
    const unsigned h = helmet ? (unsigned)(helmet - ITEM_CHAIN_HELMET + 1) : 0;
    const unsigned s = shield && shield != ITEM_CURSED_SHIELD ? (unsigned)(shield - ITEM_SHIELD + 1) : 0;
    const unsigned a = armor ? (unsigned)(armor - ITEM_LEATHER_ARMOR + 1) : 0;
    return rom_byte(rom, BANK, DEFENSE + h * 16 + s * 4 + a);
}

int sword_strength(const Rom *rom, int kind) {
    enum { BANK = 1, STRENGTH = 0xD257 };
    return rom_byte(rom, BANK, STRENGTH + (unsigned)kind);
}

int shop_stage(int bells_burned) {
    return bells_burned < 3 ? 0 : bells_burned < 5 ? 1 : 2;
}

ShopGood shop_good(const Rom *rom, int shop, int stage, int place) {
    enum { BANK = 0, ITEMS = 0xC470, PRICES = 0xC4B8 };
    const unsigned at = (unsigned)((shop * SHOP_STAGES + stage) * SHOP_GOODS + place);
    return (ShopGood){ rom_byte(rom, BANK, ITEMS + at), rom_byte(rom, BANK, PRICES + at) };
}
