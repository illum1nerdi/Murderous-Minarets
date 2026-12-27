#include "status.h"

#include "status_art.h"
#include "world.h"

/* Where the changing parts are, in tiles from the bar's upper left. */
enum {
    COLS = 32, ROWS = (VIEW_H - STATUS_TOP) / 8,
    HP_COL = 5, HP_MAX_COL = 9, LUDDER_COL = 26, GAUGE_COL = 2, SWORD_COL = 15, BELL_COL = 19,
    GAUGE_TILES = 11, GAUGE_PIXELS = 82, GAUGE_END = 5 /* pixels in the tile at either end */
};
enum { BELL_IN_TOWER, BELL_CARRIED, BELL_BURNED };

typedef uint8_t Names[ROWS][COLS];

static void put_number(Names names, int col, int value) {
    for (int div = 100; div; div /= 10) names[1][col++] = status_digit[value / div % 10];
}

/* Any health at all lights at least one pixel. */
static void put_gauge(Names names, int hp, int hp_max) {
    int lit = hp_max ? (hp * GAUGE_PIXELS + hp_max - 1) / hp_max : 0;
    for (int i = 0; i < GAUGE_TILES; i++) {
        const bool first = i == 0, last = i == GAUGE_TILES - 1;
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
        const int state = g->bells_burned >> i & 1 ? BELL_BURNED : g->bells_taken >> i & 1 ? BELL_CARRIED : BELL_IN_TOWER;
        const int first = i & 1, count = i & 1 ? 2 : 1;
        for (int part = first; part < first + count; part++)
            for (int row = 0; row < 2; row++) names[2 + row][BELL_COL + i / 2 * 3 + part] = status_bell[state * 6 + row * 3 + part];
    }
}

void render_status(const Game *g, uint8_t out[VIEW_H][VIEW_W]) {
    Names names;
    for (int i = 0; i < ROWS * COLS; i++) names[i / COLS][i % COLS] = status_name[i];
    put_number(names, HP_COL, g->hp);
    put_number(names, HP_MAX_COL, g->hp_max);
    put_number(names, LUDDER_COL, g->coins);
    put_gauge(names, g->hp, g->hp_max);
    put_sword(names, sword_kind(g));
    put_bells(names, g);

    for (int y = 0; y < ROWS * 8; y++) {
        for (int x = 0; x < VIEW_W; x++) {
            const uint8_t *tile = status_tile[names[y / 8][x / 8]];
            const int palette = status_block[y / 16 * 16 + x / 16];
            const int c = (tile[y & 7] >> (7 - (x & 7)) & 1) | (tile[(y & 7) + 8] >> (7 - (x & 7)) & 1) << 1;
            const int color = palette == 2 && c == 1 ? status_steel[sword_kind(g)] : status_palette[palette][c];
            out[STATUS_TOP + y][x] = (uint8_t)(color >= g->fade * 16 ? color - g->fade * 16 : 0x0F);
        }
    }
}
