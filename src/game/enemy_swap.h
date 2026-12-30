/* Palette swaps: an enemy whose colors are close to the floor of the room it is in wears
 * other colors there. On the NES its sprites pick another of the room's palettes. */
#pragma once
#include "enemy_paint.h"
#include "game.h"

enum { FLOOR_COLORS = 4, SWAP_CODES = 9 };

/* The colors that much of the room's floor has, as it is drawn now, and how many. A dungeon
 * has one, so that an enemy looks the same in all its rooms with that floor. */
int enemy_floors(const Game *g, uint8_t out[FLOOR_COLORS]);

/* A creature's colors in percent, by the painted picture's numbers less 1; NULL for what
 * is never swapped: bosses, shots and the Holy Flame. */
const uint8_t *enemy_share(int kind, bool dungeon);

/* How well a creature stands out from its worst floor, 0 to 60, when the palettes
 * of its three layers are these. Below SWAP_BELOW it blends in. */
enum { SWAP_BELOW = 36 };
int enemy_stands_out(int kind, bool dungeon, const uint8_t layers[3][3], const uint8_t *floors, int floor_count);

/* What a creature wears in this room. A swapped one has the colors its kind has outside
 * the dungeons, which dye theirs, and each of its three layers takes the palette of the
 * layer named here. */
typedef struct { bool swapped; uint8_t layer[3]; } Swap;
Swap enemy_swap(const Game *g, int kind);

/* For tests/swap_check.c, from enemy_art.c: the painted picture of the whole creature a slot belongs to, and what kind it is painted
 * as; NULL if it has none. */
const Picture *art_creature_paint(const Game *g, const Rom *rom, const Enemy *e, int *kind);

/* The palettes of its three layers in this room, in this room or, undyed, outside the dungeons. */
void art_creature_layers(const Game *g, int kind, bool undyed, uint8_t out[3][3]);

/* Whether the dungeon he is in dyes its creatures. */
bool art_dyed(const Game *g);
