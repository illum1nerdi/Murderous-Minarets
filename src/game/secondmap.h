/* The map on the second screen of a handheld that has two, instead of the minimap: where he
 * is, as on the pause screen's Map page, but always there and following him. */
#pragma once
#include "render.h"

/* The lines at the top are for the pause screen's buttons, so here they are empty. */
enum { SECONDMAP_TOP = 16 };

/* Whether there is a map to show; the switches can turn them all off. */
bool secondmap_there(const Game *game);

/* clock makes the marker for the prince blink. */
void render_secondmap(const Game *game, unsigned clock, uint8_t out[VIEW_H][VIEW_W]);
