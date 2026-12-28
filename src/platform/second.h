/* The second screen of a handheld that has two, or one connected to a phone. Only Android's:
 * android's SecondScreen.java does the work. Elsewhere there is none. */
#pragma once
#include "game/render.h"

typedef enum { SECOND_NONE, SECOND_ADDED /* a television, say */, SECOND_BUILT_IN } SecondKind;

/* Can change at any time. */
SecondKind second_there(void);

/* Shows the picture there without its first lines. For each picture of the game: it only
 * does something when this one is new. */
void second_show(uint8_t view[VIEW_H][VIEW_W], int first_line);

/* Leaves that screen to whatever else is on it. */
void second_hide(void);
