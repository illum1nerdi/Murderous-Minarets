#include "map.h"

typedef struct {
    uint8_t sheet;
    int8_t col, row; /* of screen 0; rows count upward */
    uint8_t width, height;
    uint8_t doors[SIDES]; /* one bit for each screen */
    uint8_t split;        /* screens with a wall between them and the next */
} RoomPlan;

/* width 0: not on the map. */
static const RoomPlan PLANS[ROOM_COUNT] = {
    [0x00] = { 0, 1, 9, 8, 1, { 0xFD, 0, 0x02, 0 }, 0 },
    [0x01] = { 1, 0, 0, 1, 4, { 0x08, 0x04, 0x01, 0 }, 0 },
    [0x02] = { 2, 0, 0, 1, 4, { 0x08, 0, 0x01, 0 }, 0 },
    [0x03] = { 3, 0, 0, 1, 4, { 0x08, 0x01, 0x01, 0 }, 0 },
    [0x04] = { 4, 0, 0, 1, 4, { 0x08, 0, 0x01, 0 }, 0 },
    [0x05] = { 5, 0, 0, 1, 4, { 0x08, 0, 0x01, 0x04 }, 0 },
    [0x06] = { 6, 0, 0, 1, 4, { 0x08, 0, 0x01, 0x04 }, 0 },
    [0x07] = { 7, 0, 0, 1, 4, { 0x08, 0x08, 0x01, 0 }, 0 },
    [0x08] = { 1, 0, 4, 1, 4, { 0x08, 0, 0x01, 0 }, 0 },
    [0x09] = { 2, 0, 4, 1, 4, { 0x08, 0, 0x01, 0x02 }, 0 },
    [0x0A] = { 3, 0, 4, 1, 4, { 0x08, 0x08, 0x01, 0 }, 0 },
    [0x0B] = { 4, 0, 4, 1, 4, { 0x08, 0x04, 0x01, 0 }, 0 },
    [0x0C] = { 5, 0, 4, 1, 4, { 0x08, 0, 0x01, 0 }, 0 },
    [0x0D] = { 6, 0, 4, 1, 4, { 0x08, 0, 0x01, 0 }, 0 },
    [0x0E] = { 7, 0, 4, 1, 4, { 0x08, 0, 0x01, 0x04 }, 0 },
    [0x0F] = { 1, 0, 8, 1, 1, { 0, 0, 0x01, 0 }, 0 },
    [0x10] = { 2, 0, 8, 1, 1, { 0, 0, 0x01, 0 }, 0 },
    [0x11] = { 3, 0, 8, 1, 1, { 0, 0, 0x01, 0 }, 0 },
    [0x12] = { 4, 0, 8, 1, 1, { 0, 0, 0x01, 0 }, 0 },
    [0x13] = { 5, 0, 8, 1, 1, { 0, 0, 0x01, 0 }, 0 },
    [0x14] = { 6, 0, 8, 1, 1, { 0, 0, 0x01, 0 }, 0 },
    [0x15] = { 7, 0, 8, 1, 1, { 0, 0, 0x01, 0 }, 0 },
    [0x1C] = { 1, 1, 2, 1, 1, { 0, 0, 0, 0x01 }, 0 },
    [0x1D] = { 7, 1, 3, 1, 1, { 0, 0, 0, 0x01 }, 0 },
    [0x1E] = { 3, 1, 0, 1, 1, { 0, 0, 0, 0x01 }, 0 },
    [0x1F] = { 6, -1, 2, 1, 1, { 0, 0x01, 0, 0x01 }, 0 },
    [0x20] = { 6, -2, 2, 1, 1, { 0, 0x01, 0, 0 }, 0 },
    [0x21] = { 2, -1, 5, 1, 1, { 0, 0x01, 0, 0 }, 0 },
    [0x22] = { 3, 1, 7, 1, 1, { 0, 0, 0, 0x01 }, 0 },
    [0x23] = { 4, 1, 6, 1, 1, { 0, 0, 0, 0x01 }, 0 },
    [0x24] = { 7, -1, 6, 1, 1, { 0, 0x01, 0, 0 }, 0 },
    [0x26] = { 0, 1, 0, 4, 1, { 0x02, 0, 0, 0 }, 0 },
    [0x28] = { 0, 0, 1, 4, 1, { 0x0D, 0, 0x04, 0 }, 0 },
    [0x29] = { 0, 0, 2, 4, 1, { 0x03, 0, 0x0D, 0 }, 4 },
    [0x2A] = { 0, 0, 3, 4, 1, { 0x01, 0, 0x03, 0 }, 1 },
    [0x2B] = { 0, 0, 4, 4, 1, { 0x08, 0, 0x01, 0 }, 0 },
    [0x2C] = { 0, 2, 5, 4, 1, { 0x05, 0, 0x02, 0 }, 0 },
    [0x2D] = { 0, 2, 6, 4, 1, { 0x0E, 0, 0x05, 0 }, 2 },
    [0x2E] = { 0, 2, 7, 4, 1, { 0x08, 0, 0x0E, 0 }, 4 },
    [0x2F] = { 0, 2, 8, 4, 1, { 0x01, 0, 0x08, 0 }, 0 },
    [0x39] = { 8, 0, 0, 1, 4, { 0x08, 0, 0, 0 }, 0 },
    [0x3A] = { 8, 0, 4, 1, 1, { 0, 0, 0x01, 0 }, 0 },
};

