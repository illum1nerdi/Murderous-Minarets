/* How the rooms connect: which way out leads where. */
#pragma once
#include "game.h"

/* Finds where a way out leads from the prince's current position. Returns
 * false where the rebuild has nothing yet (the dungeon mazes and shops). */
bool link_exit(const Game *game, const Rom *rom, int kind, Warp *warp);
bool link_fall(const Game *game, Warp *warp);

/* A numbered record in the original's link table. */
Warp link_record(const Rom *rom, int link);

/* The x and y the prince arrives at. */
void link_arrival(const Rom *rom, int spawn, uint8_t *x, uint8_t *y);
