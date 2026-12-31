#include "status.h"

#include "art.h"
#include "bells.h"
#include "rich_art.h"
#include "status_art.h"
#include "world.h"

#include <string.h>

/* Where the changing parts are, in tiles from the bar's upper left. */
enum {
    COLS = 32, ROWS = (VIEW_H - STATUS_TOP) / 8,
    HP_COL = 6, HP_MAX_COL = 10, LUDDER_COL = 27, GAUGE_COL = 2, SWORD_COL = 15, BELL_COL = 19,
    GAUGE_TILES = 11, GAUGE_END = 5 /* pixels in the tile at either end */
};
enum { BELL_IN_TOWER, BELL_CARRIED, BELL_BURNED };

enum { BELL_COLS = 11, SPELLS_SHOWN = 3, SPELL_APART = 4, BROKEN_NECKLACE = SPELL_COUNT, RED = 10 };

typedef uint8_t Names[ROWS][COLS];

static void put_number(Names names, int col, int value) {
    for (int div = 100; div; div /= 10) names[1][col++] = status_digit[value / div % 10];
}

/* Any health at all lights at least one pixel. The gauge is a tile shorter for each necklace
 * at its end: the Agate Necklace he has used, then the Red one that would save him. */
static void put_gauge(Names names, Names palettes, int hp, int hp_max, bool agate, bool necklace) {
    const int tiles = GAUGE_TILES - agate - necklace, pixels = (tiles - 2) * 8 + GAUGE_END * 2;
    int lit = hp_max ? (hp * pixels + hp_max - 1) / hp_max : 0;
    names[3][GAUGE_COL + tiles - 1] = names[3][GAUGE_COL + GAUGE_TILES - 1];
    for (int row = 2; row < 4; row++) {
        if (agate) names[row][GAUGE_COL + tiles] = status_agate[row - 2], palettes[row][GAUGE_COL + tiles] = 0;
        if (necklace) names[row][GAUGE_COL + GAUGE_TILES - 1] = status_necklace[row - 2];
    }
    for (int i = 0; i < tiles; i++) {
        const bool first = i == 0, last = i == tiles - 1;
        const int room = first || last ? GAUGE_END : 8, here = lit < room ? lit : room;
        names[2][GAUGE_COL + i] = status_gauge[first ? 0 : last ? 2 : 1][here];
        lit -= here;
    }
}

static void put_sword(Names names, int kind) {
    for (int i = 0; i < 4; i++) names[1 + i / 2][SWORD_COL + i % 2] = status_sword[kind * 4 + i];
}

/* Bells are a tile and a half apart: two of them take three tiles. */
static void put_bells(Names names, const Game *g) {
    for (int i = 0; i < BELL_COUNT; i++) {
        const int state = bells_shown_burned(g) >> i & 1 ? BELL_BURNED : bells_shown(g) >> i & 1 ? BELL_CARRIED : BELL_IN_TOWER;
        const int first = i & 1 ? 2 : 0, count = i & 1 ? 1 : 2;
        for (int part = first; part < first + count; part++)
            for (int row = 0; row < 2; row++) names[2 + row][BELL_COL + i / 2 * 3 + part] = status_bell[state * 6 + row * 3 + part];
    }
}

/* The spells that wear off take the bells' place: up to three, the first to end first. */
static void put_spells(Names names, Names palettes, const Game *g) {
    int last = -1, last_left = -1; /* the one put before */
    for (int place = 0; place < SPELLS_SHOWN; place++) {
        int next = -1, next_left = 0;
        for (int i = 0; i < SPELLS_TIMED; i++) {
            const int left = spell_left(g, (Spell)i);
            if (!left || left < last_left || (left == last_left && i <= last)) continue;
            if (next < 0 || left < next_left) next = i, next_left = left;
        }
        if (next < 0) return;
        if (place == 0)
            for (int i = 0; i < BELL_COLS * 2; i++) names[2 + i / BELL_COLS][BELL_COL + i % BELL_COLS] = status_empty[i / BELL_COLS];
        const int col = BELL_COL + place * SPELL_APART, seconds = spell_seconds(g, (Spell)next);
        const bool curse = next == SPELL_CURSE;
        if (curse) {
            for (int i = 0; i < 4; i++) names[2 + i / 2][col - 1 + i % 2] = status_curse[(place > 0) * 4 + i];
        } else {
            const uint8_t *icon = status_spell[next == SPELL_BLUE_NECKLACE && g->inv.necklace_broke ? BROKEN_NECKLACE : next];
            names[2][col] = icon[1];
            palettes[2][col] = icon[0];
        }
        const uint8_t (*digit)[2] = status_second + (curse ? RED : 0);
        for (int row = 0; row < 2; row++) {
            if (seconds >= 10) names[2 + row][col + 1] = digit[seconds / 10][row];
            names[2 + row][col + (seconds >= 10 ? 2 : 1)] = digit[seconds % 10][row];
        }
        last = next;
        last_left = next_left;
    }
}

void render_status(const Game *g, Color out[VIEW_H][VIEW_W]) {
    Names names, palettes;
    for (int i = 0; i < ROWS * COLS; i++) {
        names[i / COLS][i % COLS] = status_name[i];
        palettes[i / COLS][i % COLS] = status_block[i / COLS / 2 * 16 + i % COLS / 2];
    }
    put_number(names, HP_COL, g->hp);
    put_number(names, HP_MAX_COL, g->hp_max);
    put_number(names, LUDDER_COL, g->coins);
    put_gauge(names, palettes, g->hp, g->hp_max, g->inv.agate && change_on(g, CHANGE_AGATE_ICON), necklace_guards(g));
    put_sword(names, sword_kind(g));
    put_bells(names, g);
    if (change_on(g, CHANGE_TIMERS)) put_spells(names, palettes, g);

    for (int y = 0; y < ROWS * 8; y++) {
        for (int x = 0; x < VIEW_W; x++) {
            const uint8_t *tile = status_tile[names[y / 8][x / 8]];
            const int palette = palettes[y / 8][x / 8];
            const int c = (tile[y & 7] >> (7 - (x & 7)) & 1) | (tile[(y & 7) + 8] >> (7 - (x & 7)) & 1) << 1;
            const int color = palette == 2 && c == 1 ? status_steel[sword_kind(g)] : status_palette[palette][c];
            out[STATUS_TOP + y][x] = (Color)color;
        }
    }
    if (art_rich(g)) rich_window(out[STATUS_TOP], VIEW_W, ROWS * 8, VIEW_W);
    for (int y = STATUS_TOP; g->fade && y < STATUS_TOP + ROWS * 8; y++)
        for (int x = 0; x < VIEW_W; x++) out[y][x] = color_faded(out[y][x], g->fade);
}

void render_status_wide(const Game *g, WidePicture *out) {
    static Color bar[VIEW_H][VIEW_W];
    render_status(g, bar);
    for (int y = STATUS_TOP; y < VIEW_H; y++) {
        color_fill(out->dot[y], COLOR_BLACK, out->w);
        memcpy(out->dot[y] + (out->w - VIEW_W) / 2, bar[y], sizeof bar[y]);
    }
}
