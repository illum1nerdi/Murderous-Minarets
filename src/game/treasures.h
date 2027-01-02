/* Things to use or wear that lie about, one to a room at most. Each can be taken once.
 * They take the hidden heart's place among the enemies: see KIND_TREASURE. */
#pragma once
#include "enemies.h"

enum { TREASURE_FRAME = 0x8A }; /* its sprite; room_load_item gives it the picture */

typedef struct {
    uint8_t item;          /* ItemId; ITEM_NONE where there is nothing to find */
    uint8_t screen, x, above, y; /* as in Enemy */
} Treasure;

/* What he missed: treasures he has not taken in towers that are shut by now, of use to him and not
 * sold by any merchant as it is. Gives their number, and the rooms they lie in, Tower 1's first. */
enum { MISSED_MOST = 12 };
int treasures_missed(const struct Game *game, const Rom *rom, uint8_t room[MISSED_MOST]);

/* What lies in a room outside the dungeons, and that it is taken now. */
Treasure treasure_in(const Rom *rom, int room);
void treasure_sold(struct Game *game, int room);

/* What lies in the room he is in, taken or not. */
Treasure treasure_here(const struct Game *game, const Rom *rom);

/* Splendor stands in a pedestal, which stays when he has taken it. The spot is its foot's, with the
 * view's place as in Enemy. */
bool pedestal_here(const struct Game *game);
Enemy pedestal_spot(const struct Game *game, const Rom *rom);

/* Puts one in the room, unless it has been taken. After enemies_enter has filled the room. */
void treasure_place(struct Game *game, const Rom *rom, Treasure treasure);

/* Puts one on the floor of the dungeon room he is in, out of a chest. It lies there until he leaves. */
void treasure_drop(struct Game *game, const Rom *rom, int item, int x, int y);

/* Touching it: it goes into his hands, if they are not full. */
void treasure_take(struct Game *game, Enemy *enemy);
