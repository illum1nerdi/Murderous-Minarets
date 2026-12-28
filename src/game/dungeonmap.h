/* The full-screen map of the dungeon he is in: all 16 by 16 cells, as on the minimap. */
#pragma once
#include "render.h"

/* In a dungeon or one of its shops, where there is a map to show. */
bool in_dungeon(const Game *game);

/* The little pictures, 8x8, which the map of the castle and the towers has too. */
typedef enum { PIN_NONE, PIN_YOU, PIN_SHOP, PIN_DUNGEON, PIN_COUNT } Pin;
void draw_pin(Pin pin, int x, int y, uint8_t out[VIEW_H][VIEW_W]);

/* clock makes the marker for the prince blink. */
void render_dungeonmap(const Game *game, unsigned clock, uint8_t out[VIEW_H][VIEW_W]);

/* The Orange Crystal's arrow on it, as on the minimap. */
void draw_dungeon_way(const Game *game, unsigned clock, uint8_t out[VIEW_H][VIEW_W]);

/* The panel beside it. */
enum { DUNGEONMAP_PANEL_X = 208 };
