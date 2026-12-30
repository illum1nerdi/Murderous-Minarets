/* Things to use or wear that lie about, one to a room at most. Each can be taken once.
 * They take the hidden heart's place among the enemies: see KIND_TREASURE. */
#pragma once
#include "enemies.h"

enum { TREASURE_FRAME = 0x8A }; /* its sprite; room_load_item gives it the picture */

typedef struct {
    uint8_t item;          /* ItemId; ITEM_NONE where there is nothing to find */
    uint8_t screen, x, above, y; /* as in Enemy */
} Treasure;

/* What lies in the room he is in, taken or not. */
Treasure treasure_here(const struct Game *game, const Rom *rom);

/* Puts one in the room, unless it has been taken. After enemies_enter has filled the room. */
void treasure_place(struct Game *game, const Rom *rom, Treasure treasure);

/* Puts one on the floor of the dungeon room he is in, out of a chest. It lies there until he leaves. */
void treasure_drop(struct Game *game, const Rom *rom, int item, int x, int y);

/* Touching it: it goes into his hands, if they are not full. */
void treasure_take(struct Game *game, Enemy *enemy);
