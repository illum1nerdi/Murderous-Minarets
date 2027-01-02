#include "shopdoors.h"
#include "world.h"

typedef struct {
    uint8_t sheet;
    int8_t col, row; /* of screen 0; rows count upward */
    uint8_t width, height;
    uint8_t split; /* screens with a wall between them and the next */
} RoomPlan;

/* width 0: not on the map. */
static const RoomPlan PLANS[ROOM_COUNT] = {
    [0x00] = { 0, 1, 9, 8, 1, 0 },
    [0x01] = { 1, 0, 0, 1, 4, 0 },
    [0x02] = { 2, 0, 0, 1, 4, 0 },
    [0x03] = { 3, 0, 0, 1, 4, 0 },
    [0x04] = { 4, 0, 0, 1, 4, 0 },
    [0x05] = { 5, 0, 0, 1, 4, 0 },
    [0x06] = { 6, 0, 0, 1, 4, 0 },
    [0x07] = { 7, 0, 0, 1, 4, 0 },
    [0x08] = { 1, 0, 4, 1, 4, 0 },
    [0x09] = { 2, 0, 4, 1, 4, 0 },
    [0x0A] = { 3, 0, 4, 1, 4, 0 },
    [0x0B] = { 4, 0, 4, 1, 4, 0 },
    [0x0C] = { 5, 0, 4, 1, 4, 0 },
    [0x0D] = { 6, 0, 4, 1, 4, 0 },
    [0x0E] = { 7, 0, 4, 1, 4, 0 },
    [0x0F] = { 1, 0, 8, 1, 1, 0 },
    [0x10] = { 2, 0, 8, 1, 1, 0 },
    [0x11] = { 3, 0, 8, 1, 1, 0 },
    [0x12] = { 4, 0, 8, 1, 1, 0 },
    [0x13] = { 5, 0, 8, 1, 1, 0 },
    [0x14] = { 6, 0, 8, 1, 1, 0 },
    [0x15] = { 7, 0, 8, 1, 1, 0 },
    [0x1C] = { 1, 1, 2, 1, 1, 0 },
    [0x1D] = { 7, 1, 3, 1, 1, 0 },
    [0x1E] = { 3, 1, 0, 1, 1, 0 },
    [0x1F] = { 6, -1, 2, 1, 1, 0 },
    [0x20] = { 6, -2, 2, 1, 1, 0 },
    [0x21] = { 2, -1, 5, 1, 1, 0 },
    [0x22] = { 3, 1, 7, 1, 1, 0 },
    [0x23] = { 4, 1, 6, 1, 1, 0 },
    [0x24] = { 7, -1, 6, 1, 1, 0 },
    [0x26] = { 0, 1, 0, 4, 1, 0 },
    [0x28] = { 0, 0, 1, 4, 1, 0 },
    [0x29] = { 0, 0, 2, 4, 1, 4 },
    [0x2A] = { 0, 0, 3, 4, 1, 1 },
    [0x2B] = { 0, 0, 4, 4, 1, 0 },
    [0x2C] = { 0, 2, 5, 4, 1, 0 },
    [0x2D] = { 0, 2, 6, 4, 1, 2 },
    [0x2E] = { 0, 2, 7, 4, 1, 4 },
    [0x2F] = { 0, 2, 8, 4, 1, 0 },
    [0x39] = { 8, 0, 0, 1, 4, 0 },
    [0x3A] = { 8, 0, 4, 1, 1, 0 },
    [0x3B] = { 8, 0, 5, 1, 1, 0 },
    [0x3C] = { 8, 0, 6, 1, 1, 0 },
};

/* This side room joins the first and fifth towers, so it is on both sheets. */
enum { SHARED_ROOM = 0x1C };
static const RoomPlan SHARED_AGAIN = { 5, -1, 2, 1, 1, 0 };

/* In the original, two of the dungeon entrances lead to shops until the bells are burned. */
static const struct { uint8_t shop, dungeon; } SHOPS[2] = { { 0x31, 2 }, { 0x36, 7 } };

int map_original(int room) {
    static const uint8_t original[6] = { 0x00, 0x02, 0x04, 0x08, 0x0C, 0x0D };
    return room >= 0x16 && room <= 0x1B ? original[room - 0x16] : room;
}

int map_room_shown(const Map *map, int room) { return map_original(map->room) == room ? map->room : room; }

