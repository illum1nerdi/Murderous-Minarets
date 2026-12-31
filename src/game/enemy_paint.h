/* Repaints the original's enemies: the outline, pose and features stay, and every area of
 * flat color gets light from the upper left, shadow and texture. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { PAINT_W = 80, PAINT_H = 96 };
enum { PAINT_FALLING_FIRE = 0x60 }; /* the ending's; no enemy has this number */

/* A creature, put together from its sprites. In the original's picture a dot is its color,
 * 1-3, plus 4 for each palette; 0 is clear. In the painted one, 1-3 are the first enemy
 * palette, 4-6 gold and 7-9 the second enemy palette, each a layer of sprites on the NES. */
typedef struct { int w, h; uint8_t dot[PAINT_H][PAINT_W]; } Picture;

bool enemy_has_paint(int kind);

/* Puffs up like a cushion what has one color, or all of it for color 0, and lights it from
 * the upper left: 0 is dark and 1 bright. */
typedef double Light[PAINT_H][PAINT_W];
void paint_light(const Picture *p, int color, Light out);

/* A dungeon gives the creature a color, which its black parts take on. */
void enemy_paint(int kind, bool dungeon, const Picture *from, Picture *to);

/* How one of the original's colors is painted in a creature, for other painters: with which
 * numbers from dark to light, how much light to add, how far that follows the whole
 * creature, and with what texture. */
typedef enum { T_NONE, T_FOLD, T_PLEAT, T_FUR, T_HAIR, T_SCALE, T_BAND } Texture;
typedef struct { const char *colors; double light, whole; Texture texture; } PaintArea;
PaintArea enemy_area(int kind, int color);

/* What a texture adds to the light there, in a picture so wide. */
double paint_texture(Texture kind, int x, int y, int w);
static inline double paint_folds(int x, int y, int w) { return paint_texture(T_FOLD, x, y, w); }

/* The two enemy palettes, three colors each. */
const uint8_t (*enemy_paint_colors(int kind))[3];
