/* The dungeon mazes as places to walk through: falling in, moving from cell to
 * cell, and coming out. What each cell holds is worked out in world.c. */
#pragma once
#include "render.h"

/* Finds where an exit leads when a maze is on either end of it: an entrance in the
 * castle, a doorway between cells, or the way back from a maze's shop. */
bool maze_exit(const Game *game, const Rom *rom, int kind, Warp *warp);

/* The same for the ring on the floor; false where it leads nowhere. */
bool maze_ring(const Game *game, const Rom *rom, Warp *warp);

/* Draws the prince's cell into the room and puts him in it. */
void maze_enter(Game *game, const Rom *rom, Warp warp);

/* A black hole over each entrance in view that he has fallen into before. */
/* Whether this place in the picture is on a hole that leads to a dungeon, shown or not. */
bool maze_hole(const Game *game, int x, int y);

void render_entrances(const Game *game, uint8_t out[VIEW_H][VIEW_W]);
