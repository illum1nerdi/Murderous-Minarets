/* The ending's pictures and its text, all from the player's ROM. */
#pragma once
#include "render.h"

/* In steps of the game: how long the story and the credits scroll. */
enum { STORY_LENGTH = 3420, CREDITS_LENGTH = 6165, CAPTION_LENGTH = 128,
       STORY_LENGTH_JAPAN = 2983, CREDITS_LENGTH_JAPAN = 5381 }; /* its texts rise faster */

int story_length(const Rom *rom);
int credits_length(const Rom *rom);

/* What is behind the figures: the story, the captions and the credits. */
void render_ending_text(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);

/* Whether the 16-bit graphics have their night sky behind a text that rises now. */
bool ending_scrolls(const Game *game);

/* The king, the prince and the falling fire, repainted. False if the original's sprites
 * are to be drawn. */
bool render_ending_figures(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);

/* One of the original's letters, a color for each of its lines. The signs are like ASCII, with
 * digits from 0 up. */
enum { SIGN_LINES = 8 };
void render_sign(const Rom *rom, int sign, int left, int top, const uint8_t colors[SIGN_LINES], Color out[VIEW_H][VIEW_W]);

/* The story before the game, after so many steps of rising, over what is there. */
void render_prologue(const Game *game, const Rom *rom, bool fancy, int clock, Color out[VIEW_H][VIEW_W]);
