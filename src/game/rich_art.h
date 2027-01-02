/* The 16-bit graphics' figures: the shapes the 8-bit ones have, with up to 15 colors each
 * from the ramps in ramps.h, light from the upper left and outlines that take on some of
 * the color beside them. Painting takes a while, so the pictures are kept. */
#pragma once
#include "enemy_paint.h"
#include "render.h"

enum { RICH_W = PAINT_W, RICH_H = PAINT_H };
typedef struct { int w, h; Color dot[RICH_H][RICH_W]; } RichPicture; /* 0 is clear */

/* A picture of NES colors, such as an item; ART_CLEAR is clear. A flame takes the colors of
 * fire, whatever it had. */
typedef enum { RICH_THING, RICH_FLAME, RICH_BADGE /* a flat one, and the red sign on it has no dark side */ } RichThing;
const RichPicture *rich_thing(const uint8_t *dots, int w, int h, int stride, RichThing as);

/* The prince from his picture's letters, 16 by 32, see art.c; and a merchant from the
 * numbers of merchant_color, as large. */
const RichPicture *rich_prince(const char *letters);
const RichPicture *rich_merchant(const uint8_t *dots);

/* A creature. From and painted are its picture before and after enemy_paint, and the layers
 * the colors it wears here. Changed says that these are not its usual ones, and dyed that
 * its black parts have the dungeon's color. */
const RichPicture *rich_creature(int kind, const Picture *from, const Picture *painted, const uint8_t layers[3][3], bool dyed, bool changed);

/* Blinks steps from 0, which changes nothing, to 3, and starts over. */
void rich_draw(const RichPicture *picture, int blink, int left, int top, Color out[VIEW_H][VIEW_W]);
Color rich_blink(Color color, int blink);

/* A shadow on the ground around that place. */
void rich_shadow(int x, int y, Color out[VIEW_H][VIEW_W]);

/* A window with a gold frame, such as the status bar: NES colors in, others out, in place. */
enum { RICH_WINDOW_MOST = VIEW_W * 32 };
void rich_window(Color *dots, int w, int h, int stride);

/* What is still in NES colors when a picture is done, such as text and maps. */
void rich_rest(Color *dots, int count);
