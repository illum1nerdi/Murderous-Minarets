/* The file that holds the saved game: one, in the player's own folder. */
#pragma once
#include "game/save.h"

/* Keeps it there instead, for tests; NULL for the usual place. */
void savefile_at(const char *path);

/* Whether there is a save that can be loaded: whole, and of a version we know. It reads
 * the file, so ask once when a screen opens, not for every picture. */
bool savefile_exists(void);

/* Goes on with the saved game, in place of game_start. False, and the game is as it was,
 * if there is no good save. The switches stay as they are. */
bool savefile_load(Game *game, const Rom *rom);

/* False if it could not be written; the save from before is then still there. */
bool savefile_store(Game *game);
