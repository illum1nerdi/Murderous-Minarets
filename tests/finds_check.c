/* Checks each dungeon's Map and Compass by playing: walks the prince from the start
 * to both, sees that he takes them, and that the maps then show the right cells.
 * Usage: finds_check ROM [FOLDER]; with a folder, saves pictures as raw NES colors. */
#include "game/dungeonmap.h"
#include "game/minimap.h"
#include "game/status.h"
#include "game/world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game game;
static uint8_t view[VIEW_H][VIEW_W];
static const char *folder;
static int bad;

static void check(bool ok, int dungeon, const char *what) {
    if (!ok) bad++, printf("FAIL dungeon %d: %s\n", dungeon + 1, what);
}

/* The enemies stay out of it. */
static void step(uint8_t buttons) {
    for (int i = 0; i < ENEMY_MAX; i++) game.enemy[i].built = false;
    game_step(&game, &rom, buttons);
}

static void save(int dungeon, const char *name, bool full) {
    if (!folder) return;
    char path[600];
    if (full) {
        render_dungeonmap(&game, 0, view);
    } else {
        render_game(&game, &rom, view);
        render_minimap(&game, view);
        render_status(&game, view);
    }
    snprintf(path, sizeof path, "%s/d%d-%s.raw", folder, dungeon + 1, name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fwrite(view, 1, sizeof view, f);
    fclose(f);
}

/* Cells from every cell to the goal. */
static void measure(uint8_t seed, uint8_t goal, int steps[MAZE_CELLS]) {
    uint8_t queue[MAZE_CELLS];
    int head = 0, tail = 0;
    for (int i = 0; i < MAZE_CELLS; i++) steps[i] = -1;
    steps[goal] = 0;
    queue[tail++] = goal;
    while (head < tail) {
        const uint8_t cell = queue[head++];
        const MazeCell here = maze_cell(seed, cell);
        for (int side = 0; side < 4; side++) {
            const uint8_t next = maze_neighbor(cell, side);
            if (here.open[side] && steps[next] < 0) steps[next] = steps[cell] + 1, queue[tail++] = next;
        }
    }
}

/* One step toward a point, across and then up or down. */
static bool walk_to(int x, int y) {
    const int dx = x - game.x, dy = y - game.y;
    if (abs(dx) <= 1 && abs(dy) <= 1) return true;
    step(abs(dx) > 1 ? (dx > 0 ? BTN_RIGHT : BTN_LEFT) : dy > 0 ? BTN_DOWN : BTN_UP);
    return false;
}

/* From the doorway he came in by to the one on that side, around a ring in the middle. */
static bool cross(int side, bool ring) {
    const int lane = game.x < 0x78 ? 0x58 : 0x98, edge = side == SIDE_LEFT ? 0x58 : 0x98;
    const int around[4][2] = { { lane, game.y }, { lane, side == SIDE_UP ? 0x86 : 0xA6 },
                               { side == SIDE_UP || side == SIDE_DOWN ? 0x78 : edge, side == SIDE_UP ? 0x86 : 0xA6 },
                               { side == SIDE_UP || side == SIDE_DOWN ? 0x78 : edge, side == SIDE_UP ? 0x86 : side == SIDE_DOWN ? 0xA6 : 0x94 } };
    for (int i = ring ? 0 : 3; i < 4; i++) {
        int patience = 400;
        while (patience && !walk_to(ring ? around[i][0] : 0x78, ring ? around[i][1] : 0x94)) patience--;
        if (!patience) return false;
    }
    return true;
}

/* Walks with the buttons from cell to cell. */
static bool walk_cells(uint8_t goal) {
    static const uint8_t button[4] = { [SIDE_UP] = BTN_UP, [SIDE_RIGHT] = BTN_RIGHT, [SIDE_DOWN] = BTN_DOWN, [SIDE_LEFT] = BTN_LEFT };
    int steps[MAZE_CELLS];
    measure(game.map.seed, goal, steps);
    while (game.map.cell != goal) {
        const uint8_t cell = game.map.cell;
        const MazeCell here = maze_cell(game.map.seed, cell);
        int side = 0;
        while (side < 4 && !(here.open[side] && steps[cell] > 0 && steps[maze_neighbor(cell, side)] == steps[cell] - 1)) side++;
        if (side == 4) return false;
        int patience = 1500;
        if (!cross(side, here.ring >= RING_SHOP)) return false;
        while (patience-- && game.map.cell == cell && game.room.id == ROOM_MAZE) step(button[side]);
        while (game.leaving != LEAVE_NO) step(0);
        if (game.map.cell == cell || game.room.id != ROOM_MAZE) return false;
    }
    return true;
}

static int count_seen(MapSeen seen) {
    int count = 0;
    for (int i = 0; i < MAZE_CELLS; i++) count += map_seen(&game.map, ROOM_MAZE, i) == seen;
    return count;
}

static int count_marks(MapMark mark) {
    int count = 0;
    for (int i = 0; i < MAZE_CELLS; i++) count += map_mark(&game.map, (MapSquare){ ROOM_MAZE, i }) == mark;
    return count;
}

/* The cells of the full-screen map as NES tiles; the marks over them are sprites. */
static int count_tiles(void) {
    static uint8_t tiles[1024][64];
    static Game plain;
    int count = 0;
    plain = game;
    plain.map.compasses = 0;
    render_dungeonmap(&plain, 30, view); /* while his own marker is hidden */
    for (int at = 0; at < 24 * 24; at++) {
        uint8_t tile[64];
        for (int i = 0; i < 64; i++) tile[i] = view[32 + at / 24 * 8 + i / 8][8 + at % 24 * 8 + i % 8];
        int same = 0;
        while (same < count && memcmp(tiles[same], tile, 64) != 0) same++;
        if (same == count) memcpy(tiles[count++], tile, 64);
    }
    return count;
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: finds_check ROM [FOLDER]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    if (argc > 2) folder = argv[2];

    game_start(&game, &rom);
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, d);
        int from_start[MAZE_CELLS], cell_of[3] = { -1, -1, -1 }, reachable = 0, shops = 0;
        measure(dungeon.seed, dungeon.start, from_start);
        for (int i = 0; i < MAZE_CELLS; i++) {
            const MazeCell cell = maze_cell(dungeon.seed, (uint8_t)i);
            reachable += from_start[i] >= 0;
            shops += from_start[i] >= 0 && cell.ring == RING_SHOP;
            const DungeonFind item = dungeon_find(d, i);
            if (item == FIND_NONE) continue;
            cell_of[item] = i;
            check(from_start[i] > 0, d, "an item cannot be reached");
            check(cell.ring == RING_NONE, d, "an item lies on a ring");
            check(cell.open[0] + cell.open[1] + cell.open[2] + cell.open[3] == 1, d, "an item is not in a dead end");
        }

        game_enter(&game, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = dungeon.start,
                                        .x = 0x78, .y = 0xA0, .face_out = true });
        check(count_seen(SEEN_ON_MAP) == 0 && count_seen(SEEN_VISITED) == 1, d, "the map is not empty at first");
        int chests = 0;
        for (int i = 0; i < MAZE_CELLS; i++) chests += map_chest(&game.map, i);
        for (int item = FIND_MAP; item <= FIND_COMPASS; item++) {
            check(walk_cells((uint8_t)cell_of[item]), d, item == FIND_MAP ? "no way to the Map" : "no way to the Compass");
            save(d, item == FIND_MAP ? "map-room" : "compass-room", false);
            for (int i = 0; i < 300 && !game.found; i++) walk_to(0x78, 0x98);
            check(game.found == item, d, item == FIND_MAP ? "the Map was not taken" : "the Compass was not taken");
            check(map_find(&game.map, cell_of[item]) == FIND_NONE, d, "an item is still there after he took it");
            save(d, item == FIND_MAP ? "map-found" : "compass-found", false);
            const int x = game.x, y = game.y;
            for (int i = 0; i < 99; i++) step(BTN_LEFT);
            check(game.x == x && game.y == y && game.found, d, "he moved while holding an item up");
            step(0);
            check(!game.found, d, "he never puts the item away");
            save(d, item == FIND_MAP ? "map-full" : "compass-full", true);
            if (item == FIND_MAP) {
                check(count_seen(SEEN_VISITED) + count_seen(SEEN_ON_MAP) == reachable, d, "the Map shows the wrong cells");
                check(count_marks(MARK_NONE) == MAZE_CELLS, d, "marks without the Compass");
            } else {
                check(count_marks(MARK_SHOP) == shops && count_marks(MARK_EXIT) == 1 && count_marks(MARK_ITEM) == chests, d, "the Compass marks the wrong cells");
            }
        }
        save(d, "after", false);
        /* The Compass on its own, with the Map still to find. */
        const uint16_t maps = game.map.dungeon_maps;
        game.map.dungeon_maps = 0;
        check(count_seen(SEEN_ON_MAP) == 0 && count_marks(MARK_ITEM) == chests + 1, d, "the Compass alone does not mark the Map");
        save(d, "compass-only", true);
        game.map.dungeon_maps = maps;
        const int tiles = count_tiles();
        check(tiles <= 256, d, "the full-screen map needs too many tiles");
        printf("dungeon %d: Map %d cells from the start, Compass %d; %d cells, %d shops; %d tiles\n", d + 1, from_start[cell_of[FIND_MAP]],
               from_start[cell_of[FIND_COMPASS]], reachable, shops, tiles);
    }
    check(game.map.dungeon_maps == 0x3FF && game.map.compasses == 0x3FF, 0, "not every item is kept");
    printf("%d problems\n", bad);
    return bad != 0;
}
