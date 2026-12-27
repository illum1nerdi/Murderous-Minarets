/* The ending's pictures and its text, all from the player's ROM. */
#pragma once
#include "render.h"

/* In steps of the game: how long the story and the credits scroll. */
enum { STORY_LENGTH = 3420, CREDITS_LENGTH = 6165, CAPTION_LENGTH = 128 };

/* What is behind the figures: the story, the captions and the credits. */
void render_ending_text(const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);

/* The king, the prince and the falling fire, repainted. False if the original's sprites
 * are to be drawn. */
bool render_ending_figures(const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);
