#include "world.h"

AreaId world_area(int room) {
    static const uint8_t side_room_of[9] = { 1, 7, 3, 6, 6, 2, 3, 4, 7 }; /* rooms 1C to 24 */
    room = map_original(room);
    if (room == 0x00) return AREA_COURTYARD;
    if (room <= 0x15) return (AreaId)(AREA_TOWER_1 + (room - 1) % 7);
    if (room <= 0x24) return (AreaId)(AREA_TOWER_1 + side_room_of[room - 0x1C] - 1);
    if (room == 0x26 || (room >= 0x28 && room <= 0x2F)) return AREA_CASTLE;
    if (room == 0x31 || room == 0x36 || room == ROOM_MAZE_SHOP) return AREA_SHOP;
    if (room == ROOM_MAZE) return AREA_DUNGEON_1;
    if (room >= 0x39 && room <= 0x3C) return AREA_TOWER_8;
    return AREA_UNUSED;
}

RoomMode world_mode(int room) {
    if (room == 0x00 || room == 0x16 || (room >= 0x25 && room <= 0x2F)) return MODE_WIDE;
    if (room <= 0x0E || (room >= 0x17 && room <= 0x1B) || room == 0x39) return MODE_TALL;
    return MODE_SINGLE;
}

int world_screens(int room) {
    switch (world_mode(room)) {
    case MODE_WIDE: return room == 0x00 || room == 0x16 ? 8 : 4; /* those two go around in a ring */
    case MODE_TALL: return 4;
    default: return 1;
    }
}

const Bell world_bells[BELL_COUNT] = {
    { 0x0F, 0x01 }, { 0x10, 0x04 }, { 0x11, 0x08 }, { 0x12, 0x10 }, { 0x13, 0x20 }, { 0x14, 0x40 }, { 0x15, 0x80 },
};

/* ---- dungeons ---- */

const Way *dungeon_entrance(int index) {
    for (int i = 0; i < world_way_count; i++)
        if (world_ways[i].kind == WAY_DUNGEON && world_ways[i].to == index) return &world_ways[i];
    return NULL;
}

/* Which cells of a maze its dungeon has: width by height of them from one corner on, over the
 * edges of the grid where it reaches past them. Its outer walls are whole, unless it has all
 * the cells: then it goes on at the other side. */
typedef struct {
    uint8_t left, bottom, width, height;
    uint8_t start, out;                      /* cells */
    struct { uint8_t cell, side; } added[8]; /* doorways the original has not, seen from one end; side is up or right */
    uint8_t added_count;
} MazePlan;

