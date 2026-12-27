/* The rooms in the new graphics: the original's own tiles, repainted with more colors,
 * lit edges and shadows. They are painted from the player's ROM while the game runs, so
 * none of them are stored here. Every 8x8 tile uses black and one of four palettes of
 * three colors, which the NES can show with the MMC5 cartridge chip. */
#pragma once
#include "render.h"

typedef uint8_t SceneryScreen[SCREEN_ROWS * 8][VIEW_W];

/* One screen of the room as NES colors, or NULL where there is no new picture. The clock
 * picks one of the pictures that make water and fire move. The result is kept until the
 * room changes, so asking again costs little. */
const SceneryScreen *scenery_screen(const Room *room, int screen, uint8_t clock);
