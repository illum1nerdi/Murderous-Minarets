/* The map in the upper right corner: a window of five by three squares around the prince. */
#pragma once
#include "render.h"

void render_minimap(const Game *game, Color out[VIEW_H][VIEW_W]);
