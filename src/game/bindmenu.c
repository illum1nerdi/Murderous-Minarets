#include "bindmenu.h"

#include "menu_art.h"
#include "menu_draw.h"

#include <stddef.h>

enum { WAIT = 300, PLACES = ACTION_COUNT + 1 };

void bindmenu_open(BindMenu *m) {
    m->open = true;
    m->place = ACT_ATTACK;
    m->side = ON_PAD;
    m->note = NULL;
    m->waiting = 0;
    m->before = 0xFF;
    m->clock = 0;
}

void bindmenu_answer(BindMenu *m, Game *g, bool changed, bool moved) {
    m->waiting = 0;
    m->before = 0xFF;
    m->note = !changed ? "Nothing was changed." : moved ? "Changed, and another one had to move." : "Changed.";
    if (changed) g->effect = SOUND_FOUND;
}

BindAsk bindmenu_step(BindMenu *m, Game *g, uint8_t buttons) {
    const uint8_t fresh = buttons & (uint8_t)~m->before;
    m->before = buttons;
    m->clock++;
    if (m->waiting) return --m->waiting ? BIND_NOTHING : BIND_STOP;
    if (fresh & (BTN_B | BTN_START)) {
        m->open = false;
        return BIND_CLOSE;
    }
    if (fresh & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT)) {
        if (fresh & BTN_UP) m->place = (m->place + PLACES - 1) % PLACES;
        else if (fresh & BTN_DOWN) m->place = (m->place + 1) % PLACES;
        else m->side = fresh & BTN_LEFT ? ON_PAD : ON_KEYS;
        m->note = NULL;
        g->effect = SOUND_MOVE;
    } else if (fresh & BTN_A) {
        if (m->place == ACTION_COUNT) {
            m->note = "All are as they were at first.";
            g->effect = SOUND_FOUND;
            return BIND_RESET;
        }
        m->waiting = WAIT;
        return BIND_WAIT;
    }
    return BIND_NOTHING;
}

static void draw_words(const char *text, int x, int y, int font, uint8_t out[VIEW_H][VIEW_W]) {
    for (; *text; text++, x += 8) menu_draw_tile(menu_font[font][*text - ' '], GOLD, x, y, false, false, false, out);
}

void render_bindmenu(const BindMenu *m, uint8_t out[VIEW_H][VIEW_W]) {
    enum { FIRST = 32, APART = 12, NAME_X = 24, PAD_X = 128, KEY_X = 168, KEY_NAME_X = 184, HELP = 25, LINE = 28 };
    enum { LEFT = 8, RIGHT = 247, TOP = 26, MIDDLE = 191, BOTTOM = 237 }; /* the Options page's frames */
    static const char *const name[PLACES] = {
        "Up", "Down", "Left", "Right", "Attack", "Shield", "Confirm", "Back", "Pause", "Map", "Page Left", "Page Right", "Reset All",
    };
    menu_draw_screen(menu_plain_name, menu_plain_block, out);
    menu_draw_frame(LEFT, TOP, RIGHT, MIDDLE - 1, true, out);
    menu_draw_frame(LEFT, MIDDLE, RIGHT, BOTTOM, true, out);
    for (int i = 0; i < PLACES; i++) {
        const bool here = i == m->place;
        const int y = FIRST + i * APART;
        draw_words(name[i], NAME_X, y, here ? GOLD_TEXT : WHITE_TEXT, out);
        if (i == ACTION_COUNT) {
            if (here) draw_words(">", NAME_X - 8, y, GOLD_TEXT, out);
            continue;
        }
        for (int side = 0; side < CONTROL_SIDES; side++) {
            const bool chosen = here && side == (int)m->side;
            const int x = side == ON_PAD ? PAD_X : KEY_X;
            if (chosen) draw_words(">", x - 12, y, GOLD_TEXT, out);
            if (chosen && m->waiting) {
                if (m->clock >> 4 & 1) draw_words("?", x, y, GOLD_TEXT, out);
                continue;
            }
            button_draw_face(&m->row[i].face[side], side == ON_KEYS, x, y, out);
            if (side == ON_KEYS) draw_words(m->row[i].key_name, KEY_NAME_X, y, here ? GOLD_TEXT : WHITE_TEXT, out);
        }
    }
    const bool reset = m->place == ACTION_COUNT, pad = m->side == ON_PAD;
    menu_draw_help(m->waiting ? pad ? "Press a button on the controller now." : "Press a key now. Escape leaves it as it is." :
                   m->note ? m->note : reset ? "Goes back to the usual buttons and keys." :
                   m->place == ACT_CONFIRM || m->place == ACT_BACK ? pad ? "On menus, maps and in shops. For the controller." : "On menus, maps and in shops. For the keyboard." :
                   pad ? "For the controller. Its left stick always moves him." : "For the keyboard.", HELP, out);
    if (!m->waiting) menu_draw_words(reset ? SIGN_OK " Reset   " SIGN_BACK " Options" : SIGN_OK " Change  " SIGN_BACK " Options", TEXT_COL, LINE, GOLD_TEXT, out);
}
