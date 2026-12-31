/* Draws the game as 256x240 NES color numbers (0-63); what is painted for the 16-bit graphics
 * has colors of its own, see colors.h. */
#pragma once
#include "colors.h"
#include "game.h"

enum { VIEW_W = 256, VIEW_H = 240 };

/* The color, 0 to 3, of a place in one of the original's 16x16 sprites; 0 is see-through. */
int sprite_pixel(const Room *room, const Rom *rom, int number, int x, int y);
/* Which of the four sprite palettes that half of it uses. */
int sprite_palette(const Rom *rom, int number, int x);

/* The same as an NES color, or -1. */
int sprite_color(const Room *room, const Rom *rom, int number, int x, int y);

/* One of the original's 16x16 sprites. */
void render_sprite(const Game *game, const Rom *rom, int number, int x, int y, Color out[VIEW_H][VIEW_W]);

/* The original's figures for his health, at the top, in place of the status bar. */
void render_health(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);

void render_game(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);

/* A picture as wide as the player's screen. What was made for the NES's is put into it whole.
 * It fills two screens side by side (32:9), and is still shorter than the shortest wide room, of 4 * VIEW_W. */
enum { WIDE_MOST = VIEW_W * 7 / 2 };
typedef struct {
    int w; /* VIEW_W to WIDE_MOST, and even */
    Color dot[VIEW_H][WIDE_MOST];
} WidePicture;

/* The same, as wide as out says, which must be Game.extra more than VIEW_W or no wider than
 * that. Rooms no wider than the NES's picture stand in the middle. */
void render_wide(const Game *game, const Rom *rom, WidePicture *out);

/* An NES's picture in the middle, with black beside it. */
void wide_center(Color view[VIEW_H][VIEW_W], WidePicture *out);

/* A part of it as wide as the NES's picture, from the column left on: out of it, and into it
 * as far as it is there. */
void wide_take(const WidePicture *picture, int left, Color out[VIEW_H][VIEW_W]);
void wide_put(WidePicture *picture, int left, Color view[VIEW_H][VIEW_W]);

/* The prince alone, over what is there. */
void render_prince(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);
