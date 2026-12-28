#include "areamap.h"

#include "buttons.h"
#include "dungeonmap.h"
#include "world.h"
#include "worldmap.h"

/* A square is two by two tiles. The marks are sprites. */
enum { SIZE = 16, DOOR = 4, LEFT = 8, TOP = 40, WIDTH = 168, HEIGHT = 192, SHOWN = 24, HIDDEN = 12 };
enum { TITLE_Y = 24, KEY_Y = 44, KEY_STEP = 16 };
enum { BLACK = 0x0F, BLUE = 0x1C, RED = 0x17, WHITE = 0x30 }; /* as on the minimap */

/* Where each sheet's squares are. */
static const struct { int8_t col, cols, rows; } SHEET[SHEET_DUNGEON_1] = {
    { 0, 9, 10 }, { 0, 2, 9 }, { -1, 2, 9 }, { 0, 2, 9 }, { 0, 2, 9 }, { -1, 2, 9 }, { -2, 3, 9 }, { -1, 3, 9 }, { 0, 1, 7 },
};

static void box(int x, int y, int w, int h, int color, uint8_t out[VIEW_H][VIEW_W]) {
    for (int row = y; row < y + h; row++)
        for (int col = x; col < x + w; col++) out[row][col] = (uint8_t)color;
}

static MapPlace place(const Game *g) { return map_place(&g->map, g->map.room, g->map.screen); }

bool areamap_there(const Game *g) {
    const int sheet = place(g).sheet;
    return change_on(g, CHANGE_AREA_MAP) && !in_dungeon(g) && sheet >= 0 && sheet < SHEET_DUNGEON_1;
}

/* A stretch of one side of a square, from a point along it. */
static void side_line(int x, int y, int side, int from, int length, int color, uint8_t out[VIEW_H][VIEW_W]) {
    switch (side) {
    case SIDE_UP: box(x + from, y, length, 1, color, out); return;
    case SIDE_RIGHT: box(x + SIZE - 1, y + from, 1, length, color, out); return;
    case SIDE_DOWN: box(x + from, y + SIZE - 1, length, 1, color, out); return;
    default: box(x, y + from, 1, length, color, out);
    }
}

/* What lies on a square he has been to. */
static Pin draw_square(const Game *g, MapPlace at, int x, int y, uint8_t out[VIEW_H][VIEW_W]) {
    const MapSquare square = map_square(at);
    if (square.room < 0) return PIN_NONE;
    const int room = map_room_shown(&g->map, square.room), fill = room == square.room ? BLUE : RED;
    if (map_seen(&g->map, room, square.screen) != SEEN_VISITED) return PIN_NONE;
    box(x, y, SIZE, SIZE, fill, out);
    for (int side = 0; side < SIDES; side++) {
        if (map_wall(at, side)) side_line(x, y, side, 0, SIZE, WHITE, out);
        /* A dark line where one screen of a room meets the next. */
        else if (side == SIDE_RIGHT || side == SIDE_DOWN) side_line(x, y, side, 1, SIZE - 2, BLACK, out);
    }
    for (int side = 0; side < SIDES; side++)
        if (map_door(&g->map, at, side)) side_line(x, y, side, (SIZE - DOOR) / 2, DOOR, fill, out);
    const int entrance = map_entrance(&g->map, square);
    if (entrance < 0) return PIN_NONE;
    return change_on(g, CHANGE_SHOP_ICONS) && map_only_shop(&g->map, entrance) ? PIN_SHOP : PIN_DUNGEON;
}

static void draw_key(Pin pin, const char *name, int line, uint8_t out[VIEW_H][VIEW_W]) {
    const int y = KEY_Y + line * KEY_STEP;
    if (pin == PIN_DUNGEON) box(AREAMAP_PANEL_X - 1, y - 1, 10, 10, BLUE, out); /* it is black */
    draw_pin(pin, AREAMAP_PANEL_X, y, out);
    worldmap_text(name, AREAMAP_PANEL_X + 10, y, out);
}

void render_areamap(const Game *g, unsigned clock, uint8_t out[VIEW_H][VIEW_W]) {
    const MapPlace here = place(g);
    box(0, 0, VIEW_W, VIEW_H, BLACK, out);
    box(LEFT - 4, TOP - 4, WIDTH + 8, HEIGHT + 8, WHITE, out);
    box(LEFT - 3, TOP - 3, WIDTH + 6, HEIGHT + 6, BLACK, out);
    const char *name = worldmap_area(g);
    int length = 0;
    while (name[length]) length++;
    worldmap_text(name, LEFT + (WIDTH / 8 - length) / 2 * 8, TITLE_Y, out);

    const int cols = SHEET[here.sheet].cols, rows = SHEET[here.sheet].rows;
    const int left = LEFT + (WIDTH - cols * SIZE) / 2, top = TOP + (HEIGHT - rows * SIZE) / 2;
    bool found[PIN_COUNT] = { false };
    for (int row = 0; row < rows; row++)
        for (int col = 0; col < cols; col++) {
            const MapPlace at = { here.sheet, SHEET[here.sheet].col + col, row };
            const int x = left + col * SIZE, y = top + (rows - 1 - row) * SIZE;
            const Pin pin = draw_square(g, at, x, y, out);
            const bool him = at.col == here.col && at.row == here.row && clock % (SHOWN + HIDDEN) < SHOWN;
            draw_pin(him ? PIN_YOU : pin, x + (SIZE - 8) / 2, y + (SIZE - 8) / 2, out);
            found[pin] = true;
        }

    int line = 0;
    draw_key(PIN_YOU, "YOU", line++, out);
    if (found[PIN_DUNGEON]) draw_key(PIN_DUNGEON, "DUNGEON", line++, out);
    if (found[PIN_SHOP]) draw_key(PIN_SHOP, "SHOP", line++, out);
    if (!change_on(g, CHANGE_WORLD_MAP)) return;
    worldmap_text(SIGN_OK " FOR", AREAMAP_PANEL_X, AREAMAP_HINT_Y, out);
    worldmap_text("WORLD", AREAMAP_PANEL_X, AREAMAP_HINT_Y + 12, out);
    worldmap_text("MAP", AREAMAP_PANEL_X, AREAMAP_HINT_Y + 24, out);
}
