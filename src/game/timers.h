/* The spells he is under, in the upper left: each one's item and the seconds it has left. */
#pragma once
#include "render.h"

/* Draws nothing when there are none. */
void render_timers(const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);