/* Our own. None is larger than the next, and all of its cells connect. */
static const MazePlan PLANS[DUNGEON_COUNT] = {
    { .left = 1, .bottom = 13, .width = 8, .height = 4, .start = 0xE1, .out = 0x08 },
    { .left = 1, .bottom = 13, .width = 8, .height = 4, .start = 0xE1, .out = 0x08, .added_count = 3,
      .added = { { 0xE8, SIDE_UP }, { 0x05, SIDE_RIGHT }, { 0x03, SIDE_RIGHT } } },
    { .left = 0, .bottom = 7, .width = 8, .height = 8, .start = 0x90, .out = 0xE7, .added_count = 2,
      .added = { { 0x70, SIDE_UP }, { 0x81, SIDE_RIGHT } } },
    { .left = 10, .bottom = 11, .width = 8, .height = 8, .start = 0xDA, .out = 0x21, .added_count = 3,
      .added = { { 0xCB, SIDE_RIGHT }, { 0xBA, SIDE_RIGHT }, { 0x2D, SIDE_RIGHT } } },
    { .left = 10, .bottom = 2, .width = 16, .height = 8, .start = 0x2A, .out = 0x99, .added_count = 6,
      .added = { { 0x9D, SIDE_RIGHT }, { 0x73, SIDE_RIGHT }, { 0x7C, SIDE_UP }, { 0x48, SIDE_UP }, { 0x85, SIDE_RIGHT }, { 0x98, SIDE_RIGHT } } },
    { .left = 8, .bottom = 11, .width = 16, .height = 8, .start = 0xB8, .out = 0x27, .added_count = 6,
      .added = { { 0xDE, SIDE_UP }, { 0xBC, SIDE_RIGHT }, { 0xB8, SIDE_UP }, { 0xE3, SIDE_RIGHT }, { 0xB6, SIDE_RIGHT }, { 0x26, SIDE_RIGHT } } },
    { .left = 5, .bottom = 7, .width = 16, .height = 8, .start = 0x86, .out = 0xE4, .added_count = 3,
      .added = { { 0x79, SIDE_RIGHT }, { 0xD3, SIDE_RIGHT }, { 0x85, SIDE_RIGHT } } },
    { .left = 0, .bottom = 0, .width = 16, .height = 16, .start = 0x71, .out = 0xFF, .added_count = 5,
      .added = { { 0x79, SIDE_RIGHT }, { 0x40, SIDE_RIGHT }, { 0x53, SIDE_RIGHT }, { 0x4B, SIDE_RIGHT }, { 0xEE, SIDE_UP } } },
    { .left = 0, .bottom = 0, .width = 16, .height = 16, .start = 0x09, .out = 0xFF, .added_count = 8,
      .added = { { 0xE2, SIDE_RIGHT }, { 0x7C, SIDE_RIGHT }, { 0x35, SIDE_UP }, { 0x78, SIDE_RIGHT }, { 0xE4, SIDE_UP }, { 0x42, SIDE_UP }, { 0x4C, SIDE_RIGHT }, { 0xB1, SIDE_RIGHT } } },
    { .left = 0, .bottom = 0, .width = 16, .height = 16, .start = 0xA7, .out = 0xFF, .added_count = 6,
      .added = { { 0x52, SIDE_UP }, { 0x28, SIDE_RIGHT }, { 0xFD, SIDE_UP }, { 0xAA, SIDE_UP }, { 0xDE, SIDE_RIGHT }, { 0x35, SIDE_UP } } },
};

void dungeon_load(Dungeon *dungeon, const Rom *rom, int index, bool planned) {
    /* The original's routine for each entrance loads the start cell and the
     * starting number as constants; numbers is the address of that code. The way
     * out acts as the upper door on screen 0 of the room he fell from. */
    enum { BANK = 1, START = 1, SEED = 5, TOWER_1 = 0xFF };
    static const struct {
        uint8_t link;
        uint16_t numbers;
    } plan[DUNGEON_COUNT] = {
        { 0x22, 0xEAF5 }, { 0x28, 0xEB66 }, { 0x29, 0xEBBB }, { 0x2E, 0xEBEF }, { 0x31, 0xEC17 },
        { 0x33, 0xEC48 }, { 0x36, 0xEC93 }, { 0x3B, 0xECDE }, { 0x3F, 0xED06 }, { TOWER_1, 0xEA11 },
    };
    const unsigned at = plan[index].numbers;
    const int room = dungeon_entrance(index)->room;
    *dungeon = (Dungeon){
        .shop_first = room == 0x29 || room == 0x2E,
        .out = plan[index].link == TOWER_1 ? (Warp){ .mode = MODE_TALL, .room = 0x01, .spawn = 0x01 } : link_record(rom, plan[index].link),
        .maze = { rom_byte(rom, BANK, at + SEED), planned ? (uint8_t)(index + 1) : 0 },
        .start = planned ? PLANS[index].start : rom_byte(rom, BANK, at + START),
    };
}

uint8_t maze_neighbor(uint8_t cell, int side) {
    switch (side) {
    case SIDE_UP: return (uint8_t)(cell + MAZE_SIZE);
    case SIDE_DOWN: return (uint8_t)(cell - MAZE_SIZE);
    case SIDE_RIGHT: return (uint8_t)((cell & 0xF0) | ((cell + 1) & 0x0F));
    case SIDE_LEFT: return (uint8_t)((cell & 0xF0) | ((cell - 1) & 0x0F));
    default: return cell;
    }
}

/* The cell's number in the original's random sequence. The high half has a bit
 * for each side the cell would open; values with too few are given all four. */
static uint8_t maze_value(uint8_t seed, uint8_t cell) {
    uint8_t value = seed;
    for (int i = cell ? cell : MAZE_CELLS; i > 0; i--) value = (uint8_t)(value * 5 + 1);
    value = (uint8_t)(value + seed);
    const uint8_t sides = value & 0xF0;
    return sides <= 0x20 || sides == 0x40 || sides == 0x80 ? value | 0xF0 : value;
}

