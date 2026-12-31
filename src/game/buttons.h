/* The pictures of buttons in what the screens say, as they look on the controller he plays
 * with. Write a sign in any text for menu_draw_words or for worldmap_text, as in
 * SIGN_OK " Use": it takes the place of one letter. */
#pragma once
#include "render.h"

/* Signs go by what the button does. In menus, maps and shops the lower button is BTN_A and
 * the right one BTN_B; in play the left one attacks and the lower one raises the shield.
 * That is until he chooses others: see controls.h. */
#define SIGN_OK "\1"     /* BTN_A on a screen */
#define SIGN_BACK "\2"   /* BTN_B on a screen */
#define SIGN_ATTACK "\3" /* BTN_A in play */
#define SIGN_SHIELD "\4" /* BTN_B in play */
#define SIGN_SELECT "\5"
#define SIGN_START "\6"
#define SIGN_CHECK "\7"  /* looks for updates on the title: the upper button, or an arrow to touch on glass */

typedef enum { BUTTONS_XBOX, BUTTONS_PLAYSTATION, BUTTONS_SWITCH, BUTTONS_KEYBOARD, BUTTONS_TOUCH, BUTTON_STYLES } ButtonStyle;

/* What stands on a button. Its place decides, as the style knows what is there. */
typedef enum {
    CAP_TEXT, /* one or two letters of its own */
    CAP_LOWER, CAP_RIGHT, CAP_LEFT, CAP_UPPER, CAP_SELECT, CAP_START,
    CAP_ARROW_UP, CAP_ARROW_DOWN, CAP_ARROW_LEFT, CAP_ARROW_RIGHT, CAP_ENTER /* the key */
} FaceKind;
typedef struct {
    FaceKind kind;
    char text[3]; /* capitals and digits; alone, any sign of the menus' letters */
} ButtonFace;

enum { SIGNS = 7 };

/* Set before drawing: the style, and what each sign stands for, in the order above. When
 * nobody knows what he plays with, the style is a guess. */
void buttons_show(ButtonStyle style, bool known, const ButtonFace face[SIGNS]);

/* One as it is drawn for a controller or, with key, a keyboard, whichever he uses. */
void button_draw_face(const ButtonFace *face, bool key, int x, int y, uint8_t out[VIEW_H][VIEW_W]);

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
