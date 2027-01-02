#include "minimap.h"

#include "art.h"
#include "finds.h"
#include "rich_art.h"
#include "world.h"

enum { COLS = 5, ROWS = 3, SIZE = 8, EDGE = 4, WIDTH = COLS * SIZE + EDGE * 2, HEIGHT = ROWS * SIZE + EDGE * 2, LEFT = 248 - WIDTH, TOP = 16 };

/* Colors the sprite palettes hold in every room, so the NES needs no new ones. */
enum { BLACK = 0x0F, BLUE = 0x1C, RED = 0x17, WHITE = 0x30, ORANGE = 0x27 };
/* These it does need, for a dungeon's Map and Compass. */
enum { GREY = 0x00, SHOP_RED = 0x16, GREEN = 0x2A };

typedef struct {
    Color (*out)[VIEW_W];
} Pen;

static void box(Pen pen, int x, int y, int w, int h, int color) {
    for (int row = y; row < y + h; row++)
        for (int col = x; col < x + w; col++) pen.out[TOP + row][LEFT + col] = (Color)color;
}

/* A stretch of one side of a square, from a point along it. */
static void side_line(Pen pen, int x, int y, int side, int from, int length, int color) {
    switch (side) {
    case SIDE_UP: box(pen, x + from, y, length, 1, color); return;
    case SIDE_RIGHT: box(pen, x + SIZE - 1, y + from, 1, length, color); return;
    case SIDE_DOWN: box(pen, x + from, y + SIZE - 1, length, 1, color); return;
    default: box(pen, x, y + from, 1, length, color);
    }
}

/* A house with a red roof, a dot, an arrow up, and a check where the dot was. Dot and check
 * have the window's own white, so the NES needs no more sprites for them. */
static void draw_mark(Pen pen, int x, int y, MapMark mark) {
    switch (mark) {
    case MARK_SHOP:
        box(pen, x + 2, y + 2, 4, 3, SHOP_RED);
        box(pen, x + 2, y + 5, 4, 1, WHITE);
        return;
    case MARK_ITEM:
        box(pen, x + 3, y + 3, 2, 2, WHITE);
        return;
    case MARK_EXIT:
        box(pen, x + 3, y + 2, 2, 4, GREEN);
        box(pen, x + 2, y + 3, 4, 1, GREEN);
        return;
    case MARK_TAKEN:
        box(pen, x + 2, y + 3, 1, 2, WHITE);
        box(pen, x + 3, y + 4, 1, 2, WHITE);
        box(pen, x + 4, y + 3, 1, 2, WHITE);
        box(pen, x + 5, y + 2, 1, 2, WHITE);
        return;
    default: return;
    }
}

/* A cell known only from the dungeon's Map: grey, with dark walls. */
static void draw_unexplored(Pen pen, const Game *g, MapPlace at, int x, int y) {
    box(pen, x, y, SIZE, SIZE, GREY);
    for (int side = 0; side < SIDES; side++) {
        side_line(pen, x, y, side, 0, SIZE, BLACK);
    }
    for (int side = 0; side < SIDES; side++)
        if (map_door(&g->map, at, side)) side_line(pen, x, y, side, SIZE / 2 - 1, 2, GREY);
}

static void draw_square(Pen pen, const Game *g, MapPlace at, int x, int y, bool here) {
    const MapSquare square = map_square(at);
    if (square.room < 0) return;
    /* A hidden double takes the place of the room it copies, in its own color. */
    const int room = map_room_shown(&g->map, square.room);
    const bool doubled = room != square.room;
    const int entrance = map_entrance(&g->map, square);
    const bool shop = change_on(g, CHANGE_SHOP_ICONS) && (map_shop_door(&g->map, square) || (entrance >= 0 && map_only_shop(&g->map, entrance)));
    MapMark mark = shop ? MARK_SHOP : map_mark(&g->map, square);
    /* In a dungeon his own square changes between him and its mark. */
    enum { TURN = 64, HIM = 40 };
    if (here && square.room == ROOM_MAZE && g->map.seen_marks && mark != MARK_NONE && g->clock % TURN >= HIM) here = false;
    if (here) mark = MARK_NONE;
    const MapSeen seen = map_seen(&g->map, room, square.screen);
    if (seen != SEEN_VISITED) {
        if (seen == SEEN_ON_MAP) draw_unexplored(pen, g, at, x, y);
        draw_mark(pen, x, y, mark);
        return;
    }

    const int fill = doubled ? RED : BLUE;
    box(pen, x, y, SIZE, SIZE, fill);
    /* A dark line where one screen of a room meets the next. */
    if (!map_wall(at, SIDE_RIGHT)) side_line(pen, x, y, SIDE_RIGHT, 1, SIZE - 2, BLACK);
    if (!map_wall(at, SIDE_DOWN)) side_line(pen, x, y, SIDE_DOWN, 1, SIZE - 2, BLACK);
    for (int side = 0; side < SIDES; side++)
        if (map_wall(at, side)) side_line(pen, x, y, side, 0, SIZE, WHITE);
    for (int side = 0; side < SIDES; side++)
        if (map_door(&g->map, at, side)) side_line(pen, x, y, side, SIZE / 2 - 1, 2, BLACK);

    if (here) {
        box(pen, x + 2, y + 2, 4, 4, doubled ? WHITE : ORANGE); /* orange is lost on the red */
    } else if (entrance >= 0 && !shop) { /* a round hole */
        box(pen, x + 3, y + 2, 2, 4, BLACK);
        box(pen, x + 2, y + 3, 4, 2, BLACK);
    }
    draw_mark(pen, x, y, mark);
}