static const RoomPlan *plan_of(int room, int sheet) {
    return room == SHARED_ROOM && sheet == SHARED_AGAIN.sheet ? &SHARED_AGAIN : &PLANS[room];
}

void map_visit(Map *map, int room, int screen) {
    if (room == ROOM_MAZE) map->maze_visited[map->dungeon][screen / 8] |= (uint8_t)(1 << screen % 8);
    else map->visited[room] |= (uint8_t)(1 << screen);
    map->room = (uint8_t)room;
    map->screen = (uint8_t)screen;
    for (int i = 0; i < 2; i++)
        if (SHOPS[i].shop == room && map->shops_first) map->entrances |= (uint16_t)(1 << SHOPS[i].dungeon);
    const RoomPlan *plan = plan_of(map_original(room), map->sheet);
    if (plan->width) map->sheet = plan->sheet;
}

bool map_visited(const Map *map, int room, int screen) {
    if (room == ROOM_MAZE) return map->maze_visited[map->dungeon][screen / 8] >> screen % 8 & 1;
    return map->visited[room] >> screen & 1;
}

static bool dungeon_bit(uint16_t bits, const Map *map) {
    return !map->no_finds && bits >> map->dungeon & 1;
}

static bool can_reach(const Map *map, int cell) {
    return map->maze_reach[cell / 8] >> cell % 8 & 1;
}

bool map_exit_shown(const Map *map) {
    return !map->no_fire && map->exits_shown >> map->dungeon & 1;
}

MapSeen map_seen(const Map *map, int room, int screen) {
    if (room == ROOM_MAZE && !maze_has(map->maze, (uint8_t)screen)) return SEEN_NO; /* from before the dungeon was planned anew */
    if (map_visited(map, room, screen)) return SEEN_VISITED;
    if (room == ROOM_MAZE && screen == maze_out(map->maze) && map_exit_shown(map)) return SEEN_ON_MAP;
    return room == ROOM_MAZE && dungeon_bit(map->dungeon_maps, map) && can_reach(map, screen) ? SEEN_ON_MAP : SEEN_NO;
}

int map_find(const Map *map, int cell) {
    if (map->no_finds) return FIND_NONE;
    for (int item = FIND_MAP; item <= FIND_COMPASS; item++) {
        const Dropped *drop = &map->dropped[map->dungeon][item - 1];
        if (drop->lies && drop->cell == cell) return item;
    }
    return FIND_NONE;
}

bool map_chest_room(const Map *map, int cell) {
    if (map->no_chests || !can_reach(map, cell)) return false;
    const MazeCell here = maze_cell(map->maze, (uint8_t)cell);
    return here.open[0] + here.open[1] + here.open[2] + here.open[3] == 1 && here.ring == RING_NONE;
}

bool map_chest(const Map *map, int cell) {
    return !(map->chests_broken[map->dungeon][cell / 8] >> cell % 8 & 1) && map_chest_room(map, cell);
}

MapMark map_mark(const Map *map, MapSquare square) {
    if (square.room != ROOM_MAZE) return MARK_NONE;
    const bool compass = dungeon_bit(map->compasses, map);
    if (!compass && square.screen == maze_out(map->maze)) return map_exit_shown(map) ? MARK_EXIT : MARK_NONE;
    if (!compass && !(map->seen_marks && map_visited(map, ROOM_MAZE, square.screen))) return MARK_NONE;
    if (!can_reach(map, square.screen)) return MARK_NONE;
    if (map_find(map, square.screen) != FIND_NONE || map_chest(map, square.screen)) return MARK_ITEM;
    if (map->seen_marks && map_chest_room(map, square.screen)) return MARK_TAKEN;
    switch (maze_cell(map->maze, (uint8_t)square.screen).ring) {
    case RING_SHOP: return MARK_SHOP;
    case RING_OUT: return MARK_EXIT;
    default: return MARK_NONE;
    }
}

static MapPlace cell_place(int sheet, int cell) {
    return (MapPlace){ sheet, cell % MAZE_SIZE, cell / MAZE_SIZE };
}

static uint8_t cell_at(MapPlace at) {
    return (uint8_t)(at.row * MAZE_SIZE + at.col);
}

