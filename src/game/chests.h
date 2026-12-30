/* The chests in the dungeons' dead ends, which the original doesn't have. A blow of the
 * sword breaks one for good. Its coins scatter, see chest_shower in coins.c, or it leaves something
 * that merchants sell. map_chest says where they are. */
#pragma once
#include "render.h"

enum { CHEST_X = 0x70, CHEST_Y = 0x88, CHEST_SIZE = 32 };

bool chest_here(const Game *game);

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
void render_chest(const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);
