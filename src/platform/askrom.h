/* The screen that asks the player for the ROM file, before there is a game to show. */
#pragma once
#include "game/rom.h"
#include "input.h"
#include "screen.h"

/* Shows until the right file is chosen, by the system's file selector or dropped on the
 * window. The error, or NULL, is what romfile_find said. False if the player quits. */
bool askrom_run(SDL_Window *window, Screen *screen, Input *input, Rom *rom, const char *error);
