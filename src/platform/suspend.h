/* A phone may end the game whenever another app is in front. So it is kept in a file of its own
 * then, beside the saved games, which it never replaces. Continue on the title goes on with it.
 * The file goes when he saves, so if there is one, it is newer than every save. */
#pragma once
#include "game/save.h"

/* When a game leaves the screen. If he can't be saved at this moment, what was kept before stays. */
void suspend_store(const Game *game);

/* Goes on with what was kept, from where he came into the room. False, and the game is as it
 * was, if there is nothing. */
bool suspend_load(Game *game, const Rom *rom);

/* When he has saved, has ended the game or doesn't want it back. */
void suspend_forget(void);
