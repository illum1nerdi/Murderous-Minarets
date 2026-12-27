/* The pictures of menu_ledger.c, made by tools/art/menus.py and tools/art/merchant.py. */
#pragma once
#include "items.h"

typedef struct {
    uint8_t palette;
    uint16_t tile[4]; /* upper left, upper right, lower left, lower right */
} MenuIcon;

typedef struct {
    uint16_t cell, tile; /* the place on the screen, by rows of 32 */
} MenuCell;

enum { MERCHANT_COLORS = 7 };

extern const uint8_t menu_palette[5][4];
extern const uint16_t menu_ledger_name[30 * 32], menu_shop_name[30 * 32]; /* tiles with nothing filled in */
extern const uint8_t menu_ledger_block[30 * 32], menu_shop_block[30 * 32]; /* and the palette of each */
extern const uint16_t menu_font[3][96]; /* white, white and gold for names, and gold; from the space on, as in ASCII */
extern const MenuIcon menu_icon[ITEM_COUNT];
extern const uint16_t menu_gauge[3][9]; /* left end, middle, right end; by pixels lit; in palette 1 */
extern const uint16_t menu_bell[3][3]; /* by state: a whole bell and the two halves of the next; in palette 1 */
extern const MenuCell menu_wink[], menu_beard[], menu_wink_beard[]; /* the merchant's closed eyes, and his sprites with open and closed eyes; in palette 1 */
extern const int menu_wink_count, menu_beard_count;
extern const uint16_t menu_bracket; /* the upper left corner of the highlight */
extern const uint8_t menu_tile[][16];

extern const uint8_t merchant_color[MERCHANT_COLORS]; /* the first is see-through */
extern const char merchant_change[2][32][17]; /* digits to add to the original's colors; see the tool */
