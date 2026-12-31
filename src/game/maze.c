#include "maze.h"

#include "art.h"
#include "links.h"
#include "world.h"

/* Where the original keeps what it draws over the plain cell. */
enum {
    BANK = 0,
    WALLS = 0xDB68,       /* rows of four tiles for the walls beside each doorway */
    WALLS_UP = 0x00,
    WALLS_RIGHT = 0x1C,
    WALLS_LEFT = 0x40,
    WALLS_UP_WIDE = 0x64, /* when the cell below has much to open */
    COLORS_A = 0xD972,    /* by the cell to the right */
    COLORS_B = 0xD97A,    /* by the cell below */

    FIRST_SCREEN = 0x97,
    DOORWAY = 0x24,
    EXIT_COLOR = 0x0C,
    NEAR_COLOR = 0x10,
    KIND_FLAME = 0x07, /* the Fire Magic looks like this enemy */

    SHOP_LINK = 0x55 /* the link table's last record, used only here */
};

bool maze_exit(const Game *g, const Rom *rom, int kind, Warp *warp) {
    (void)rom;
    *warp = (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = g->map.dungeon, .cell = g->map.cell };
    if (g->room.id == ROOM_MAZE) {
        const int side = g->x < 0x40 ? SIDE_LEFT : g->x >= 0xC0 ? SIDE_RIGHT : g->y < 0xA0 ? SIDE_UP : SIDE_DOWN;
        warp->cell = maze_neighbor(g->map.cell, side);
        switch (side) {
        case SIDE_LEFT: warp->x = 0xC0; break;
        case SIDE_RIGHT: warp->x = 0x30; break;
        case SIDE_UP: warp->y = 0xA8; break;
        default: warp->y = 0x87; break;
        }
        return true;
    }
    if (g->room.id == ROOM_MAZE_SHOP) {
        warp->y = 0x87;
        warp->face_out = true;
        return true;
    }
    for (int i = 0; i < DUNGEON_COUNT; i++) {
        const Way *way = dungeon_entrance(i);
        if (way->room != g->room.id || way->exit != kind) continue;
        Dungeon dungeon;
        dungeon_load(&dungeon, rom, i, change_on(g, CHANGE_NEW_DUNGEONS));
        warp->dungeon = (uint8_t)i;
        warp->cell = dungeon.start;
        warp->x = 0x78;
        warp->y = 0xA0;
        return true;
    }
    return false;
}

bool maze_ring(const Game *g, const Rom *rom, Warp *warp) {
    Dungeon dungeon;
    dungeon_load(&dungeon, rom, g->map.dungeon, change_on(g, CHANGE_NEW_DUNGEONS));
    switch (maze_cell(dungeon.maze, g->map.cell).ring) {
    case RING_OUT: *warp = dungeon.out; return true;
    case RING_SHOP: *warp = link_record(rom, SHOP_LINK); return true;
    default: return false;
    }
}

static void put(Room *room, const Rom *rom, int row, int col, int rows, unsigned from) {
    for (int i = 0; i < rows * 4; i++) room->tile[row + i / 4][col + i % 4] = rom_byte(rom, BANK, from + (unsigned)i);
}

static void draw_doorways(Room *room, const Rom *rom, const MazeCell *cell) {
    if (cell->open[SIDE_LEFT]) put(room, rom, 13, 2, 9, WALLS + WALLS_LEFT);
    if (cell->open[SIDE_RIGHT]) put(room, rom, 13, 26, 9, WALLS + WALLS_RIGHT);
    if (cell->open[SIDE_UP]) put(room, rom, 10, 14, 6, WALLS + (cell->value[SIDE_DOWN] & 0x60 ? WALLS_UP_WIDE : WALLS_UP));
    if (cell->open[SIDE_DOWN])
        for (int col = 13; col < 19; col++) room->tile[24][col] = DOORWAY;
}

static void draw_inside(Room *room, const MazeCell *cell) {
    if (cell->inside == MAZE_PILLARS) {
        for (int col = 10; col <= 20; col += 10)
            for (int row = 0; row <= 16; row++) {
                room->tile[row][col] = row < 16 ? 0x88 : 0x89;
                room->tile[row][col + 1] = row < 16 ? 0x8A : 0x8B;
            }
    } else if (cell->inside == MAZE_WINDOWS) {
        static const uint8_t left[4] = { 0xF4, 0x71, 0x71, 0xC2 };
        for (int col = 9; col <= 21; col += 12)
            for (int row = 0; row < 4; row++) {
                room->tile[5 + row][col] = left[row];
                room->tile[5 + row][col + 1] = left[row] + 2;
            }
    }
    if (cell->ring)
        for (int i = 0; i < 12; i++) room->tile[19 + i % 2][13 + i / 2] = (uint8_t)(0x30 + i);
}

