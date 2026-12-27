/* The items' pictures: the original's shapes in new colors and shading, painted from the
 * player's ROM so that none of them is stored here. The icons of the swords and the two shots are
 * drawings of our own, from menu_art.c. */
#pragma once
#include "items.h"

enum { ITEM_ART = 16, ART_CLEAR = 0xFF };
typedef uint8_t ItemPicture[ITEM_ART][ITEM_ART]; /* NES color numbers */

/* Each 8x8 tile of a picture has black and three shades of one hue. Black inside the
 * outline is the picture's own; ART_CLEAR is what lies outside. */
const ItemPicture *item_picture(const Rom *rom, int item);

/* The bell that hangs in a tower: the Evil Bell's shape, in gold. */
const ItemPicture *tower_bell_picture(const Rom *rom);
