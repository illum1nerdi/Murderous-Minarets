/* Draws the game as 256x240 NES color numbers (0-63). */
#pragma once
#include "game.h"

enum { VIEW_W = 256, VIEW_H = 240 };

/* The color, 0 to 3, of a place in one of the original's 16x16 sprites; 0 is see-through. */
int sprite_pixel(const Room *room, const Rom *rom, int number, int x, int y);
/* Which of the four sprite palettes that half of it uses. */
int sprite_palette(const Rom *rom, int number, int x);

/* The same as an NES color, or -1. */
int sprite_color(const Room *room, const Rom *rom, int number, int x, int y);

/* One of the original's 16x16 sprites. */
void render_sprite(const Room *room, const Rom *rom, int number, int x, int y, uint8_t out[VIEW_H][VIEW_W]);

/* The original's figures for his health, at the top, in place of the status bar. */
void render_health(const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);

void render_game(const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);

/* The prince alone, over what is there. */
void render_prince(const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);
