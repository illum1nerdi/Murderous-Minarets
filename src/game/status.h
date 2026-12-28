/* The status bar: health, the sword in use, Ludder and the seven bells,
 * or in the bells' place the spells that wear off and the seconds they have left. */
#pragma once
#include "render.h"

/* Covers everything from STATUS_TOP down, so call it after render_game. */
void render_status(const Game *game, uint8_t out[VIEW_H][VIEW_W]);

/* The same in the middle of a wide picture, with black beside it. */
void render_status_wide(const Game *game, WidePicture *out);
