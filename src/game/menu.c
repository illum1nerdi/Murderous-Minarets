#include "menu.h"

#include "merchant.h"

#include "bells.h"
#include "buttons.h"

#include <stdlib.h>
#include <string.h>

enum { REPEAT_AFTER = 20, REPEAT_EVERY = 8, DIRECTIONS = BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT };

bool menu_may_open(const Game *g) {
    if (g->leaving != LEAVE_NO || g->arriving || g->found_clock || g->hp == 0) return false;
    return !g->ending && (g->bell_scene == BELL_NONE || g->bell_scene == BELL_HANGS);
}

static void open(Menu *m, const Game *g, MenuKind kind) {
    if (!menu_may_open(g)) return;
    m->open = kind;
    m->away = false;
    m->place = m->first = 0;
    m->say = SAY_NOTHING;
    m->before = 0xFF;
    m->held = 0;
    m->clock = 0;
}

void menu_open_status(Menu *m, const Game *g) { open(m, g, MENU_STATUS); }

void menu_open_shop(Menu *m, const Game *g) {
    if (merchant_near(g)) open(m, g, MENU_SHOP);
}

int menu_item_at(const Menu *m, const Game *g, const Rom *rom, int place) {
    if (m->open == MENU_SHOP) return shop_offer(g, rom, place).item;
    return place < MENU_WORN ? g->inv.carried[place] : g->inv.worn[place - MENU_WORN];
}

int menu_item(const Menu *m, const Game *g, const Rom *rom) {
    return menu_item_at(m, g, rom, m->place);
}

const MenuSpot *menu_shop_spots(const Menu *m, const Game *g, const Rom *rom) {
    return shop_goods(g, rom) > SHOP_GOODS ? m->look->long_shop_spot : m->look->shop_spot;
}

int menu_shop_shown(const Game *g, const Rom *rom) {
    const int goods = shop_goods(g, rom);
    return goods < SHOP_MOST ? goods : SHOP_MOST;
}

/* Along the counter, which moves on at its ends where there is more. */
static void move_along(Menu *m, Game *g, const Rom *rom, uint8_t way) {
    const int to = m->place + (way & BTN_RIGHT ? 1 : way & BTN_LEFT ? -1 : 0);
    if (to == m->place || to < 0 || to >= shop_goods(g, rom)) return;
    g->effect = SOUND_MOVE;
    m->place = (uint8_t)to;
    m->say = SAY_NOTHING;
    if (to < m->first) m->first = (uint8_t)to;
    if (to >= m->first + SHOP_MOST) m->first = (uint8_t)(to - SHOP_MOST + 1);
}

/* To the nearest item that way: being off to the side counts more. Sideways it must be more
 * that way than up or down, so that a row stays a row. */
static void move(Menu *m, Game *g, uint8_t way) {
    const bool across = way & (BTN_LEFT | BTN_RIGHT);
    const MenuSpot *spot = m->look->status_spot, from = spot[m->place];
    int best = -1, best_cost = 0;
    for (int i = 0; i < MENU_PLACES; i++) {
        const int dx = spot[i].x - from.x, dy = spot[i].y - from.y;
        const int ahead = way & BTN_RIGHT ? dx : way & BTN_LEFT ? -dx : way & BTN_DOWN ? dy : -dy, aside = abs(across ? dy : dx);
        if (ahead <= 0 || aside > (across ? ahead : ahead * 2)) continue;
        const int cost = ahead + aside * (across ? 3 : 2);
        if (best < 0 || cost < best_cost) best = i, best_cost = cost;
    }
    if (best < 0) return;
    g->effect = SOUND_MOVE;
    m->place = (uint8_t)best;
    m->say = SAY_NOTHING;
}

/* These act on the room, so he goes back to it. */
static bool acts_at_once(int item) {
    switch (item) {
    case ITEM_FIRE_MAGIC: case ITEM_FIGURE: case ITEM_BLUE_CRYSTAL: case ITEM_GREEN_CRYSTAL: case ITEM_ORANGE_CRYSTAL: case ITEM_RED_CRYSTAL:
    case ITEM_BLUE_SCROLL: case ITEM_GREEN_SCROLL: case ITEM_ORANGE_SCROLL: case ITEM_RED_SCROLL:
    case ITEM_BLUE_NECKLACE: case ITEM_GREEN_NECKLACE: case ITEM_MAGIC_MACE:
        return true;
    default:
        return false;
    }
}

static void step_status(Menu *m, Game *g, const Rom *rom, uint8_t fresh) {
    const int item = menu_item(m, g, rom);
    if (fresh & BTN_START) {
        m->open = MENU_CLOSED;
    } else if (m->place == MENU_WORN + WORN_SHOT) {
        if (fresh & BTN_A && shot_switch(g)) g->effect = SOUND_USE;
    } else if (m->place >= MENU_WORN || !item) {
        return;
    } else if (fresh & BTN_B) { /* the second time it is gone for good */
        if (m->say == SAY_DROP) {
            item_drop(g, m->place);
            g->effect = SOUND_USE;
        }
        m->say = m->say == SAY_DROP ? SAY_NOTHING : SAY_DROP;
    } else if (fresh & BTN_A) {
        if (m->say == SAY_DROP) {
            m->say = SAY_NOTHING;
        } else if (gear_compare(g, item) != GEAR_BETTER) {
            m->say = SAY_NOTHING; /* menu_line says why */
        } else if (!item_use(g, rom, m->place)) {
            m->say = SAY_USELESS;
        } else {
            m->say = SAY_USED;
            g->effect = SOUND_USE;
            if (acts_at_once(item)) m->open = MENU_CLOSED;
        }
    }
}

