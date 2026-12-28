#include "pause.h"

#include "buttons.h"
#include "dungeonmap.h"
#include "ending.h"
#include "menu_art.h"
#include "menu_draw.h"

#include <string.h>

/* As drawn by tools/art/menus.py. */
enum { TAB_X = 8, TAB_Y = 3, TAB_W = 58, TAB_H = 18, TAB_APART = 60 };

static bool has_dungeon_map(const Game *g) { return in_dungeon(g) && change_on(g, CHANGE_DUNGEON_MAP); }

bool pause_there(const Game *g, PauseTab tab) {
    if (ending_fills_view(g)) return false;
    switch (tab) {
    case TAB_INV: return menu_may_open(g);
    case TAB_MAP: return has_dungeon_map(g) || change_on(g, CHANGE_WORLD_MAP);
    case TAB_SAVE: return change_on(g, CHANGE_SAVE);
    default: return true;
    }
}

static void show(Pause *p, Menu *m, const Game *g, PauseTab tab) {
    m->open = MENU_CLOSED;
    p->tab = tab;
    if (tab == TAB_INV) menu_open_status(m, g);
    if (tab == TAB_MAP) {
        p->dungeon_map = has_dungeon_map(g);
        worldmap_open(&p->map, g);
    }
    if (tab == TAB_SAVE) {
        SaveSlot slot[SAVE_SLOTS];
        memcpy(slot, p->saves.slot, sizeof slot);
        savemenu_open(&p->saves, SAVEMENU_SAVE, g, slot);
    }
}

void pause_open(Pause *p, Menu *m, const Game *g, const SaveSlot slot[SAVE_SLOTS], PauseTab tab) {
    if (!pause_there(g, tab)) return;
    *p = (Pause){ .open = true, .on_row = tab == TAB_MAP, .before = 0xFF, .option = p->option };
    memcpy(p->saves.slot, slot, sizeof p->saves.slot);
    show(p, m, g, tab);
}

void pause_close(Pause *p, Menu *m) {
    p->open = false;
    m->open = MENU_CLOSED;
}

void pause_go(Pause *p, Menu *m, Game *g, PauseTab tab) {
    if (tab == p->tab || !pause_there(g, tab)) return;
    show(p, m, g, tab);
    p->on_row = true;
    m->away = true;
    g->effect = SOUND_MOVE;
}

/* Not past either end. */
static void turn_page(Pause *p, Menu *m, Game *g, int way) {
    int tab = (int)p->tab + way;
    while (tab >= 0 && tab < TAB_COUNT && !pause_there(g, (PauseTab)tab)) tab += way;
    if (tab >= 0 && tab < TAB_COUNT) pause_go(p, m, g, (PauseTab)tab);
}

void pause_saved(Pause *p, Game *g, bool done, const SaveSlot slot[SAVE_SLOTS]) { savemenu_answer(&p->saves, g, done, slot); }

static void step_inventory(Pause *p, Menu *m, Game *g, const Rom *rom, uint8_t buttons, uint8_t fresh) {
    const uint8_t place = m->place;
    menu_step(m, g, rom, buttons);
    if (!m->open) {
        p->open = false;
    } else if (fresh & BTN_UP && m->place == place) { /* nothing above it */
        p->on_row = m->away = true;
        m->say = SAY_NOTHING;
        g->effect = SOUND_MOVE;
    }
}

static void step_map(Pause *p, Menu *m, const Game *g, uint8_t buttons, uint8_t fresh) {
    worldmap_step(&p->map, p->dungeon_map ? 0 : buttons);
    if (fresh & BTN_A && has_dungeon_map(g) && change_on(g, CHANGE_WORLD_MAP)) p->dungeon_map = !p->dungeon_map;
    if (fresh & BTN_B) pause_close(p, m);
}

/* The next option that way that can be changed, or up to the row. */
static void move_option(Pause *p, const Display *d, Game *g, int way) {
    int option = (int)p->option + way;
    while (option >= 0 && option < OPTION_COUNT && !option_there(d, g, (Option)option)) option += way;
    if (option >= OPTION_COUNT) return;
    if (option < 0) p->on_row = true;
    else p->option = (Option)option;
    g->effect = SOUND_MOVE;
}

