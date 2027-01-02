#include "dungeonmap.h"

#include "art.h"
#include "finds.h"
#include "menu_draw.h"
#include "world.h"
#include "worldmap.h"

/* A cell is a tile and a half wide, so two by two of them take three by three
 * tiles. The cells share one palette; tests/finds_check.c counts the tiles. The
 * marks are sprites. */
enum { SIZE = 12, LEFT = 8, TOP = 40, MAP_SIZE = SIZE * MAZE_SIZE, DOOR = 4, SHOWN = 24, HIDDEN = 12 };
enum { TITLE_Y = 24, PANEL_X = DUNGEONMAP_PANEL_X, ITEMS_Y = 44, KEY_Y = 76, KEY_STEP = 16 };
enum { BLACK = 0x0F, GREY = 0x00, BLUE = 0x1C, WHITE = 0x30, GREEN = 0x2A };

enum { MARK_YOU = MARK_TAKEN + 1, MARK_HOLE };

static const struct {
    const char *name;
    uint8_t colors[4];
    char art[8][9];
} MARKS[] = {
    [MARK_SHOP] = { "SHOP", { 0, 0x0F, 0x16, 0x30 }, { /* a house with a red roof */
        "...11...", "..1221..", ".122221.", "12222221", "13333331", "13311331", "13311331", "11111111" } },
    [MARK_ITEM] = { "ITEM", { 0, 0x0F, 0x27, 0x37 }, { /* a chest */
        "........", ".111111.", "13333331", "12222221", "11133111", "12233221", "12222221", "11111111" } },
    [MARK_EXIT] = { "EXIT", { 0, 0x0F, 0x2A, 0x30 }, {
        "...11...", "..1221..", ".122221.", "12222221", "11122111", "..1221..", "..1221..", "..1111.." } },
    [MARK_TAKEN] = { "DONE", { 0, 0x0F, 0x27, 0x30 }, { /* the chest under a check */
        "......13", ".1111133", "12221331", "13113311", "13333121", "11331221", "12112221", "11111111" } },
    [MARK_YOU] = { "YOU", { 0, 0x0F, 0x27, 0x30 }, {
        "11111111", "12222221", "12222221", "12222221", "12222221", "12222221", "12222221", "11111111" } },
    [MARK_HOLE] = { "HOLE", { 0, 0x0F, 0x0F, 0x0F }, {
        "..1111..", ".111111.", "11111111", "11111111", "11111111", "11111111", ".111111.", "..1111.." } },
};

static void box(int x, int y, int w, int h, int color, Color out[VIEW_H][VIEW_W]) {
    for (int row = y; row < y + h; row++)
        for (int col = x; col < x + w; col++) out[row][col] = (uint8_t)color;
}

/* Visited cells have white walls; those known from the Map are grey, with dark ones. */
static void draw_cell(const MazeCell *cell, bool visited, int x, int y, Color out[VIEW_H][VIEW_W]) {
    enum { GAP = (SIZE - DOOR) / 2 };
    const int fill = visited ? BLUE : GREY;
    box(x, y, SIZE, SIZE, visited ? WHITE : BLACK, out);
    box(x + 1, y + 1, SIZE - 2, SIZE - 2, fill, out);
    if (cell->open[SIDE_UP]) box(x + GAP, y, DOOR, 1, fill, out);
    if (cell->open[SIDE_DOWN]) box(x + GAP, y + SIZE - 1, DOOR, 1, fill, out);
    if (cell->open[SIDE_LEFT]) box(x, y + GAP, 1, DOOR, fill, out);
    if (cell->open[SIDE_RIGHT]) box(x + SIZE - 1, y + GAP, 1, DOOR, fill, out);
}

static void draw_mark(int mark, int x, int y, Color out[VIEW_H][VIEW_W]) {
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 8; col++)
            if (MARKS[mark].art[row][col] != '.') out[y + row][x + col] = MARKS[mark].colors[MARKS[mark].art[row][col] - '0'];
}

void draw_pin(Pin pin, int x, int y, Color out[VIEW_H][VIEW_W]) {
    static const uint8_t mark[PIN_COUNT] = { [PIN_YOU] = MARK_YOU, [PIN_SHOP] = MARK_SHOP, [PIN_DUNGEON] = MARK_HOLE };
    if (pin != PIN_NONE) draw_mark(mark[pin], x, y, out);
}

static void draw_key(int mark, int line, Color out[VIEW_H][VIEW_W]) {
    draw_mark(mark, PANEL_X, KEY_Y + line * KEY_STEP, out);
    worldmap_text(MARKS[mark].name, PANEL_X + 9, KEY_Y + line * KEY_STEP, out);
}

