/* The pictures of menu_ledger.c, made by tools/art/menus.py and tools/art/merchant.py. */
#pragma once
#include "items.h"

typedef struct {
    uint8_t palette;
    uint16_t tile[4]; /* upper left, upper right, lower left, lower right */
} MenuIcon;

enum { MERCHANT_COLORS = 7 };

extern const uint8_t menu_palette[5][4];
extern const uint16_t menu_ledger_name[30 * 32], menu_counter_name[30 * 32], menu_long_counter_name[30 * 32], menu_plain_name[30 * 32]; /* tiles with nothing filled in */
extern const uint8_t menu_ledger_block[30 * 32], menu_counter_block[30 * 32], menu_long_counter_block[30 * 32], menu_plain_block[30 * 32]; /* and the palette of each */
extern const uint16_t menu_font[3][96]; /* white, gold for names, and dim; from the space on, as in ASCII */
extern const uint16_t menu_tabs[4][2][3 * 32]; /* the pause screen's row of buttons: by the chosen one, and whether the highlight is there */
extern const MenuIcon menu_icon[ITEM_COUNT];
extern const uint16_t menu_gauge[3][9]; /* left end, middle, right end; by pixels lit; in palette 1 */
extern const uint16_t menu_bell[3][3]; /* by state: a whole bell and the two halves of the next; in palette 1 */
extern const uint16_t menu_flame[2][4]; /* a torch's flame, in palette 1; tiles as in MenuIcon */
extern const uint16_t menu_bracket; /* the upper left corner of the highlight */
extern const uint8_t menu_tile[][16];

extern const uint8_t merchant_color[MERCHANT_COLORS]; /* the first is see-through */
extern const char merchant_change[2][32][17]; /* digits to add to the original's colors; see the tool */
