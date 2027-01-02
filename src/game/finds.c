#include "finds.h"

#include "art.h"
#include "item_art.h"
#include "rich_art.h"
#include "treasures.h"
#include "world.h"
#include "worldmap.h"

#include <stdio.h>

enum { REACH = 12, HOLD_STEPS = 100, FRONT_BOTTOM = 0x2C, FRONT_TOP = 0x3C };
enum { BLACK = 0x0F, WHITE = 0x30 };

/* Sprites of four tiles with one palette each. */
static const struct {
    uint8_t colors[4];
    char art[16][17];
} PICTURES[2] = {
    { { 0, 0x0F, 0x17, 0x37 }, { /* a parchment, rolled at both ends */
        "................",
        ".11111111111111.",
        "1333333333333331",
        "1322222222222231",
        ".11111111111111.",
        "..133333333331..",
        "..132223333331..",
        "..132323333231..",
        "..132222223331..",
        "..133332323231..",
        "..133332222331..",
        ".11111111111111.",
        "1333333333333331",
        "1322222222222231",
        ".11111111111111.",
        "................",
    } },
    { { 0, 0x0F, 0x27, 0x30 }, { /* a gold case and a needle */
        "......1111......",
        "......1221......",
        "....11111111....",
        "...1222222221...",
        "..122333333221..",
        ".12233333313221.",
        ".12333333113321.",
        ".12333321133321.",
        ".12333211233321.",
        ".12333112333321.",
        ".12331133333321.",
        ".12231333333221.",
        "..122333333221..",
        "...1222222221...",
        "....11111111....",
        "................",
    } },
};

static int item_here(const Game *g) {
    return g->room.id == ROOM_MAZE && change_on(g, CHANGE_MAP_ITEMS) ? map_find(&g->map, g->map.cell) : FIND_NONE;
}

static const Dropped *dropped(const Game *g, int item) {
    return &g->map.dropped[g->map.dungeon][item - 1];
}

bool finds_slay(Game *g, int slot, int x, int y) {
    if (g->room.id != ROOM_MAZE || !change_on(g, CHANGE_MAP_ITEMS)) return false;
    uint8_t *kills = &g->map.maze_kills[g->map.dungeon];
    const uint16_t bit = (uint16_t)(1u << g->map.dungeon);
    const unsigned odds = (unsigned)(FIND_ODDS - *kills * FIND_STEP);
    if (odds > FIND_STEP) ++*kills;
    if (g->map.find_fell) return false;
    bool falls[FIND_KINDS];
    uint32_t seed = g->seed + (uint32_t)slot * 0x9E3779B9u + g->clock;
    for (int item = FIND_MAP; item <= FIND_COMPASS; item++) {
        seed = seed * 1103515245u + 12345u;
        falls[item - 1] = (seed >> 16) % odds == 0 && !((item == FIND_MAP ? g->map.dungeon_maps : g->map.compasses) & bit);
    }
    if (!falls[0] && !falls[1]) return false;
    seed = seed * 1103515245u + 12345u;
    const int which = falls[0] && falls[1] ? (int)(seed >> 16 & 1) : falls[1]; /* never both: either is as likely */
    coins_ground(g, &x, &y);
    g->map.dropped[g->map.dungeon][which] = (Dropped){ .lies = true, .cell = g->map.cell, .x = (uint8_t)x, .y = (uint8_t)y };
    g->map.find_fell = true;
    *kills /= 2;
    return true;
}

static void hold_up(Game *g) {
    g->found_clock = HOLD_STEPS;
    g->sword = g->second = g->mace = (Sword){ 0 };
    g->shown_dir = FACE_DOWN;
    g->frame_bottom = FRONT_BOTTOM;
    g->frame_top = FRONT_TOP;
    g->frame_between = false;
}

void finds_enter(Game *g) {
    g->map.find_fell = false;
    for (int i = 0; i < ENTRANCE_COUNT; i++)
        for (int k = 0; k < FIND_KINDS; k++) g->map.dropped[i][k] = (Dropped){ 0 };
}

static void grow_old(Game *g) {
    for (int k = 0; k < FIND_KINDS; k++) {
        Dropped *drop = &g->map.dropped[g->map.dungeon][k];
        if (drop->lies && ++drop->age >= FIND_STAYS) drop->lies = false;
    }
}

void finds_take(Game *g) {
    grow_old(g);
    const int item = item_here(g);
    if (item == FIND_NONE || g->leaving != LEAVE_NO) return;
    const int dx = g->x - dropped(g, item)->x, dy = g->y - dropped(g, item)->y;
    if (dx <= -REACH || dx >= REACH || dy <= -REACH || dy >= REACH) return;
    const uint16_t bit = (uint16_t)(1u << g->map.dungeon);
    g->map.dropped[g->map.dungeon][item - 1].lies = false;
    if (item == FIND_MAP) g->map.dungeon_maps |= bit;
    else g->map.compasses |= bit;
    g->found = (uint8_t)item;
    g->effect = SOUND_FOUND;
    hold_up(g);
}