static const MazePlan *plan_of(Maze maze) {
    static const MazePlan whole = { .width = MAZE_SIZE, .height = MAZE_SIZE, .out = MAZE_WAY_OUT };
    return maze.plan ? &PLANS[maze.plan - 1] : &whole;
}

uint8_t maze_out(Maze maze) { return plan_of(maze)->out; }

void maze_place(Maze maze, uint8_t cell, int *col, int *row) {
    *col = (cell - plan_of(maze)->left) & (MAZE_SIZE - 1);
    *row = (cell / MAZE_SIZE - plan_of(maze)->bottom) & (MAZE_SIZE - 1);
}

void maze_size(Maze maze, int *cols, int *rows) {
    *cols = plan_of(maze)->width;
    *rows = plan_of(maze)->height;
}

bool maze_has(Maze maze, uint8_t cell) {
    int col, row, cols, rows;
    maze_place(maze, cell, &col, &row);
    maze_size(maze, &cols, &rows);
    return col < cols && row < rows;
}

bool maze_edge(Maze maze, uint8_t cell, int side) {
    int col, row, cols, rows;
    maze_place(maze, cell, &col, &row);
    maze_size(maze, &cols, &rows);
    if (cols * rows == MAZE_CELLS) return false;
    switch (side) {
    case SIDE_UP: return row == rows - 1;
    case SIDE_RIGHT: return col == cols - 1;
    case SIDE_DOWN: return row == 0;
    default: return col == 0;
    }
}

/* Whether the plan opens a doorway there that the original has not. */
static bool added(const MazePlan *plan, uint8_t cell, int side) {
    const uint8_t next = maze_neighbor(cell, side);
    for (int i = 0; i < plan->added_count; i++) {
        if (plan->added[i].cell == cell && plan->added[i].side == side) return true;
        if (plan->added[i].cell == next && plan->added[i].side == (side ^ 2)) return true;
    }
    return false;
}

MazeCell maze_cell(Maze maze, uint8_t cell) {
    const uint8_t seed = maze.seed;
    static const uint8_t opens[4] = { [SIDE_UP] = 0x10, [SIDE_RIGHT] = 0x20, [SIDE_DOWN] = 0x40, [SIDE_LEFT] = 0x80 };
    const uint8_t own = maze_value(seed, cell);
    MazeCell out = { .inside = MAZE_PLAIN };
    uint8_t *next = out.value;
    for (int side = 0; side < 4; side++) {
        next[side] = maze_value(seed, maze_neighbor(cell, side));
        out.open[side] = (own & opens[side]) && (next[side] & opens[side ^ 2]); /* both cells must agree */
        if (added(plan_of(maze), cell, side)) out.open[side] = true;
        if (maze_edge(maze, cell, side) || !maze_has(maze, cell)) out.open[side] = false;
    }

    /* An 8-bit sum; the carry of its second-to-last step counts. */
    const unsigned sum = (uint8_t)(own + next[SIDE_UP]) + (unsigned)next[SIDE_DOWN];
    const uint8_t pick = (uint8_t)(sum + (sum >> 8) + seed) >> 4 & 7;
    if (pick == 0) out.inside = MAZE_PILLARS;
    else if (pick == 4 || pick == 6) out.inside = MAZE_WINDOWS;
    if (cell == maze_out(maze)) out.ring = RING_OUT;
    else if (pick == 3) out.ring = (cell >> 4 & 3) == 0 ? RING_SHOP : RING_BLIND;
    out.shop = (uint8_t)((cell + (cell < 0x80)) & 7);
    return out;
}

/* Reads a list of spot numbers, up to FF, and returns the address after it. */
static unsigned read_spots(const Rom *rom, unsigned at, Spot spot[MAZE_ENEMIES], uint8_t *count) {
    enum { BANK = 0, SPOT_Y = 0xDF23, SPOT_X = 0xDF44, LIST_END = 0xFF };
    for (uint8_t i; (i = rom_byte(rom, BANK, at++)) != LIST_END;)
        if (*count < MAZE_ENEMIES) spot[(*count)++] = (Spot){ rom_byte(rom, BANK, SPOT_X + i), rom_byte(rom, BANK, SPOT_Y + i) };
    return at;
}

