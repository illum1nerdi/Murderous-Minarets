/* The rooms in the new graphics: old stone in the dark, lit by torches. Their shapes come
 * from the player's ROM while the game runs; the stones and the furniture laid over them
 * are in scenery_art.c. Every 8x8 tile uses black and one of four palettes of three
 * colors, which the NES can show with the MMC5 cartridge chip. */
#pragma once
#include "render.h"

typedef Color SceneryScreen[SCREEN_ROWS * 8][VIEW_W];

/* One screen of the room as NES colors, or with rich in the colors of the 16-bit graphics
 * (rich_room.h); NULL where there is no new picture. The clock picks one of the pictures that make fire and water move. The result is kept until the
 * room changes, so asking again costs little. */
const SceneryScreen *scenery_screen(const Room *room, int screen, uint8_t clock, bool rich);

/* Whether the original's flashing colors reach a tile of the picture asked for last. In the
 * courtyard only the grass flashes, not what stands on it. */
bool scenery_flashes(int screen, int row, int col);