MapPlace map_place(const Map *map, int room, int screen) {
    if (room == ROOM_MAZE) return cell_place(SHEET_DUNGEON_1 + map->dungeon, screen);
    if (room == ROOM_MAZE_SHOP) return cell_place(SHEET_DUNGEON_1 + map->dungeon, map->cell);
    for (int i = 0; i < SHOP_DOORS && map->shop_doors; i++) {
        if (shop_doors[i].shop == room) {
            room = shop_doors[i].room;
            screen = shop_doors[i].screen;
        }
    }
    for (int i = 0; i < 2; i++) {
        if (SHOPS[i].shop == room) {
            const Way *entrance = dungeon_entrance(SHOPS[i].dungeon);
            room = entrance->room;
            screen = entrance->screen;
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
    if (at.sheet >= SHEET_DUNGEON_1) return (MapSquare){ ROOM_MAZE, cell_at(at) };
    for (int room = 0; room < ROOM_COUNT; room++) {
        const int screen = screen_in(plan_of(room, at.sheet), at);
        if (screen >= 0) return (MapSquare){ room, screen };
    }
    return (MapSquare){ -1, 0 };
}

MapPlace map_beside(MapPlace at, int side) {
    static const int8_t across[SIDES] = { 0, 1, 0, -1 }, up[SIDES] = { 1, 0, -1, 0 };
    if (at.sheet >= SHEET_DUNGEON_1) return cell_place(at.sheet, maze_neighbor(cell_at(at), side));
    const RoomPlan *ring = &PLANS[0];
    const bool on_ring = screen_in(ring, at) >= 0;
    at.col += across[side];
    at.row += up[side];
    if (on_ring && at.row == ring->row) at.col = (at.col - ring->col + ring->width) % ring->width + ring->col;
    return at;
}

bool map_wall(MapPlace at, int side) {
    if (at.sheet >= SHEET_DUNGEON_1) return true;
    const MapSquare here = map_square(at), next = map_square(map_beside(at, side));
    if (here.room < 0 || here.room != next.room) return true;
    const int left = side == SIDE_RIGHT ? here.screen : next.screen;
    return (side == SIDE_LEFT || side == SIDE_RIGHT) && PLANS[here.room].split >> left & 1;
}

/* Whether this way is a door on that side of the square, seen from either end. */
static bool door_here(const Map *map, const Way *way, MapSquare here, int side) {
    if (way->kind == WAY_DUNGEON || (way->when == WHEN_BELLS_BURNED && !map->gate_open)) return false;
    if (map_original(way->room) != way->room || map_original(way->to) != way->to) return false; /* doubles are a secret */
    if (way->room == here.room && way->screen == here.screen) return way->side == side;
    return way->to == here.room && way->to_screen == here.screen && (way->side + 2) % SIDES == side;
}

bool map_door(const Map *map, MapPlace at, int side) {
    if (at.sheet >= SHEET_DUNGEON_1) return maze_cell(map->maze, cell_at(at)).open[side];
    const MapSquare here = map_square(at);
    if (here.room != map->room && here.room == map_original(map->room)) {
        for (int i = 0; i < world_way_count; i++) {
            const Way *way = &world_ways[i];
            if (way->room == map->room && way->screen == here.screen && way->side == side) return map_wall(at, side);
        }
        return false;
    }
    /* The shared room shows only the door to the tower whose sheet this is. */
    if (here.room == SHARED_ROOM && side != (at.sheet == SHARED_AGAIN.sheet ? SIDE_RIGHT : SIDE_LEFT)) return false;
    for (int i = 0; i < world_way_count; i++)
        if (door_here(map, &world_ways[i], here, side)) return true;
    return false;
}

int map_entrance(const Map *map, MapSquare square) {
    for (int i = 0; i < DUNGEON_COUNT; i++) {
        const Way *way = dungeon_entrance(i);
        if (way->room == square.room && way->screen == square.screen) return map->entrances >> i & 1 ? i : -1;
    }
    return -1;
}

bool map_only_shop(const Map *map, int dungeon) {
    for (int i = 0; i < 2; i++)
        if (SHOPS[i].dungeon == dungeon) return map->shops_first && !map->gate_open;
    return false;
}

bool map_shop_door(const Map *map, MapSquare square) {
    for (int i = 0; i < SHOP_DOORS && map->shop_doors; i++)
        if (shop_doors[i].room == square.room && shop_doors[i].screen == square.screen) return map_visited(map, shop_doors[i].shop, 0);
    return false;
}
