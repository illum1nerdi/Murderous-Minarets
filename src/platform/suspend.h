/* A phone may end the game whenever another app is in front. So it is kept in a file of
 * its own then, beside the saved game, which it never replaces. */
#pragma once
#include "game/save.h"

/* When the game leaves the screen. If playing is false, or he can't be saved at this
 * moment, nothing is kept. */
void suspend_store(const Game *game, bool playing);

/* When it starts anew: goes on with what was kept, from where he came into the room.
 * False, and the game is as it was, if there is nothing. */
bool suspend_load(Game *game, const Rom *rom);
