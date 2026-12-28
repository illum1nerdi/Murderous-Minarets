/* The pictures of buttons in what the screens say, as they look on the controller he plays
 * with. Write a sign in any text for draw_words in menu_ledger.c or for worldmap_text, as in
 * SIGN_OK " Use": it takes the place of one letter. */
#pragma once
#include "render.h"

/* Signs go by what the button does. In menus, maps and shops the lower button is BTN_A and
 * the right one BTN_B; in play the left one attacks and the lower one raises the shield. */
#define SIGN_OK "\1"     /* BTN_A on a screen */
#define SIGN_BACK "\2"   /* BTN_B on a screen */
#define SIGN_ATTACK "\3" /* BTN_A in play */
#define SIGN_SHIELD "\4" /* BTN_B in play */
#define SIGN_SELECT "\5"
#define SIGN_START "\6"

typedef enum { BUTTONS_XBOX, BUTTONS_PLAYSTATION, BUTTONS_SWITCH, BUTTONS_KEYBOARD, BUTTONS_TOUCH, BUTTON_STYLES } ButtonStyle;

/* Set before drawing. When nobody knows what he plays with, the style is a guess. */
void buttons_show(ButtonStyle style, bool known);

/* Whether the style is no guess, so that Start can go by its sign. Never on glass, which has none. */
bool buttons_known(void);

/* What Start is called, where only plain words can be written. */
const char *buttons_start_word(void);

/* ---- for what draws text ---- */

/* The letter to draw for one of a text's: a space where a sign goes, any other as it is. */
char buttons_letter(char c);

/* The signs among the first count letters of a text, once those are drawn. Each is 11x11,
 * a little larger than its letter of 8x8, whose corner is at x, y for the first one. */
enum { BUTTON_ART = 11 };
void buttons_draw(const char *text, int count, int x, int y, uint8_t out[VIEW_H][VIEW_W]);
