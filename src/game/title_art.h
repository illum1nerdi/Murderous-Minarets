/* The picture behind the title in the NES's own form, made by tools/art/title.py. */
#pragma once
#include <stdint.h>

enum {
    TITLE_BANDS = 3, TITLE_COLS = 32, TITLE_ROWS = 27, TITLE_WATER_ROW = 23, TITLE_FRAMES = 4,
    /* The whole picture, then the rows from the water down for each further frame of it. */
    TITLE_CELLS = TITLE_COLS * (TITLE_ROWS + (TITLE_FRAMES - 1) * (TITLE_ROWS - TITLE_WATER_ROW))
};

/* The palettes change on the way down: before row 12 and before the water. */
extern const uint8_t title_palette[TITLE_BANDS][4][3];
extern const uint16_t title_cell[TITLE_CELLS]; /* the tile, and its palette in the top two bits */
extern const uint8_t title_tile[][16];
