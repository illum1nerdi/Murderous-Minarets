/* The status screen and the merchants': what the buttons do there. How they look is
 * apart, in a MenuLook; menu_ledger.c is one. The game waits while one is open. */
#pragma once
#include "render.h"

typedef enum { MENU_CLOSED, MENU_STATUS, MENU_SHOP } MenuKind;

/* What there is to say about the last button. */
typedef enum { SAY_NOTHING, SAY_DROP, SAY_USELESS, SAY_USED, SAY_SOLD, SAY_ONE_ONLY, SAY_FULL, SAY_TOO_DEAR, SAY_CURSED } MenuSay;

/* The highlight: on the status screen first what he carries, then what he wears. */
enum { MENU_WORN = CARRY_MAX, MENU_PLACES = CARRY_MAX + WORN_COUNT };

struct Menu;
typedef struct { uint8_t x, y; } MenuSpot;
typedef struct {
    /* Where the items are, 16x16 each. The highlight moves by these. */
    MenuSpot status_spot[MENU_PLACES], shop_spot[SHOP_GOODS], long_shop_spot[SHOP_MOST];
    void (*draw_status)(const struct Menu *menu, const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);
    void (*draw_shop)(const struct Menu *menu, const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);
    /* The merchant and his goods in the room, before the counter is opened. */
    void (*draw_shop_room)(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);
} MenuLook;

typedef struct Menu {
    MenuKind open;
    const MenuLook *look;
    bool away; /* the highlight is outside, on the pause screen's row of buttons */
    uint8_t place, say;
    uint8_t first; /* the thing at the left end of a counter that has more than fit */
    uint8_t before, held; /* buttons of the last step, and for how long a direction */
    unsigned clock;       /* steps since it was opened */
} Menu;

extern const MenuLook menu_look_ledger;

/* Start opens the status screen, and A the merchant's close to him. These do nothing at
 * a time when they can't be opened. */
bool menu_may_open(const Game *game);
void menu_open_status(Menu *menu, const Game *game);
void menu_open_shop(Menu *menu, const Game *game);

/* One step, with the buttons that are down. */
void menu_step(Menu *menu, Game *game, const Rom *rom, uint8_t buttons);

/* ---- for the looks ---- */

/* Where the shop he is in has its goods, and how many of them show: menu->first and the ones after it. */
const MenuSpot *menu_shop_spots(const Menu *menu, const Game *game, const Rom *rom);
int menu_shop_shown(const Game *game, const Rom *rom);

/* The highlighted item, or ITEM_NONE, and what lies in any place. */
int menu_item(const Menu *menu, const Game *game, const Rom *rom);
int menu_item_at(const Menu *menu, const Game *game, const Rom *rom, int place);

/* The line on what the buttons do, or on what has just been done; at most ITEM_HELP_WIDTH characters. */
const char *menu_line(const Menu *menu, const Game *game, const Rom *rom);

/* What putting the item on would change, such as "DEF 13>18"; empty for other items
 * and for gear no better than his. */
enum { MENU_CHANGE_MAX = 12 };
void menu_change(const Game *game, const Rom *rom, int item, char text[MENU_CHANGE_MAX]);

/* Draws what belongs to the open screen, or to the shop he stands in. */
void render_menu(const Menu *menu, const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);
