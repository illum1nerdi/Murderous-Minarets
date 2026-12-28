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

/* One of the original's letters, a color for each of its lines. The signs are like ASCII, with
 * digits from 0 up. */
enum { SIGN_LINES = 8 };
void render_sign(const Rom *rom, int sign, int left, int top, const uint8_t colors[SIGN_LINES], uint8_t out[VIEW_H][VIEW_W]);

/* The story before the game, once it has risen that many lines. */
void render_prologue(const Game *game, const Rom *rom, bool fancy, int risen, uint8_t out[VIEW_H][VIEW_W]);