static PauseAsk step_options(Pause *p, Menu *m, Display *d, Game *g, uint8_t fresh) {
    if (!option_there(d, g, p->option)) p->option = OPTION_CRT; /* it went away: a key was pressed */
    if (fresh & BTN_B) pause_close(p, m);
    else if (fresh & (BTN_UP | BTN_DOWN)) move_option(p, d, g, fresh & BTN_UP ? -1 : 1);
    else if (fresh & (BTN_LEFT | BTN_RIGHT | BTN_A)) {
        option_change(d, g, p->option, fresh & BTN_LEFT ? -1 : 1);
        return PAUSE_OPTION;
    }
    return PAUSE_NOTHING;
}

static PauseAsk step_save(Pause *p, Menu *m, Game *g, uint8_t buttons) {
    switch (savemenu_step(&p->saves, g, buttons)) {
    case ASK_STORE: return PAUSE_SAVE;
    case ASK_BACK: pause_close(p, m); break;
    case ASK_UP:
        p->on_row = true;
        g->effect = SOUND_MOVE;
        break;
    default: break;
    }
    return PAUSE_NOTHING;
}

PauseAsk pause_step(Pause *p, Menu *m, Display *d, Game *g, const Rom *rom, uint8_t buttons, int turn) {
    if (!p->open) return PAUSE_NOTHING;
    const uint8_t fresh = buttons & (uint8_t)~p->before, sideways = BTN_LEFT | BTN_RIGHT;
    p->before = buttons;
    p->clock++;
    if (fresh & BTN_START || (fresh & BTN_SELECT && p->tab == TAB_MAP)) {
        pause_close(p, m);
        return PAUSE_NOTHING;
    }
    if (fresh & BTN_SELECT) {
        pause_go(p, m, g, TAB_MAP);
        return PAUSE_NOTHING;
    }
    /* A thumb that scrolls the map with a stick must not turn the page. */
    if (!turn && fresh & sideways && !(buttons & (BTN_UP | BTN_DOWN)) && (p->on_row || p->tab == TAB_MAP)) turn = fresh & BTN_RIGHT ? 1 : -1;
    if (turn) {
        turn_page(p, m, g, turn);
        return PAUSE_NOTHING;
    }
    if (p->tab == TAB_MAP) {
        step_map(p, m, g, buttons, fresh);
        return PAUSE_NOTHING;
    }
    if (p->on_row) {
        if (fresh & BTN_B) {
            pause_close(p, m);
        } else if (fresh & (BTN_DOWN | BTN_A)) {
            p->on_row = m->away = false;
            m->before = p->saves.before = buttons;
            g->effect = SOUND_MOVE;
        }
        return PAUSE_NOTHING;
    }
    switch (p->tab) {
    case TAB_INV: step_inventory(p, m, g, rom, buttons, fresh); return PAUSE_NOTHING;
    case TAB_OPTS: return step_options(p, m, d, g, fresh);
    default: return step_save(p, m, g, buttons);
    }
}

/* ---- the picture ---- */

void render_tabs(PauseTab tab, bool on_row, const Game *g, uint8_t out[VIEW_H][VIEW_W]) {
    for (int i = 0; i < TABS_H / 8 * COLS; i++)
        menu_draw_tile(menu_tabs[tab][on_row][i], GOLD, i % COLS * 8, i / COLS * 8, false, false, false, out);
    for (int i = 0; i < TAB_COUNT; i++) { /* no button for a page that isn't there */
        if (i == (int)tab || pause_there(g, (PauseTab)i)) continue;
        for (int y = 0; y < TAB_H; y++)
            for (int x = 0; x < TAB_W; x++) out[TAB_Y + y][TAB_X + i * TAB_APART + x] = menu_palette[GOLD][0];
    }
}

int tab_at(int x, int y) {
    if (y < 0 || y >= TABS_H || x < TAB_X) return -1;
    const int tab = (x - TAB_X) / TAB_APART;
    return tab < TAB_COUNT ? tab : -1;
}

void render_pause(const Pause *p, const Menu *m, const Display *d, const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    switch (p->tab) {
    case TAB_INV: render_menu(m, g, rom, out); break;
    case TAB_MAP:
        if (p->dungeon_map) render_dungeonmap(g, p->map.clock, out);
        else render_worldmap(g, &p->map, out);
        break;
    case TAB_OPTS: render_options(d, g, p->option, p->on_row, out); break;
    default: render_savemenu(&p->saves, rom, !p->on_row, out); break;
    }
    render_tabs(p->tab, p->on_row || p->tab == TAB_MAP, g, out);
}
