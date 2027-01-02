/* The chests in the dungeons' dead ends, which the original doesn't have. A blow of the
 * sword breaks one for good. Its coins scatter, see chest_shower in coins.c, or it leaves something
 * that merchants sell. map_chest says where they are. */
#pragma once
#include "render.h"

/* The picture is as wide as three of the NES's tiles, with CHEST_EDGE clear dots on each side. */
enum { CHEST_SIZE = 24, CHEST_EDGE = 2 };

bool chest_here(const Game *game);

/* Where it stands in that cell of the dungeon he is in, or stood: against the wall across from the only way in,
 * so always in the same place. stand is where he can strike at it from, toward the door. */
typedef struct {
    uint8_t x, y; /* of the picture */
    struct { uint8_t x, y; } stand;
} ChestPlace;
ChestPlace chest_place(const Game *game, int cell);

/* One chest in this many holds an item, and the others coins. */
enum { CHEST_ITEM_ODDS = 3 };

/* After the enemies have been struck. */
void chest_struck(Game *game, const Rom *rom);

/* What a chest of the dungeon he is in can hold: anything that a shop ever sells, each as likely.
 * Gear of the first tier is only in
 * the first half of the dungeons, of the second only in the other, and of the third in none.
 * But the other half has the first too, and not the second, until armor_complete.
 * Nothing he has no use for. */
int chest_item(const Game *game, const Rom *rom, uint32_t seed);

/* He may stand behind it: then he is drawn first. */
bool chest_hides_prince(const Game *game);
void render_chest(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);
