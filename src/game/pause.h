/* The pause screen: four pages, and a row of buttons across the top that switches between
 * them. Start opens it on the inventory and Select on the map; the game waits meanwhile.
 *
 * Up from the top of a page goes to the row. There Left and Right switch, and Down or A
 * goes into the page. The map scrolls up and down, so there Left and Right switch at once. */
#pragma once
#include "bindmenu.h"
#include "menu.h"
#include "options.h"
#include "savemenu.h"
#include "worldmap.h"

typedef enum { TAB_INV, TAB_MAP, TAB_OPTS, TAB_SAVE, TAB_COUNT } PauseTab;

/* What only src/main.c can do. */
typedef enum { PAUSE_NOTHING, PAUSE_SAVE /* into the slot saves.place, then pause_saved */, PAUSE_OPTION /* act on it, and remember it: see Pause.option */, PAUSE_QUIT /* to the title */, PAUSE_BIND /* see Pause.bind_ask */ } PauseAsk;

typedef struct {
    bool open;
    PauseTab tab;
    bool on_row; /* the highlight is on the row of buttons, as it always is with the map */
    uint8_t before;
    unsigned clock;
    WorldmapView map;
    bool local_map;   /* the map of the dungeon, castle or tower he is in, not the world's */
    Option option;    /* the highlighted one */
    bool sure;        /* he is asked whether to quit to the title */
    BindMenu bind;    /* over the options, while it is open */
    BindAsk bind_ask;
    SaveMenu saves;
} Pause;

/* Whether a page can be opened now. */
bool pause_there(const Game *game, PauseTab tab);

/* With what is in the slots. Nothing happens if the page can't be opened. */
void pause_open(Pause *pause, Menu *menu, const Game *game, const SaveSlot slot[SAVE_SLOTS], PauseTab tab);
void pause_close(Pause *pause, Menu *menu);

/* A finger on the picture: on a page's button, or on the one that switches between the maps. */
void pause_tap(Pause *pause, Menu *menu, Game *game, int x, int y);

/* One step, with the buttons that are down. Turn is 1 or -1 for the next page or the one
 * before, from wherever the highlight is, else 0. */
PauseAsk pause_step(Pause *pause, Menu *menu, Display *display, Game *game, const Rom *rom, uint8_t buttons, int turn);

/* What came of PAUSE_SAVE, and what is in the slots now. */
void pause_saved(Pause *pause, Game *game, bool done, const SaveSlot slot[SAVE_SLOTS]);

void render_pause(const Pause *pause, const Menu *menu, const Display *display, const Game *game, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]);

/* The row alone, on the top TABS_H lines. */
void render_tabs(PauseTab tab, bool on_row, const Game *game, uint8_t out[VIEW_H][VIEW_W]);

/* The button at a place in the picture, or -1. */
int tab_at(int x, int y);
