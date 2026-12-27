#include "items.h"

int shop_stage(int bells_burned) {
    return bells_burned < 3 ? 0 : bells_burned < 5 ? 1 : 2;
}

ShopGood shop_good(const Rom *rom, int shop, int stage, int place) {
    enum { BANK = 0, ITEMS = 0xC470, PRICES = 0xC4B8 };
    const unsigned at = (unsigned)((shop * SHOP_STAGES + stage) * SHOP_GOODS + place);
    return (ShopGood){ rom_byte(rom, BANK, ITEMS + at), rom_byte(rom, BANK, PRICES + at) };
}
