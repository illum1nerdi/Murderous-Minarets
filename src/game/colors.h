/* The colors of the picture's dots. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* What the 64 NES color numbers look like, as RRGGBB, without the CRT. */
extern const uint32_t nes_color[64];

/* A dot of the picture: an NES color number, or with the 16-bit graphics one of the SNES's
 * 32768 colors, five bits each for red, green and blue below COLOR_RICH. */
typedef uint16_t Color;
enum { COLOR_RICH = 0x8000, COLOR_BLACK = 0x0F, FADE_WHOLE = 4 };

/* From 0 to 255 for each; what is beyond is cut off. */
Color color_rich(float red, float green, float blue);

/* As RRGGBB. */
uint32_t color_rgb(Color color);

/* An NES color as the 16-bit graphics show it, where nothing is painted anew. */
Color color_enriched(Color color);

/* Each step takes one level of brightness off an NES color and a quarter off another. */
Color color_faded(Color color, int steps);

/* So dark that it passes for black. */
bool color_dark(Color color);

void color_fill(Color *dots, Color color, int count);