static void set_colors(Room *room, const Rom *rom, const MazeCell *cell) {
    const int a = cell->value[SIDE_RIGHT] >> 4 & 7, b = cell->value[SIDE_DOWN] >> 4 & 7;
    const uint8_t first = rom_byte(rom, BANK, COLORS_B + (unsigned)b), second = rom_byte(rom, BANK, COLORS_B + (((unsigned)b - 1) & 7));
    room->palette[1] = first;
    room->palette[2] = first + 0x10;
    room->palette[5] = second;
    room->palette[6] = second + 0x10;
    room->palette[3] = room->palette[7] = room->palette[11] = cell->ring == RING_OUT ? EXIT_COLOR : rom_byte(rom, BANK, COLORS_A + (unsigned)a);

    /* The original writes these as two runs of attribute bytes. */
    for (int byte = 0x22; byte < 0x26; byte++)
        for (int i = 0; i < 4; i++) room->palette_of[byte / 8 * 2 + i / 2][byte % 8 * 2 + i % 2] = i / 2;
    for (int byte = 0x29; byte < 0x2F; byte++)
        for (int i = 0; i < 4; i++) room->palette_of[byte / 8 * 2 + i / 2][byte % 8 * 2 + i % 2] = 1;
}

/* Around the last cell, which keeps its own color: where the original's Orange Crystal works. */
static bool near_end(Maze maze, uint8_t cell) {
    const uint8_t out = maze_out(maze);
    const int rows = (cell / MAZE_SIZE - out / MAZE_SIZE) & (MAZE_SIZE - 1), cols = (cell - out) & (MAZE_SIZE - 1);
    return cell != out && (rows <= 1 || rows == MAZE_SIZE - 1) && (cols <= 1 || cols == MAZE_SIZE - 1);
}

void maze_enter(Game *g, const Rom *rom, Warp warp) {
    Dungeon dungeon;
    dungeon_load(&dungeon, rom, warp.dungeon, change_on(g, CHANGE_NEW_DUNGEONS));
    if (!maze_has(dungeon.maze, warp.cell)) { /* as an older save may say: he falls in again */
        warp.cell = dungeon.start;
        warp.x = 0x78;
        warp.y = 0xA0;
    }
    MazeCell cell = maze_cell(dungeon.maze, warp.cell);
    if (cell.ring == RING_BLIND && change_on(g, CHANGE_NO_DECOYS)) cell.ring = RING_NONE;
    room_load(&g->room, rom, ROOM_MAZE, MODE_SINGLE, FIRST_SCREEN + (cell.value[SIDE_LEFT] >> 4 & 7));
    draw_doorways(&g->room, rom, &cell);
    draw_inside(&g->room, &cell);
    set_colors(&g->room, rom, &cell);
    if (g->inv.fire_magic) room_load_sprites(&g->room, rom, KIND_FLAME);
    if (!change_on(g, CHANGE_ORANGE_CRYSTAL) && g->inv.orange_crystal && near_end(dungeon.maze, warp.cell)) g->room.palette[3] = g->room.palette[7] = g->room.palette[11] = NEAR_COLOR;
    g->map.dungeon = warp.dungeon;
    if (g->map.maze.seed != dungeon.maze.seed || g->map.maze.plan != dungeon.maze.plan) maze_reach(dungeon.maze, dungeon.start, g->map.maze_reach); /* no two are alike */
    g->map.maze = dungeon.maze;
    g->map.entrances |= (uint16_t)(1u << warp.dungeon);
    g->map.cell = warp.cell;
    g->map.way_out = (int8_t)maze_way(dungeon.maze, warp.cell);
    if (warp.x) g->x = warp.x;
    else if (warp.face_out) g->x += 8;
    if (warp.y) g->y = warp.y;
}

bool maze_hole(const Game *g, int x, int y) {
    const Cell at = game_cell(g, x, y);
    for (int i = 0; i < DUNGEON_COUNT; i++) {
        const Way *way = dungeon_entrance(i);
        const int col = way->screen * SCREEN_COLS + way->col;
        if (way->room == g->room.id && at.row >= way->row && at.row < way->row + 2 && at.col >= col && at.col < col + 2) return true;
    }
    return false;
}

void render_entrances(const Game *g, Color out[VIEW_H][VIEW_W]) {
    if (!change_on(g, CHANGE_HOLES)) return;
    static const uint8_t inset[8] = { 5, 3, 2, 1, 1, 0, 0, 0 }; /* a circle as big as the spot that drops him */
    const unsigned shown = change_on(g, CHANGE_ALL_HOLES) ? ~0u : g->map.entrances;
    for (int i = 0; i < DUNGEON_COUNT; i++) {
        const Way *way = dungeon_entrance(i);
        if (way->room != g->room.id || !(shown >> i & 1)) continue;
        /* Rooms wrap around, so a hole may show at either edge. */
        const int left = ((way->screen - g->screen) * VIEW_W + way->col * 8 - g->scroll + ROOM_WIDTH) % ROOM_WIDTH;
        for (int y = 0; y < 16; y++) {
            const int in = inset[y < 8 ? y : 15 - y];
            for (int x = in; x < 16 - in; x++) {
                const int at = (left + x) % ROOM_WIDTH;
                if (at >= VIEW_W) continue;
                const int down = y - inset[x < 8 ? x : 15 - x];
                const float wall = down < 6 ? 1 - (float)down / 6 : 0; /* the far side of the shaft, down into the dark */
                out[way->row * 8 + y][at] = art_rich(g) ? color_rich(4 + 66 * wall, 4 + 54 * wall, 12 + 60 * wall) : COLOR_BLACK;
            }
        }
    }
}
