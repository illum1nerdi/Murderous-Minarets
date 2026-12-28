/* The files that hold the saved games, one for each slot, in the player's own folder. */
#pragma once
#include "game/save.h"

/* Keeps them there instead, for tests: the path of the first slot, to which the others add
 * their number. NULL for the usual place. */
void savefile_at(const char *path);

/* What is in the slots. It reads the files, as all of these do, so ask once when a screen
 * opens, not for every picture. */
void savefile_slots(SaveSlot slot[SAVE_SLOTS]);

/* Whether any slot has a save that can be loaded: whole, and of a version we know. */
bool savefile_exists(void);

/* Goes on with the saved game in a slot, in place of game_start. False, and the game is as it
 * was, if there is no good save. The switches stay as they are. */
bool savefile_load(Game *game, const Rom *rom, int slot);
bool savefile_load_latest(Game *game, const Rom *rom);

/* False if it could not be written; the save from before is then still there. */
bool savefile_store(Game *game, int slot);

/* Only those that savefile_at has chosen, never the player's own. */
void savefile_remove_all(void);