MazeEnemies maze_enemies(const Rom *rom, Maze maze, uint8_t cell) {
    /* A layout is a group number and one or two lists of spots. The group and the
     * cell below pick one of 48 sets: a kind and its colors. */
    enum { BANK = 0, LAYOUTS = 0xDF65, KINDS = 0xDFE9, COLOR_SETS = 0xE019, COLORS = 0xE049 };
    enum { GROUP_APART = 3, GROUP_EITHER = 4, GROUP_LONG = 5, SET_HOVERS = 6, ODD_CELL = 0x95, ODD_COLORS = 0x1B };
    const MazeCell here = maze_cell(maze, cell);
    const uint8_t up = here.value[SIDE_UP], down = here.value[SIDE_DOWN];

    /* The original adds what its generator held one step before the last. */
    const uint8_t left = maze_neighbor(cell, SIDE_LEFT);
    uint8_t before = maze.seed;
    for (int i = left ? left : MAZE_CELLS; i > 1; i--) before = (uint8_t)(before * 5 + 1);
    const uint8_t mix = (uint8_t)(((down & 0xF0) | here.value[SIDE_LEFT] >> 4) + before);

    unsigned at = rom_pointer(rom, LAYOUTS + (mix & 15u) * 2);
    int group = rom_byte(rom, BANK, at++);
    if (group == GROUP_EITHER) group = GROUP_APART + (up >> 4 & 1);
    int set = group * 8 + (mix >> 4 & 7);
    const uint8_t kind = rom_byte(rom, BANK, KINDS + (unsigned)set);
    if ((here.open[SIDE_LEFT] || here.open[SIDE_RIGHT]) && (kind == 0x0F || kind == 0x2E)) set = down >> 4 & 1; /* these need whole side walls */

    MazeEnemies out = { .type = rom_byte(rom, BANK, KINDS + (unsigned)set) };
    at = read_spots(rom, at, out.at, &out.count);
    if (group >= GROUP_APART) read_spots(rom, at, out.helper, &out.helpers);
    out.helpers_apart = group >= GROUP_APART && group < GROUP_LONG;
    unsigned colors = rom_byte(rom, BANK, COLOR_SETS + (unsigned)set) * 3u;
    if (set >> 1 == SET_HOVERS / 2 && cell == ODD_CELL) colors = ODD_COLORS;
    for (unsigned i = 0; i < 3; i++) out.colors[i] = rom_byte(rom, BANK, COLORS + colors + i);
    return out;
}

void maze_reach(Maze maze, uint8_t start, uint8_t reach[MAZE_CELLS / 8]) {
    uint8_t queue[MAZE_CELLS];
    int head = 0, tail = 0;
    for (int i = 0; i < MAZE_CELLS / 8; i++) reach[i] = 0;
    reach[start / 8] |= (uint8_t)(1 << start % 8);
    queue[tail++] = start;
    while (head < tail) {
        const uint8_t cell = queue[head++];
        const MazeCell here = maze_cell(maze, cell);
        for (int side = 0; side < 4; side++) {
            const uint8_t next = maze_neighbor(cell, side);
            if (!here.open[side] || reach[next / 8] >> next % 8 & 1) continue;
            reach[next / 8] |= (uint8_t)(1 << next % 8);
            queue[tail++] = next;
        }
    }
}

int maze_way(Maze maze, uint8_t cell) {
    uint8_t queue[MAZE_CELLS];
    bool seen[MAZE_CELLS] = { false };
    const uint8_t out = maze_out(maze);
    int head = 0, tail = 0;
    if (cell == out) return -1;
    seen[out] = true;
    queue[tail++] = out; /* outward from the end, so the first to reach the cell is the shortest */
    while (head < tail) {
        const uint8_t at = queue[head++];
        const MazeCell here = maze_cell(maze, at);
        for (int side = 0; side < 4; side++) {
            const uint8_t next = maze_neighbor(at, side);
            if (!here.open[side] || seen[next]) continue;
            if (next == cell) return side ^ 2;
            seen[next] = true;
            queue[tail++] = next;
        }
    }
    return -1;
}
