#include "savemenu.h"

#include "bells.h"
#include "buttons.h"
#include "item_art.h"
#include "menu_art.h"
#include "world.h"

#include <stdio.h>
#include <string.h>

void savemenu_open(SaveMenu *m, SaveMenuUse use, const Game *g, const SaveSlot slot[SAVE_SLOTS]) {
    *m = (SaveMenu){ .use = use, .before = 0xFF };
    memcpy(m->slot, slot, sizeof m->slot);
    if (use == SAVEMENU_LOAD) {
        const int latest = save_latest(slot);
        m->place = (uint8_t)(latest < 0 ? 0 : latest);
    } else if (g->own_slot) {
        m->place = g->own_slot - 1;
    } else {
        while (m->place < SAVE_SLOTS - 1 && slot[m->place].state != SLOT_EMPTY) m->place++;
        if (slot[m->place].state != SLOT_EMPTY) m->place = 0;
    }
}

SaveMenuAsk savemenu_step(SaveMenu *m, Game *g, uint8_t buttons) {
    const uint8_t fresh = buttons & (uint8_t)~m->before;
    m->before = buttons;
    m->clock++;
    if (!fresh) return ASK_NOTHING;
    const SaveSlot *here = &m->slot[m->place];
    const bool was_sure = m->sure;
    m->sure = false;
    m->note = SAVE_NOTE_NONE;
    if (fresh & (BTN_A | BTN_START)) {
        if (m->use == SAVEMENU_LOAD) return here->state == SLOT_GOOD ? ASK_LOAD : ASK_NOTHING;
        const SaveAnswer answer = save_check(g);
        if (answer != SAVE_READY) {
            m->note = answer == SAVE_TAKE_BELL ? SAVE_NOTE_TAKE_BELL : SAVE_NOTE_NOT_NOW;
            return ASK_NOTHING;
        }
        if (here->state == SLOT_EMPTY || g->own_slot == m->place + 1 || was_sure) return ASK_STORE;
        m->sure = true;
        return ASK_NOTHING;
    }
    if (fresh & BTN_B) return was_sure ? ASK_NOTHING : ASK_BACK;
    if (fresh & BTN_UP && m->place == 0) return ASK_UP;
    const int to = m->place + (fresh & BTN_DOWN ? 1 : 0) - (fresh & BTN_UP ? 1 : 0);
    if (to != m->place && to < SAVE_SLOTS) {
        m->place = (uint8_t)to;
        g->effect = SOUND_MOVE;
    }
    return ASK_NOTHING;
}

void savemenu_answer(SaveMenu *m, Game *g, bool done, const SaveSlot slot[SAVE_SLOTS]) {
    memcpy(m->slot, slot, sizeof m->slot);
    m->note = done ? SAVE_NOTE_DONE : SAVE_NOTE_FAILED;
    if (done) g->effect = SOUND_FOUND;
}

/* ---- the picture ---- */

typedef uint8_t Picture[VIEW_H][VIEW_W];

enum { WHITE_TEXT, GOLD_TEXT };
enum { GOLD = 0, RED = 1, BLACK = 0x0F, TILE = 8, SLOT_ROWS = 7, FIRST_ROW = SAVEMENU_TOP / TILE, LINE_ROW = 26, TEXT_COL = 5, LEFT = 8, RIGHT = 247 };

static void draw_tile(int number, int palette, bool dim, int x, int y, Picture out) {
    const uint8_t *tile = menu_tile[number];
    for (int row = 0; row < TILE; row++)
        for (int col = 0; col < TILE; col++) {
            const int c = (tile[row] >> (7 - col) & 1) | (tile[row + 8] >> (7 - col) & 1) << 1;
            out[y + row][x + col] = menu_palette[palette][dim && c ? 1 : c];
        }
}

static void draw_words(const char *text, int col, int row, int font, bool dim, Picture out) {
    int count = 0;
    for (; text[count]; count++) draw_tile(menu_font[font][buttons_letter(text[count]) - ' '], GOLD, dim, (col + count) * TILE, row * TILE, out);
    buttons_draw(text, count, col * TILE, row * TILE, out);
}

/* The status bar's gold frame, or a dull one. */
static void draw_frame(int top, int bottom, bool bright, Picture out) {
    const uint8_t light = menu_palette[GOLD][bright ? 3 : 1], body = menu_palette[GOLD][bright ? 2 : 1];
    for (int y = top; y <= bottom; y++)
        for (int x = LEFT; x <= RIGHT; x++) {
            const int dx = x - LEFT < RIGHT - x ? x - LEFT : RIGHT - x, dy = y - top < bottom - y ? y - top : bottom - y;
            if (dx + dy < 1) continue;
            const int in = dx < dy ? dx : dy;
            const bool stud = bright && dx >= 2 && dx <= 3 && dy >= 2 && dy <= 3;
            out[y][x] = stud ? light : in == 0 ? (y == top || x == LEFT ? light : body) : in == 1 && bright ? body : BLACK;
        }
}

