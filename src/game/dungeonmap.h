/* The full-screen map of the dungeon he is in: all 16 by 16 cells, as on the minimap. */
#pragma once
#include "render.h"

/* In a dungeon or one of its shops, where there is a map to show. */
bool in_dungeon(const Game *game);

/* clock makes the marker for the prince blink. */
void render_dungeonmap(const Game *game, unsigned clock, uint8_t out[VIEW_H][VIEW_W]);
