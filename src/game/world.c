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

void dungeon_load(Dungeon *dungeon, const Rom *rom, int index) {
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
        .seed = rom_byte(rom, BANK, at + SEED), .start = rom_byte(rom, BANK, at + START),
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

MazeCell maze_cell(uint8_t seed, uint8_t cell) {
    static const uint8_t opens[4] = { [SIDE_UP] = 0x10, [SIDE_RIGHT] = 0x20, [SIDE_DOWN] = 0x40, [SIDE_LEFT] = 0x80 };
    const uint8_t own = maze_value(seed, cell);
    MazeCell out = { .inside = MAZE_PLAIN };
    uint8_t *next = out.value;
    for (int side = 0; side < 4; side++) {
        next[side] = maze_value(seed, maze_neighbor(cell, side));
        out.open[side] = (own & opens[side]) && (next[side] & opens[side ^ 2]); /* both cells must agree */
    }

    /* An 8-bit sum; the carry of its second-to-last step counts. */
    const unsigned sum = (uint8_t)(own + next[SIDE_UP]) + (unsigned)next[SIDE_DOWN];
    const uint8_t pick = (uint8_t)(sum + (sum >> 8) + seed) >> 4 & 7;
    if (pick == 0) out.inside = MAZE_PILLARS;
    else if (pick == 4 || pick == 6) out.inside = MAZE_WINDOWS;
    if (cell == MAZE_WAY_OUT) out.ring = RING_OUT;
    else if (pick == 3) out.ring = (cell >> 4 & 3) == 0 ? RING_SHOP : RING_BLIND;
    out.shop = (uint8_t)((cell + (cell < 0x80)) & 7);
    return out;
}
