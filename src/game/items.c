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

int shop_stage(int bells_taken) {
    return bells_taken < 3 ? 0 : bells_taken < 5 ? 1 : 2;
}

ShopGood shop_good(const Rom *rom, int shop, int stage, int place) {
    enum { BANK = 0, ITEMS = 0xC470, PRICES = 0xC4B8 };
    const unsigned at = (unsigned)((shop * SHOP_STAGES + stage) * SHOP_GOODS + place);
    return (ShopGood){ rom_byte(rom, BANK, ITEMS + at), rom_byte(rom, BANK, PRICES + at) };
}

int item_price(int item) {
    static const uint16_t price[ITEM_COUNT] = {
        [ITEM_CHAIN_HELMET] = 180, [ITEM_IRON_HELMET] = 300,
        [ITEM_SHIELD] = 180, [ITEM_LION_SHIELD] = 200, [ITEM_CURSED_SHIELD] = 180, /* like the real one, which it looks like */
        [ITEM_LEATHER_ARMOR] = 200, [ITEM_PLATE_ARMOR] = 310,
        [ITEM_SHORT_SWORD] = 200, [ITEM_NORMAL_SWORD] = 280,
        [ITEM_GLOVES] = 200, [ITEM_NORMAL_GLOVES] = 330,
        [ITEM_MAGIC_KEY] = 240, [ITEM_FIRE_MAGIC] = 140, [ITEM_HYPER_BOOTS] = 460, [ITEM_FIGURE] = 180,
        [ITEM_BLUE_CRYSTAL] = 90, [ITEM_GREEN_CRYSTAL] = 260, [ITEM_ORANGE_CRYSTAL] = 180, [ITEM_RED_CRYSTAL] = 150,
        [ITEM_BLUE_SCROLL] = 80, [ITEM_GREEN_SCROLL] = 240, [ITEM_ORANGE_SCROLL] = 200, [ITEM_RED_SCROLL] = 150,
        [ITEM_GREEN_NECKLACE] = 180, [ITEM_AGATE_NECKLACE] = 180, [ITEM_RED_NECKLACE] = 480,
        [ITEM_RED_DRINK] = 100, [ITEM_ORANGE_DRINK] = 140, [ITEM_GREEN_DRINK] = 200, [ITEM_BLUE_DRINK] = 220,
        [ITEM_MAGIC_MACE] = 300, [ITEM_EMPTY_CUP] = 300,
    };
    return item > ITEM_NONE && item < ITEM_COUNT ? price[item] : 0;
}

/* What the dungeons' merchants sell beside the original's goods, at prices like the
 * original's: nothing the shop has already, nor anything no shop ever sells, and gear of
 * the same tier as the other shops' at that stage. */
ShopGood shop_extra(int shop, int stage, int place) {
    static const ShopGood extra[SHOP_COUNT][SHOP_STAGES][SHOP_EXTRAS] = {
        { { { ITEM_LEATHER_ARMOR, 100 }, { ITEM_BLUE_SCROLL, 40 } }, { { ITEM_LION_SHIELD, 90 }, { ITEM_ORANGE_DRINK, 70 } }, { { ITEM_NORMAL_SWORD, 240 }, { ITEM_GREEN_DRINK, 99 } } },
        { { { ITEM_GLOVES, 100 }, { ITEM_BLUE_CRYSTAL, 45 } }, { { ITEM_IRON_HELMET, 150 }, { ITEM_RED_CRYSTAL, 80 } }, { { ITEM_IRON_HELMET, 150 }, { ITEM_RED_NECKLACE, 240 } } },
        { { { ITEM_SHIELD, 90 }, { ITEM_FIRE_MAGIC, 60 } }, { { ITEM_NORMAL_GLOVES, 180 }, { ITEM_BLUE_SCROLL, 40 } }, { { ITEM_NORMAL_GLOVES, 150 }, { ITEM_GREEN_CRYSTAL, 130 } } },
        { { { ITEM_LEATHER_ARMOR, 100 }, { ITEM_ORANGE_DRINK, 70 } }, { { ITEM_PLATE_ARMOR, 155 }, { ITEM_RED_SCROLL, 73 } }, { { ITEM_PLATE_ARMOR, 150 }, { ITEM_BLUE_DRINK, 95 } } },
        { { { ITEM_CHAIN_HELMET, 92 }, { ITEM_RED_CRYSTAL, 60 } }, { { ITEM_NORMAL_SWORD, 140 }, { ITEM_FIRE_MAGIC, 80 } }, { { ITEM_LION_SHIELD, 99 }, { ITEM_ORANGE_CRYSTAL, 90 } } },
        { { { ITEM_AGATE_NECKLACE, 90 }, { ITEM_FIRE_MAGIC, 60 } }, { { ITEM_MAGIC_KEY, 120 }, { ITEM_GREEN_DRINK, 99 } }, { { ITEM_HYPER_BOOTS, 232 }, { ITEM_BLUE_DRINK, 95 } } },
        { { { ITEM_LEATHER_ARMOR, 100 }, { ITEM_ORANGE_CRYSTAL, 90 } }, { { ITEM_PLATE_ARMOR, 155 }, { ITEM_GREEN_SCROLL, 123 } }, { { ITEM_IRON_HELMET, 150 }, { ITEM_RED_SCROLL, 73 } } },
        { { { ITEM_GLOVES, 100 }, { ITEM_RED_SCROLL, 73 } }, { { ITEM_NORMAL_SWORD, 140 }, { ITEM_BLUE_CRYSTAL, 45 } }, { { ITEM_MAGIC_MACE, 150 }, { ITEM_BLUE_DRINK, 95 } } },
    };
    return extra[shop][stage][place];
}