void finds_show_item(Game *g, int item) {
    g->found_item = (uint8_t)item;
    hold_up(g);
}

/* The music comes back in finds_hold. */
static void fanfare(Game *g, int found) {
    enum { TUNE_STEPS = 121, NEW_TUNE_STEPS = 188 }; /* how long SOUND_START plays */
    g->found = (uint8_t)found;
    g->found_clock = change_on(g, CHANGE_NEW_MUSIC) ? NEW_TUNE_STEPS : TUNE_STEPS;
    g->jingle = SOUND_START;
}

void finds_show_heart(Game *g) {
    fanfare(g, FOUND_HEART);
}

void finds_show_treasure(Game *g, int item) {
    finds_show_item(g, item);
    fanfare(g, FOUND_TREASURE);
}

bool finds_hold(Game *g, const Rom *rom) {
    if (!g->found_clock) return false;
    if (--g->found_clock) return true;
    if (g->found == FOUND_HEART || g->found == FOUND_TREASURE) game_music(g, rom); /* the tune took its place */
    g->found = g->found_item = 0;
    return true;
}

void draw_find(int item, bool rich, int x, int y, Color out[VIEW_H][VIEW_W]) {
    uint8_t dots[16][16];
    for (int row = 0; row < 16; row++)
        for (int col = 0; col < 16; col++) {
            const char c = PICTURES[item - 1].art[row][col];
            dots[row][col] = c == '.' ? ART_CLEAR : PICTURES[item - 1].colors[c - '0'];
            if (c != '.' && !rich) out[y + row][x + col] = dots[row][col];
        }
    if (rich) rich_draw(rich_thing(dots[0], 16, 16, 16, RICH_THING), 0, x, y, out);
}

void render_find(const Game *g, Color out[VIEW_H][VIEW_W]) {
    const int item = item_here(g);
    if (item == FIND_NONE || (dropped(g, item)->age > FIND_STAYS - DROP_BLINK && (g->clock >> 2 & 1))) return;
    draw_find(item, art_rich(g), dropped(g, item)->x, dropped(g, item)->y, out);
}

void render_held_up(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    if (g->found == FIND_MAP || g->found == FIND_COMPASS) draw_find(g->found, art_rich(g), g->x, g->y - 33, out);
    if (g->found_item && g->new_art) art_item(g, rom, g->found_item, g->x, g->y - 33, out);
    else if (g->found_item) render_sprite(g, rom, TREASURE_FRAME, g->x, g->y - 33, out);
}

void render_found(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    if (!g->found && !g->found_item && !g->hands_full) return;
    enum { TOP = 52, HEIGHT = 24 }; /* clear of the minimap, for the long ones */
    char text[VIEW_W / 8 - 1];
    const char *what = g->found == FOUND_HEART ? "HP MAX INCREASED" : g->found == FIND_MAP ? "DUNGEON MAP" : g->found == FIND_COMPASS ? "COMPASS"
                     : g->found_item && item_curses(g, g->found_item) ? "CURSED SHIELD" : g->found_item ? item_name(rom, g->found_item) : "YOUR HANDS ARE FULL";
    snprintf(text, sizeof text, "%s%s", g->found == FOUND_TREASURE ? "ACQUIRED " : "", what);
    int length = 0;
    while (text[length]) length++;
    const int width = length * 8 + 16, left = (VIEW_W - width) / 2;
    for (int y = 0; y < HEIGHT; y++)
        for (int x = 0; x < width; x++) {
            const bool edge = x == 1 || x == width - 2 || y == 1 || y == HEIGHT - 2;
            const bool outside = x == 0 || x == width - 1 || y == 0 || y == HEIGHT - 1;
            out[TOP + y][left + x] = edge && !outside ? WHITE : BLACK;
        }
    worldmap_text(text, left + 8, TOP + 8, out);
}

int exit_glow(const Game *g, unsigned clock) {
    enum { GOLD = 0x27, PALE = 0x37, FLICKER = 16 };
    if (!g->inv.fire_magic || !map_exit_shown(&g->map)) return 0;
    return clock / FLICKER % 2 ? PALE : GOLD;
}

int way_shown(const Game *g) {
    const bool there = map_place(&g->map, g->map.room, g->map.screen).sheet >= SHEET_DUNGEON_1;
    return there && g->inv.orange_crystal && change_on(g, CHANGE_ORANGE_CRYSTAL) ? g->map.way_out : -1;
}
