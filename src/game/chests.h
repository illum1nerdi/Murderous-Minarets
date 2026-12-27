/* The chests in the dungeons' dead ends, which the original doesn't have. A blow of the
 * sword breaks one for good, and its coins scatter: see chest_shower in coins.c, and
 * map_chest for where they are. */
#pragma once
#include "render.h"

enum { CHEST_X = 0x78, CHEST_Y = 0x98 };

bool chest_here(const Game *game);

/* After the enemies have been struck. */
void chest_struck(Game *game);

void render_chest(const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);