static void draw_icon(const Rom *rom, int item, int x, int y, Picture out) {
    const ItemPicture *picture = item_picture(rom, item);
    for (int row = 0; row < ITEM_ART; row++)
        for (int col = 0; col < ITEM_ART; col++) out[y + row][x + col] = (*picture)[row][col] == ART_CLEAR ? BLACK : (*picture)[row][col];
}

/* First tower first: still up there, carried, or burned. Two bells take three tiles. */
static void draw_bells(const SaveSlot *slot, int col, int row, Picture out) {
    for (int i = 0; i < BELL_COUNT; i++) {
        const uint16_t *bell = menu_bell[slot->bells_burned >> i & 1 ? 2 : slot->bells_taken >> i & 1 ? 1 : 0];
        for (int part = i & 1; part <= (i & 1) * 2; part++) draw_tile(bell[part], RED, false, (col + i / 2 * 3 + part) * TILE, row * TILE, out);
    }
}

static void draw_slot(const SaveMenu *m, const Rom *rom, int place, bool here, Picture out) {
    enum { ICONS_X = 144, ICONS_APART = 24, TIME_END = 30 };
    static const uint8_t shown[4] = { WORN_SWORD, WORN_HELMET, WORN_SHIELD, WORN_ARMOR };
    const SaveSlot *slot = &m->slot[place];
    const int row = FIRST_ROW + place * SLOT_ROWS;
    draw_frame(row * TILE + 1, (row + SLOT_ROWS) * TILE - 2, here, out);
    char text[24];
    snprintf(text, sizeof text, "%d", place + 1);
    draw_words(text, 2, row + 1, GOLD_TEXT, !here, out);
    if (here && (m->clock >> 4 & 3) != 3) draw_tile(menu_bell[1][0], RED, false, 2 * TILE, (row + 3) * TILE, out);
    if (slot->state != SLOT_GOOD) {
        draw_words(slot->state == SLOT_EMPTY ? "Empty" : "Can't be read", TEXT_COL, row + 3, WHITE_TEXT, !here, out);
        return;
    }
    draw_words(area_name[slot->area], TEXT_COL, row + 1, GOLD_TEXT, !here, out);
    const unsigned minutes = slot->seconds / 60;
    const int count = snprintf(text, sizeof text, "%u:%02u", minutes / 60, minutes % 60);
    draw_words(text, TIME_END - count, row + 1, WHITE_TEXT, !here, out);
    snprintf(text, sizeof text, "HP %d/%d", slot->hp, slot->hp_max);
    draw_words(text, TEXT_COL, row + 3, WHITE_TEXT, !here, out);
    draw_bells(slot, TEXT_COL, row + 5, out);
    for (int i = 0; i < 4; i++)
        if (slot->worn[shown[i]]) draw_icon(rom, slot->worn[shown[i]], ICONS_X + i * ICONS_APART, (row + 3) * TILE + 4, out);
}

static const char *line(const SaveMenu *m, bool active) {
    if (!active) return "Down goes to the slots.";
    switch (m->note) {
    case SAVE_NOTE_DONE: return m->use == SAVEMENU_SAVE ? "Game saved." : "";
    case SAVE_NOTE_FAILED: return m->use == SAVEMENU_SAVE ? "Saving failed." : "Loading failed.";
    case SAVE_NOTE_NOT_NOW: return "He can't save at this moment.";
    case SAVE_NOTE_TAKE_BELL: return "Take the bell first.";
    default: break;
    }
    if (m->sure) return "Replace it?   " SIGN_OK " Yes   " SIGN_BACK " No";
    if (m->use == SAVEMENU_SAVE) return SIGN_OK " Save    " SIGN_BACK " Back";
    return m->slot[m->place].state == SLOT_GOOD ? SIGN_OK " Load    " SIGN_BACK " Back" : SIGN_BACK " Back";
}

void render_savemenu(const SaveMenu *m, const Rom *rom, bool active, Picture out) {
    memset(out[m->use == SAVEMENU_SAVE ? SAVEMENU_TOP : 0], BLACK, (size_t)(VIEW_H - (m->use == SAVEMENU_SAVE ? SAVEMENU_TOP : 0)) * VIEW_W);
    if (m->use == SAVEMENU_LOAD) draw_words("LOAD GAME", 12, 1, GOLD_TEXT, false, out);
    for (int i = 0; i < SAVE_SLOTS; i++) draw_slot(m, rom, i, active && i == m->place, out);
    draw_frame(LINE_ROW * TILE - 12, LINE_ROW * TILE + 19, true, out);
    draw_words(line(m, active), 2, LINE_ROW, GOLD_TEXT, false, out);
}