/* This side room joins the first and fifth towers, so it is on both sheets. */
enum { SHARED_ROOM = 0x1C };
static const RoomPlan SHARED_AGAIN = { 5, -1, 2, 1, 1, { 0, 1, 0, 0 }, 0 };

/* Unmarked floor that drops the prince into a dungeon. */
static const struct { uint8_t room, screen; } ENTRANCES[ENTRANCE_COUNT] = {
    { 0x00, 4 }, { 0x26, 3 }, { 0x28, 0 }, { 0x29, 3 }, { 0x2A, 3 },
    { 0x2B, 0 }, { 0x2C, 0 }, { 0x2D, 0 }, { 0x2E, 3 }, { 0x2F, 1 },
};
/* Until the bells are burned, two of them lead to shops. */
static const struct { uint8_t shop, entrance; } SHOPS[2] = { { 0x31, 3 }, { 0x36, 8 } };

int map_original(int room) {
    static const uint8_t original[6] = { 0x00, 0x02, 0x04, 0x08, 0x0C, 0x0D };
    return room >= 0x16 && room <= 0x1B ? original[room - 0x16] : room;
}

static const RoomPlan *plan_of(int room, int sheet) {
    return room == SHARED_ROOM && sheet == SHARED_AGAIN.sheet ? &SHARED_AGAIN : &PLANS[room];
}

void map_enter(Map *map, int room) {
    map->explored[room >> 3] |= (uint8_t)(1 << (room & 7));
    for (int i = 0; i < 2; i++)
        if (SHOPS[i].shop == room) map->entrances |= (uint16_t)(1 << SHOPS[i].entrance);
    const RoomPlan *plan = plan_of(map_original(room), map->sheet);
    if (plan->width) map->sheet = plan->sheet;
}

bool map_explored(const Map *map, int room) {
    return map->explored[room >> 3] >> (room & 7) & 1;
}

MapPlace map_place(const Map *map, int room, int screen) {
    for (int i = 0; i < 2; i++) {
        if (SHOPS[i].shop == room) {
            room = ENTRANCES[SHOPS[i].entrance].room;
            screen = ENTRANCES[SHOPS[i].entrance].screen;
        }
    }
    const RoomPlan *plan = plan_of(map_original(room), map->sheet);
    if (!plan->width) return (MapPlace){ -1, 0, 0 };
    return plan->width > 1 ? (MapPlace){ plan->sheet, plan->col + screen % plan->width, plan->row }
                           : (MapPlace){ plan->sheet, plan->col, plan->row + screen % plan->height };
}

static int screen_in(const RoomPlan *plan, MapPlace at) {
    const int x = at.col - plan->col, y = at.row - plan->row;
    return at.sheet == plan->sheet && x >= 0 && x < plan->width && y >= 0 && y < plan->height ? x + y : -1;
}

MapSquare map_square(MapPlace at) {
    for (int room = 0; room < ROOM_COUNT; room++) {
        const int screen = screen_in(plan_of(room, at.sheet), at);
        if (screen >= 0) return (MapSquare){ room, screen };
    }
    return (MapSquare){ -1, 0 };
}

MapPlace map_beside(MapPlace at, int side) {
    static const int8_t across[SIDES] = { 0, 1, 0, -1 }, up[SIDES] = { 1, 0, -1, 0 };
    const RoomPlan *ring = &PLANS[0];
    const bool on_ring = screen_in(ring, at) >= 0;
    at.col += across[side];
    at.row += up[side];
    if (on_ring && at.row == ring->row) at.col = (at.col - ring->col + ring->width) % ring->width + ring->col;
    return at;
}

bool map_wall(MapPlace at, int side) {
    const MapSquare here = map_square(at), next = map_square(map_beside(at, side));
    if (here.room < 0 || here.room != next.room) return true;
    const int left = side == SIDE_RIGHT ? here.screen : next.screen;
    return (side == SIDE_LEFT || side == SIDE_RIGHT) && PLANS[here.room].split >> left & 1;
}

bool map_door(MapPlace at, int side) {
    const MapSquare here = map_square(at);
    return here.room >= 0 && plan_of(here.room, at.sheet)->doors[side] >> here.screen & 1;
}

bool map_entrance(const Map *map, MapSquare square) {
    for (int i = 0; i < ENTRANCE_COUNT; i++)
        if (ENTRANCES[i].room == square.room && ENTRANCES[i].screen == square.screen) return map->entrances >> i & 1;
    return false;
}