static void step_shop(Menu *m, Game *g, const Rom *rom, uint8_t fresh) {
    static const uint8_t say[] = {
        [BUY_DONE] = SAY_SOLD, [BUY_NO_SHOP] = SAY_NOTHING, [BUY_ONE_ONLY] = SAY_ONE_ONLY, [BUY_NO_BETTER] = SAY_NOTHING, [BUY_FULL] = SAY_FULL, [BUY_TOO_DEAR] = SAY_TOO_DEAR,
    };
    if (fresh & (BTN_B | BTN_START)) m->open = MENU_CLOSED;
    else if (fresh & BTN_A) {
        const int item = menu_item(m, g, rom);
        const Buy answer = shop_buy(g, rom, m->place);
        m->say = say[answer];
        if (answer == BUY_DONE && item_curses(g, item)) m->say = SAY_CURSED;
        if (answer == BUY_DONE) g->effect = SOUND_FOUND;
    }
}

void menu_step(Menu *m, Game *g, const Rom *rom, uint8_t buttons) {
    if (m->open == MENU_CLOSED) return;
    const uint8_t fresh = buttons & (uint8_t)~m->before, way = buttons & DIRECTIONS;
    m->held = way && way == (m->before & DIRECTIONS) ? (uint8_t)(m->held + 1) : 0;
    if (m->held == REPEAT_AFTER + REPEAT_EVERY) m->held = REPEAT_AFTER;
    m->before = buttons;
    m->clock++;
    const uint8_t go = fresh & DIRECTIONS ? fresh & DIRECTIONS : m->held == REPEAT_AFTER ? way : 0;
    if (go && m->open == MENU_SHOP) move_along(m, g, rom, go);
    else if (go) move(m, g, go);
    if (m->open == MENU_STATUS) step_status(m, g, rom, fresh);
    else step_shop(m, g, rom, fresh);
}

const char *menu_line(const Menu *m, const Game *g, const Rom *rom) {
    switch (m->say) {
    case SAY_DROP: return SIGN_BACK " Drop it for good   " SIGN_OK " Keep";
    case SAY_USELESS: return "Nothing happens.";
    case SAY_SOLD: return "Sold! May it serve you well.";
    case SAY_CURSED: return "It was cursed!";
    case SAY_ONE_ONLY: return "Only one thing a visit.";
    case SAY_FULL: return "Your hands are full.";
    case SAY_TOO_DEAR: return "You can't afford that.";
    default: break;
    }
    const int item = menu_item(m, g, rom);
    const Gear gear = gear_compare(g, item);
    if (m->open == MENU_SHOP && !g->inv.bought && gear != GEAR_BETTER)
        return gear == GEAR_SAME ? "Yours is as good   " SIGN_BACK " Leave" : "Yours is better   " SIGN_BACK " Leave";
    if (m->open == MENU_SHOP) return g->inv.bought ? SIGN_BACK " Leave" : SIGN_OK " Buy    " SIGN_BACK " Leave";
    if (!item) return m->say == SAY_USED ? "Done." : "";
    if (m->place == MENU_WORN + WORN_SHOT && shot_behind(g))
        return shot_behind(g) == ITEM_DOUBLE_SHOT ? SIGN_OK " Switch to Double Shot" : SIGN_OK " Switch to Parallel Shot";
    if (m->place == MENU_WORN + WORN_SHIELD && is_cursed(g)) return "No use while you are cursed";
    if (m->place >= MENU_WORN) return "In use";
    if (item == ITEM_RED_NECKLACE && change_on(g, CHANGE_DEATH_SAVE)) return "Works by itself   " SIGN_BACK " Drop";
    if (gear != GEAR_BETTER) return gear == GEAR_SAME ? "Yours is as good   " SIGN_BACK " Drop" : "Yours is better   " SIGN_BACK " Drop";
    return worn_place(item) >= 0 && !item_curses(g, item) ? SIGN_OK " Wear   " SIGN_BACK " Drop" : SIGN_OK " Use    " SIGN_BACK " Drop";
}

static char *put(char *at, const char *text) {
    while (*text) *at++ = *text++;
    return at;
}

static char *put_number(char *at, int value) {
    if (value >= 10) *at++ = (char)('0' + value / 10 % 10);
    *at++ = (char)('0' + value % 10);
    return at;
}

void menu_change(const Game *g, const Rom *rom, int item, char text[MENU_CHANGE_MAX]) {
    const int place = worn_place(item);
    uint8_t worn[WORN_COUNT];
    memcpy(worn, g->inv.worn, sizeof worn);
    text[0] = 0;
    if (place < 0 || item == ITEM_CURSED_SHIELD || worn[place] == item || gear_compare(g, item) != GEAR_BETTER) return;
    if (place == WORN_SHIELD && is_cursed(g)) return; /* no gain until the curse is over */
    int before, after;
    if (place == WORN_SWORD) {
        before = sword_strength(rom, sword_kind(g));
        after = sword_strength(rom, item - ITEM_SHORT_SWORD);
    } else if (place <= WORN_ARMOR) {
        worn[place] = (uint8_t)item;
        before = defense_now(g);
        after = defense_with(g, rom, worn);
    } else {
        return;
    }
    char *at = put_number(put(text, place == WORN_SWORD ? "ATK " : "DEF "), before);
    *put_number(put(at, ">"), after) = 0;
}

void render_menu(const Menu *m, const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    if (m->open == MENU_STATUS) m->look->draw_status(m, g, rom, out);
    else if (m->open == MENU_SHOP) m->look->draw_shop(m, g, rom, out);
    else if (shop_here(g) >= 0) m->look->draw_shop_room(g, rom, out);
}
