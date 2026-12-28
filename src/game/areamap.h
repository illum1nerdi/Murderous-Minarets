/* The full-screen map of the castle or the tower he is in: a square for each screen, as on the
 * minimap. The dungeons have dungeonmap.h. */
#pragma once
#include "render.h"

/* The panel beside it. */
enum { AREAMAP_PANEL_X = 184 };

/* Whether he is somewhere this map shows, and it is switched on. */
bool areamap_there(const Game *game);

/* clock makes the marker for the prince blink. */
void render_areamap(const Game *game, unsigned clock, uint8_t out[VIEW_H][VIEW_W]);
