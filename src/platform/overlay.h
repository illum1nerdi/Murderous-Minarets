/* Draws the debug console over the game, in plain letters that skip the CRT. */
#pragma once
#include "debug/console.h"

#include <SDL3/SDL.h>

void overlay_draw(SDL_Renderer *renderer, const Console *console, const Game *game);
