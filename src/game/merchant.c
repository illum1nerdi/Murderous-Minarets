#include "merchant.h"

#include "changes.h"
#include "inventory.h"

#include <stdlib.h>

enum {
    CLOTH = 0xFF, CLOTH_ROW = 18, CLOTH_COL = 9, CLOTH_ROWS = 4, CLOTH_COLS = 13, /* tiles */
    BLOCK = 16, FEET_Y = MERCHANT_Y + BLOCK /* his lower half, as the prince's y is his own */
};

void merchant_clear_floor(Game *g) {
    static const uint8_t stones[4] = { 0x5C, 0x5E, 0x5D, 0x5F }; /* the floor's own, mixed as around the cloth */
    if (shop_here(g) < 0 || !change_on(g, CHANGE_SHOP_FLOOR)) return;
    Room *room = &g->room;
    for (int row = CLOTH_ROW; row < CLOTH_ROW + CLOTH_ROWS; row++)
        for (int col = CLOTH_COL; col < CLOTH_COL + CLOTH_COLS; col++) {
            if (room->tile[row][col] == CLOTH) room->tile[row][col] = stones[(row * 5 + col * 3 + row * col / 3) & 3];
            room->palette_of[row / 2][col / 2] = room->palette_of[CLOTH_ROW / 2][CLOTH_COL / 2];
        }
}

bool merchant_alone(const Game *g) {
    return shop_here(g) >= 0 && g->room.tile[CLOTH_ROW][CLOTH_COL] != CLOTH;
}

/* Only steps toward him are stopped, and he is a little narrower for one that would brush
 * past, so the prince can't get caught on him. */
bool merchant_blocks(const Game *g, int right, int down) {
    enum { WIDE = 14, NARROW = 10 };
    if (!merchant_alone(g)) return false;
    const int dx = g->x - MERCHANT_X, dy = g->y - FEET_Y;
    const bool toward_x = right * dx < 0, toward_y = down * dy < 0;
    return (toward_x && abs(dx) <= WIDE && abs(dy) < NARROW) || (toward_y && abs(dy) <= WIDE && abs(dx) < NARROW);
}

bool merchant_near(const Game *g) {
    enum { NEAR_X = BLOCK * 2, NEAR_Y = BLOCK * 3 / 2 }; /* not as far as the foot of the ladder */
    if (!merchant_alone(g)) return shop_here(g) >= 0;
    return abs(g->x - MERCHANT_X) <= NEAR_X && abs(g->y - FEET_Y) <= NEAR_Y;
}

bool merchant_behind(const Game *g) {
    return merchant_alone(g) && g->y > FEET_Y;
}
