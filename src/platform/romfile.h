/* Finds the player's own ROM file. The game comes without one. */
#pragma once
#include "game/rom.h"

/* The given path, or if that is NULL a .nes file in a folder named rom: here, beside the
 * program, one folder up from it, or in the player's own folder, where the save is kept.
 * False with what to tell the player if there is none. */
bool romfile_find(Rom *rom, const char *path, const char **error);