/* Two dots wide around a cell, over the edges of the ones beside it: two sprites of 8x16. */
static void draw_ring(int x, int y, int color, Color out[VIEW_H][VIEW_W]) {
    enum { WIDE = SIZE + 4 };
    box(x - 2, y - 2, WIDE, 2, color, out);
    box(x - 2, y + SIZE, WIDE, 2, color, out);
    box(x - 2, y - 2, 2, WIDE, color, out);
    box(x + SIZE, y - 2, 2, WIDE, color, out);
}

bool in_dungeon(const Game *g) {
    return g->room.id == ROOM_MAZE || g->room.id == ROOM_MAZE_SHOP;
}

/* Where a cell is drawn. Smaller dungeons stand in the middle under their name. */
static void cell_spot(const Map *map, int cell, int *x, int *y) {
    int col, row, cols, rows;
    maze_place(map->maze, (uint8_t)cell, &col, &row);
    maze_size(map->maze, &cols, &rows);
    *x = LEFT + ((MAZE_SIZE - cols) / 2 + col) * SIZE;
    *y = TOP + (rows - 1 - row) * SIZE;
}

void render_dungeonmap(const Game *g, unsigned clock, Color out[VIEW_H][VIEW_W]) {
    const Map *map = &g->map;
    box(0, 0, VIEW_W, VIEW_H, BLACK, out);
    int cols, rows;
    maze_size(map->maze, &cols, &rows);
    const int left = LEFT + (MAZE_SIZE - cols) / 2 * SIZE;
    box(left - 4, TOP - 4, cols * SIZE + 8, rows * SIZE + 8, WHITE, out);
    box(left - 3, TOP - 3, cols * SIZE + 6, rows * SIZE + 6, BLACK, out);
    if (art_rich(g)) menu_draw_frame(left - 5, TOP - 5, left + cols * SIZE + 4, TOP + rows * SIZE + 4, true, out);

    const char *name = area_name[AREA_DUNGEON_1 + map->dungeon];
    int length = 0;
    while (name[length]) length++;
    worldmap_text(name, LEFT + (MAP_SIZE / 8 - length) / 2 * 8, TITLE_Y, out);

    const bool compass = map->compasses >> map->dungeon & 1;
    bool listed[MARK_TAKEN + 1] = { [MARK_SHOP] = compass, [MARK_ITEM] = compass, [MARK_EXIT] = compass || map_exit_shown(map) };
    for (int i = 0; i < MAZE_CELLS; i++) {
        if (!maze_has(map->maze, (uint8_t)i)) continue;
        int x, y;
        cell_spot(map, i, &x, &y);
        const MapSeen seen = map_seen(map, ROOM_MAZE, i);
        if (seen != SEEN_NO) {
            const MazeCell cell = maze_cell(map->maze, (uint8_t)i);
            draw_cell(&cell, seen == SEEN_VISITED, x, y, out);
        }
        const MapMark mark = map_mark(map, (MapSquare){ ROOM_MAZE, i });
        listed[mark] = true;
        if (i == map->cell) {
            if (clock % (SHOWN + HIDDEN) < SHOWN) {
                draw_mark(MARK_YOU, x + 2, y + 2, out);
                continue;
            }
        }
        if (mark != MARK_NONE) draw_mark(mark, x + 2, y + 2, out);
    }

    const int glow = exit_glow(g, clock);
    int out_x, out_y;
    cell_spot(map, maze_out(map->maze), &out_x, &out_y);
    if (glow) draw_ring(out_x, out_y, glow, out);

    if (map->dungeon_maps >> map->dungeon & 1) draw_find(FIND_MAP, art_rich(g), PANEL_X, ITEMS_Y, out);
    draw_key(MARK_YOU, 0, out);
    if (compass) draw_find(FIND_COMPASS, art_rich(g), PANEL_X + 20, ITEMS_Y, out);
    for (int mark = MARK_SHOP, line = 1; mark <= MARK_TAKEN; mark++)
        if (listed[mark]) draw_key(mark, line++, out);
}

void draw_dungeon_way(const Game *g, unsigned clock, Color out[VIEW_H][VIEW_W]) {
    enum { LENGTH = 7, PAST = 2 }; /* its point reaches into the next cell */
    static const uint8_t half[LENGTH] = { 1, 1, 1, 4, 3, 2, 1 };
    const int side = way_shown(g);
    if (side < 0 || clock % (SHOWN + HIDDEN) >= SHOWN) return;
    int x, y;
    cell_spot(&g->map, g->map.cell, &x, &y);
    for (int i = 0; i < LENGTH; i++) {
        const int across = SIZE / 2 - half[i], width = half[i] * 2, ahead = SIZE + PAST - LENGTH + i, back = SIZE - 1 - ahead;
        switch (side) {
        case SIDE_UP: box(x + across, y + back, width, 1, GREEN, out); break;
        case SIDE_RIGHT: box(x + ahead, y + across, 1, width, GREEN, out); break;
        case SIDE_DOWN: box(x + across, y + ahead, width, 1, GREEN, out); break;
        default: box(x + back, y + across, 1, width, GREEN, out);
        }
    }
}
