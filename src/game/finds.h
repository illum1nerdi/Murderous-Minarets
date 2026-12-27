/* The Map and Compass on a dungeon's floor. */
#pragma once
#include "render.h"

/* Picks up what he touches. Not when the rules are the original's. */
void finds_take(Game *game);

/* True while he holds up what he found; everything else waits. */
bool finds_hold(Game *game);

/* A 16x16 picture of a DungeonFind. */
void draw_find(int item, int x, int y, uint8_t out[VIEW_H][VIEW_W]);

/* The one on the floor, drawn before the prince, and the one he holds up, after him. */
void render_find(const Game *game, uint8_t out[VIEW_H][VIEW_W]);
void render_found(const Game *game, uint8_t out[VIEW_H][VIEW_W]);
