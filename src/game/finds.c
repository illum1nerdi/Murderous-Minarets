#include "finds.h"

#include "art.h"
#include "treasures.h"
#include "world.h"
#include "worldmap.h"

enum { ITEM_X = 0x78, ITEM_Y = 0x98, REACH = 12, HOLD_STEPS = 100, FRONT_BOTTOM = 0x2C, FRONT_TOP = 0x3C };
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

static void hold_up(Game *g) {
    g->found_clock = HOLD_STEPS;
    g->sword = g->second = (Sword){ 0 };
    g->shown_dir = FACE_DOWN;
    g->frame_bottom = FRONT_BOTTOM;
    g->frame_top = FRONT_TOP;
    g->frame_between = false;
}

void finds_take(Game *g) {
    const int item = item_here(g), dx = g->x - ITEM_X, dy = g->y - ITEM_Y;
    if (item == FIND_NONE || g->leaving != LEAVE_NO || dx <= -REACH || dx >= REACH || dy <= -REACH || dy >= REACH) return;
    const uint16_t bit = (uint16_t)(1u << g->map.dungeon);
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

bool finds_hold(Game *g) {
    if (!g->found_clock) return false;
    if (--g->found_clock == 0) g->found = g->found_item = 0;
    return true;
}

void draw_find(int item, int x, int y, uint8_t out[VIEW_H][VIEW_W]) {
    for (int row = 0; row < 16; row++)
        for (int col = 0; col < 16; col++) {
            const char c = PICTURES[item - 1].art[row][col];
            if (c != '.') out[y + row][x + col] = PICTURES[item - 1].colors[c - '0'];
        }
}

void render_find(const Game *g, uint8_t out[VIEW_H][VIEW_W]) {
    const int item = item_here(g);
    if (item != FIND_NONE) draw_find(item, ITEM_X, ITEM_Y, out);
}

void render_found(const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    if (!g->found && !g->found_item && !g->hands_full) return;
    if (g->found) draw_find(g->found, g->x, g->y - 33, out);
    if (g->found_item && g->new_art) art_item(g->found_item, g->x, g->y - 33, out);
    else if (g->found_item) render_sprite(&g->room, rom, TREASURE_FRAME, g->x, g->y - 33, out);

    enum { TOP = 40, HEIGHT = 24 };
    const char *text = g->found == FIND_MAP ? "DUNGEON MAP" : g->found ? "COMPASS"
                     : g->found_item ? item_name[g->found_item] : "YOUR HANDS ARE FULL";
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
