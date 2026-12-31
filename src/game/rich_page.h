/* The 16-bit graphics' pages: windows, letters and frames, and the pictures behind the title,
 * on the world map and in the merchant's shop. */
#pragma once
#include "render.h"

/* What lies behind the windows. */
typedef enum { RICH_WEAVE, RICH_NIGHT, RICH_DARK } RichBack;

/* A page drawn in NES colors becomes one with shaded frames, letters and panels, in place.
 * Dots that already have other colors stay as they are, except where a letter's shadow falls. */
void rich_page(Color *dots, int w, int h, int stride, RichBack back);

/* What lies behind a page goes on at the sides of a wide picture with that page in the middle. */
void rich_beside(RichBack back, WidePicture *picture);

/* The towers, the moon and the lake, in place of paint_scene of title.c. */
void rich_title(unsigned clock, Color out[VIEW_H][VIEW_W]);

/* The same goes on beside it in a wide picture, so many lines higher. */
void rich_title_beside(unsigned clock, int up, WidePicture *picture);

/* The logo. Its dots are 0 for nothing, 1 for a letter's face and 2 for the rim. */
void rich_logo(const uint8_t logo[VIEW_H][VIEW_W], Color out[VIEW_H][VIEW_W]);

/* The merchant's wall and counter, down to the line returned. Slots are the left edges of the
 * places for his goods. */
int rich_counter(const uint8_t *slots, int count, Color out[VIEW_H][VIEW_W]);

/* A torch's flame, 16 by 16 dots from 1 to 3; 0 is clear. */
void rich_flame(const uint8_t dots[16][16], int left, int top, Color out[VIEW_H][VIEW_W]);

/* The world map's whole picture. From has a byte for each dot: the palette times 4 and the
 * color in it. The result stays until the picture changes. */
enum { RICH_MAP_H = 400 };
const Color *rich_worldmap(const uint8_t *from);