/* Around a square, over the edges of the ones beside it. */
static void draw_ring(Pen pen, int x, int y, int color) {
    enum { RING = SIZE + 2 };
    box(pen, x - 1, y - 1, RING, 1, color);
    box(pen, x - 1, y + SIZE, RING, 1, color);
    box(pen, x - 1, y - 1, 1, RING, color);
    box(pen, x + SIZE, y - 1, 1, RING, color);
}

/* From the prince's square out through a doorway. It blinks, as it covers what is there. */
static void draw_arrow(Pen pen, int x, int y, int side) {
    enum { LENGTH = 5 };
    static const uint8_t half[LENGTH] = { 1, 1, 3, 2, 1 };
    for (int i = 0; i < LENGTH; i++) {
        const int across = SIZE / 2 - half[i], width = half[i] * 2;
        switch (side) {
        case SIDE_UP: box(pen, x + across, y + 1 - i, width, 1, GREEN); break;
        case SIDE_RIGHT: box(pen, x + SIZE - 2 + i, y + across, 1, width, GREEN); break;
        case SIDE_DOWN: box(pen, x + across, y + SIZE - 2 + i, width, 1, GREEN); break;
        default: box(pen, x + 1 - i, y + across, 1, width, GREEN);
        }
    }
}

static void draw_frame(Pen pen) {
    box(pen, 1, 0, WIDTH - 2, HEIGHT, WHITE);
    box(pen, 0, 1, WIDTH, HEIGHT - 2, WHITE);
    box(pen, 2, 2, WIDTH - 4, HEIGHT - 4, BLACK);
    box(pen, 2, HEIGHT - 3, WIDTH - 4, 1, BLUE);
    box(pen, WIDTH - 3, 2, 1, HEIGHT - 4, BLUE);
}

/* Past a dungeon's outer wall there is nothing, though the grid of cells goes on. */
static bool at_edge(const Game *g, MapPlace at, int side) {
    return at.sheet >= SHEET_DUNGEON_1 && maze_edge(g->map.maze, (uint8_t)map_square(at).screen, side);
}

static void draw_map(const Game *g, Color out[VIEW_H][VIEW_W]) {
    const Pen pen = { out };
    const MapPlace here = map_place(&g->map, g->map.room, g->map.screen);
    draw_frame(pen);
    if (here.sheet < 0) return;
    const int glow = here.sheet >= SHEET_DUNGEON_1 ? exit_glow(g, g->clock) : 0;
    int exit_x = 0, exit_y = 0; /* where the way out is in view */
    for (int row = 0; row < ROWS; row++) {
        const MapPlace start = row == ROWS / 2 ? here : map_beside(here, row < ROWS / 2 ? SIDE_UP : SIDE_DOWN);
        if (row != ROWS / 2 && at_edge(g, here, row < ROWS / 2 ? SIDE_UP : SIDE_DOWN)) continue;
        for (int way = 0; way < 2; way++) {
            MapPlace at = start;
            for (int step = 0; step <= COLS / 2; step++) {
                const int col = COLS / 2 + (way ? -step : step);
                draw_square(pen, g, at, EDGE + col * SIZE, EDGE + row * SIZE, step == 0 && row == ROWS / 2);
                if (glow && map_square(at).screen == maze_out(g->map.maze)) exit_x = EDGE + col * SIZE, exit_y = EDGE + row * SIZE;
                if (at_edge(g, at, way ? SIDE_LEFT : SIDE_RIGHT)) break;
                at = map_beside(at, way ? SIDE_LEFT : SIDE_RIGHT);
            }
        }
    }
    if (exit_x) draw_ring(pen, exit_x, exit_y, glow);
    enum { BLINK = 32, SHOWN = 24 };
    if (way_shown(g) >= 0 && g->clock % BLINK < SHOWN)
        draw_arrow(pen, EDGE + COLS / 2 * SIZE, EDGE + ROWS / 2 * SIZE, way_shown(g));
}

void render_minimap(const Game *g, Color out[VIEW_H][VIEW_W]) {
    static Color map[VIEW_H][VIEW_W];
    draw_map(g, map);
    Color corner[4]; /* outside the round frame */
    for (int i = 0; i < 4; i++) corner[i] = out[TOP + i / 2 * (HEIGHT - 1)][LEFT + i % 2 * (WIDTH - 1)], map[TOP + i / 2 * (HEIGHT - 1)][LEFT + i % 2 * (WIDTH - 1)] = COLOR_BLACK;
    if (art_rich(g)) rich_window(map[TOP] + LEFT, WIDTH, HEIGHT, VIEW_W);
    for (int y = 0; y < HEIGHT; y++)
        for (int x = 0; x < WIDTH; x++) out[TOP + y][LEFT + x] = color_faded(map[TOP + y][LEFT + x], g->fade);
    for (int i = 0; i < 4; i++) out[TOP + i / 2 * (HEIGHT - 1)][LEFT + i % 2 * (WIDTH - 1)] = corner[i];
}
