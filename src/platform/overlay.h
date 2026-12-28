/* Draws the debug console over the game, in plain letters that skip the CRT. */
#pragma once
#include "debug/console.h"

#include <SDL3/SDL.h>

/* Over the left of the window; or larger and in the middle of a part of it, in pixels,
 * where there are touch controls to keep clear of. */
void overlay_draw(SDL_Renderer *renderer, const Console *console, const Game *game, const SDL_Rect *within);
