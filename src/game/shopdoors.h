/* Two doorways of our own in the castle, under a SHOP board. They lead to the merchants who, in
 * the original, stand behind the entrances of Dungeons 3 and 8 until all seven bells are burned. */
#pragma once
#include "links.h"
#include "render.h"

typedef struct {
    uint8_t room, screen;
    uint8_t col, row; /* its upper left tile on that screen; it is 4 tiles wide and 6 high */
    uint8_t shop;     /* the room it leads to */
    uint8_t link;     /* the original's record for the way in */
} ShopDoor;

enum { SHOP_DOORS = 2, SHOP_DOOR_COLS = 4, SHOP_DOOR_ROWS = 6 };
extern const ShopDoor shop_doors[SHOP_DOORS];

/* Builds the doorway into the room just loaded, if it has one. */
void shop_door_build(Game *game, const Rom *rom);

/* Where he goes from the doorway he stands in, or from the shop behind one. False if neither. */
bool shop_door_exit(const Game *game, const Rom *rom, Warp *warp);

/* The board, the curtain and the mat, over the room's picture. */
void render_shop_door(const Game *game, uint8_t out[VIEW_H][VIEW_W]);
