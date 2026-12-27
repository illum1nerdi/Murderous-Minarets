/* The Map and Compass on a dungeon's floor, and holding up what he has just taken. */
#pragma once
#include "render.h"

/* Picks up what he touches. Not when the rules are the original's. */
void finds_take(Game *game);

/* Holds up an ItemId he has taken. */
void finds_show_item(Game *game, int item);

/* True while he holds up what he found; everything else waits. */
bool finds_hold(Game *game);

/* A 16x16 picture of a DungeonFind. */
void draw_find(int item, int x, int y, uint8_t out[VIEW_H][VIEW_W]);

/* The one on the floor, drawn before the prince, and the one he holds up, after him. */
void render_find(const Game *game, uint8_t out[VIEW_H][VIEW_W]);
void render_found(const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);
