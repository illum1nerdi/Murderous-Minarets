/* The pictures of menu_armory.c, made by tools/art/menus.py and tools/art/merchant.py. */
#pragma once
#include "items.h"

typedef struct {
    uint8_t palette;
    uint16_t tile[4]; /* upper left, upper right, lower left, lower right */
} MenuIcon;

enum { MERCHANT_COLORS = 7 };

extern const uint8_t menu_palette[6][4];
extern const uint16_t menu_armory_name[30 * 32], menu_counter_name[30 * 32]; /* tiles with nothing filled in */
extern const uint8_t menu_armory_block[30 * 32], menu_counter_block[30 * 32]; /* and the palette of each */
extern const uint16_t menu_font[2][96]; /* white, and gold for names; from the space on, as in ASCII */
extern const MenuIcon menu_icon[ITEM_COUNT];
extern const uint16_t menu_prince[14 * 8]; /* his face, horns, hands and belt, as sprites in palette 1 */
extern const uint16_t menu_bracket; /* the upper left corner of the highlight */
extern const uint8_t menu_tile[][16];

extern const uint8_t merchant_color[MERCHANT_COLORS]; /* the first is see-through */
extern const char merchant_change[2][32][17]; /* digits to add to the original's colors; see the tool */
