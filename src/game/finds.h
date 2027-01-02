/* The Map and Compass that a dungeon's enemies drop, and holding up what he has just taken. */
#pragma once
#include "render.h"

/* The first enemy slain in a dungeon drops its Map with a chance of 1 in FIND_ODDS, and
 * the same again for its Compass. Each one slain there takes FIND_STEP off that number,
 * until the drop is certain. When one falls, the number of slain is halved, so that the next takes longer,
 * and until he leaves the room no other falls there and nobody slain there counts. It lies there for
 * FIND_STAYS steps, longer than a coin, and goes when he leaves, and then any enemy in that
 * dungeon can drop it again. */
enum { FIND_ODDS = 200, FIND_STEP = 1, FIND_STAYS = 900 };

/* An enemy is gone, at this place on the screen: true if it dropped one of them. */
bool finds_slay(Game *game, int slot, int x, int y);

/* Nothing lies in a room he comes into. */
void finds_enter(Game *game);

/* Picks up what he touches, and lets what lies there too long vanish. Not when the rules are the original's. */
void finds_take(Game *game);

/* Holds up an ItemId he has taken. */
void finds_show_item(Game *game, int item);

/* Everything waits for a tune, and a sign says that his most health went up, or that he has a treasure, which he holds up. */
void finds_show_heart(Game *game);
void finds_show_treasure(Game *game, int item);

/* True while he holds up what he found, or the sign is up; everything else waits. */
bool finds_hold(Game *game, const Rom *rom);

/* The Fire Magic burns, so the maps draw a glowing ring around the way out: its color at this moment, or 0. */
int exit_glow(const Game *game, unsigned clock);

/* The side of his cell where the Orange Crystal's arrow points on the maps, or -1. */
int way_shown(const Game *game);

/* A 16x16 picture of a DungeonFind. */
void draw_find(int item, bool rich, int x, int y, Color out[VIEW_H][VIEW_W]);

/* The one on the floor, drawn before the prince, what he holds up, after him, and the sign
 * that says what it is, in the middle. */
void render_find(const Game *game, Color out[VIEW_H][VIEW_W]);
void render_held_up(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);
void render_found(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);
