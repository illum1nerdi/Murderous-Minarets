/* Checks the world map against the ROM and the rules in links.c, or prints it.
 *
 * usage: world ROM          check, then list the areas, rooms and ways
 *        world ROM --mazes  one line per dungeon cell, for compare_mazes.py
 *        world ROM --shops  the goods of every shop, for compare_shops.py */
#include "game/items.h"
#include "game/links.h"
#include "game/maze.h"
#include "game/world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game game;
static int failures;

static void fail(const Way *way, const char *what) {
    printf("FAIL %02X.%d column %d row %d: %s\n", way->room, way->screen, way->col, way->row, what);
    failures++;
}

static void enter(int room) {
    if (game.room.id == room) return;
    int fixed = room >= 0x0F && room <= 0x15 ? room + 0x29 : 0; /* as when climbing there */
    for (int link = 0; link < 0x55; link++) {
        const Warp warp = link_record(&rom, link);
        if (warp.room == room && warp.mode == MODE_SINGLE) fixed = warp.fixed_screen;
    }
    room_load(&game.room, &rom, room, world_mode(room), fixed);
}

/* Walks onto an entrance and waits to land. */
static void check_fall(const Way *way, bool all_dungeons) {
    Dungeon d;
    dungeon_load(&d, &rom, way->to, all_dungeons);
    game_start(&game, &rom);
    change_set(&game, CHANGE_ALL_DUNGEONS, all_dungeons);
    change_set(&game, CHANGE_NEW_DUNGEONS, all_dungeons);
    enter(way->room);
    game.screen = way->screen;
    game.scroll = 0;
    game.x = (uint8_t)(way->col * 8);
    game.y = (uint8_t)(way->row * 8 - 8);
    game.arriving = false;
    game_step(&game, &rom, BTN_DOWN);
    if (game.leaving == LEAVE_NO) fail(way, "he does not fall in");
    for (int i = 0; i < 500 && game.leaving != LEAVE_NO; i++) game_step(&game, &rom, 0);
    if (!(game.map.entrances >> way->to & 1)) fail(way, "the entrance is not marked");
    if (d.shop_first && !all_dungeons) {
        if (world_area(game.room.id) != AREA_SHOP) fail(way, "no shop there");
    } else if (game.room.id != ROOM_MAZE || game.map.dungeon != way->to || game.map.cell != d.start || !map_visited(&game.map, ROOM_MAZE, d.start)) {
        fail(way, "he lands elsewhere");
    }
}

static void check_way(const Way *way) {
    enter(way->room);
    if (way->when != WHEN_BELLS_BURNED) { /* that gate is not in the room until then */
        const int here = game.room.terrain[game.room.tile[way->row][way->screen * SCREEN_COLS + way->col]];
        const bool right = way->kind == WAY_EDGE ? here == TERRAIN_FLOOR || here == TERRAIN_DOORWAY
                                                 : here == (way->kind == WAY_CLIMB ? TERRAIN_PIT : way->exit);
        if (!right) fail(way, "the ROM has other terrain there");
    }
    if (way->kind == WAY_DUNGEON) {
        if (dungeon_entrance(way->to) != way) fail(way, "that dungeon has two entrances");
        check_fall(way, true);
        check_fall(way, false);
        return;
    }
    game.screen = way->screen;
    game.x = (uint8_t)(way->col * 8);
    game.y = (uint8_t)(way->kind == WAY_EDGE ? 0xC0 : way->row * 8 - 8);
    Warp warp;
    const bool fell = (way->kind == WAY_CLIMB && !way->exit) || (way->kind == WAY_EDGE && way->room < 0x26);
    if (!(fell ? link_fall(&game, &warp) : link_exit(&game, &rom, way->exit, &warp))) {
        fail(way, "closed in the game");
        return;
    }
    if (warp.room != way->to || warp.screen != way->to_screen) {
        printf("  the game goes to %02X.%d, the map to %02X.%d\n", warp.room, warp.screen, way->to, way->to_screen);
        fail(way, "leads elsewhere");
    }
    if (warp.mode != world_mode(way->to)) fail(way, "the room there has another shape");
}

/* Every exit tile in a room on the map must belong to a listed way. The kinds
 * between a way's own tiles and the wall behind it, or down the stairs past the
 * bottom of the screen, are never reached. */
static void check_complete(int room) {
    enter(room);
    for (int screen = 0; screen < world_screens(room); screen++)
        for (int row = 0; row < SCREEN_ROWS; row++)
            for (int col = 0; col < SCREEN_COLS; col++) {
                const int t = game.room.terrain[game.room.tile[row][screen * SCREEN_COLS + col]];
                if (t < 5 || t > 7) continue;
                bool found = false;
                for (int i = 0; i < world_way_count && !found; i++) {
                    const Way *w = &world_ways[i];
                    if (w->room != room || w->screen != screen) continue;
                    if (w->side == SIDE_DOWN && w->kind != WAY_CLIMB) found = row >= w->row && col >= w->col - 6 && col <= w->col + 9;
                    else if (w->side == SIDE_UP) found = row >= w->row - 4 && row <= w->row + 6 && abs(col - w->col) <= 3;
                    else found = w->exit == t && row >= w->row && row <= w->row + 3 && col >= w->col && col <= w->col + 1;
                }
                if (!found) printf("FAIL %02X.%d column %d row %d: exit %d is not on the map\n", room, screen, col, row, t), failures++;
            }
}

static void print_mazes(void) {
    for (int i = 0; i < DUNGEON_COUNT; i++) {
        Dungeon d;
        dungeon_load(&d, &rom, i, false);
        const Way *in = dungeon_entrance(i);
        printf("dungeon %d room %02X screen %d column %d row %d shop %d to %02X.%d seed %02X start %02X\n", i, in->room, in->screen, in->col, in->row,
               d.shop_first, d.out.room, d.out.screen, d.maze.seed, d.start);
        for (int cell = 0; cell < MAZE_CELLS; cell++) {
            const MazeCell m = maze_cell(d.maze, (uint8_t)cell);
            printf("cell %02X %d%d%d%d inside %d ring %d shop %d", cell, m.open[0], m.open[1], m.open[2], m.open[3], m.inside, m.ring, m.shop);
            const MazeEnemies e = maze_enemies(&rom, d.maze, (uint8_t)cell);
            printf(" enemies %02X colors %02X%02X%02X at", e.type, e.colors[0], e.colors[1], e.colors[2]);
            for (int k = 0; k < e.count; k++) printf(" %d,%d", e.at[k].x, e.at[k].y);
            printf(" helpers %d", e.helpers_apart ? MAZE_HELPERS_APART : e.count);
            for (int k = 0; k < e.helpers; k++) printf(" %d,%d", e.helper[k].x, e.helper[k].y);
            putchar('\n');
        }
    }
}

static void print_shops(void) {
    for (int shop = 0; shop < SHOP_COUNT; shop++)
        for (int stage = 0; stage < SHOP_STAGES; stage++)
            for (int place = 0; place < SHOP_GOODS; place++) {
                const ShopGood good = shop_good(&rom, shop, stage, place);
                printf("shop %d stage %d place %d item %02X price %d %s\n", shop, stage, place, good.item, good.price, item_name(&rom, good.item));
            }
}

/* The way out must be reachable from the start, and in the new dungeons so must every cell, with no doorway through an outer wall. */
static void check_dungeon(int index, bool planned) {
    Dungeon d;
    dungeon_load(&d, &rom, index, planned);
    int steps[MAZE_CELLS], queue[MAZE_CELLS], head = 0, tail = 0, shops = 0, chests = 0;
    for (int i = 0; i < MAZE_CELLS; i++) steps[i] = -1;
    steps[d.start] = 0;
    queue[tail++] = d.start;
    while (head < tail) {
        const uint8_t cell = (uint8_t)queue[head++];
        const MazeCell m = maze_cell(d.maze, cell);
        shops += m.ring == RING_SHOP;
        chests += m.ring == RING_NONE && m.open[0] + m.open[1] + m.open[2] + m.open[3] == 1;
        if (!maze_has(d.maze, cell)) printf("FAIL %s: cell %02X is outside\n", area_name[AREA_DUNGEON_1 + index], cell), failures++;
        for (int side = 0; side < 4; side++) {
            const uint8_t next = maze_neighbor(cell, side);
            if (!m.open[side]) continue;
            if (!maze_cell(d.maze, next).open[side ^ 2]) printf("FAIL %s: a door with one side\n", area_name[AREA_DUNGEON_1 + index]), failures++;
            if (steps[next] >= 0) continue;
            steps[next] = steps[cell] + 1;
            queue[tail++] = next;
        }
    }
    static const int rooms[DUNGEON_COUNT] = { 32, 32, 64, 64, 128, 128, 128, 256, 256, 256 };
    if (planned && tail != rooms[index]) printf("FAIL %s has %d rooms within reach\n", area_name[AREA_DUNGEON_1 + index], tail), failures++;
    if (steps[maze_out(d.maze)] < 0) printf("FAIL %s has no way out\n", area_name[AREA_DUNGEON_1 + index]), failures++;
    printf("%-10s  entered from %02X.%d, start row %d column %d, way out %d rooms away, %d rooms, %d shops and %d chests within reach, comes up in %02X.%d%s\n",
           area_name[AREA_DUNGEON_1 + index], dungeon_entrance(index)->room,
           dungeon_entrance(index)->screen, d.start >> 4, d.start & 15, steps[maze_out(d.maze)], tail, shops, chests, d.out.room, d.out.screen,
           d.shop_first ? " (a shop in the original, until the bells are burned)" : "");
}

/* The original has one table of bell bits by tower top, and hides the tower whose
 * bit, counted by courtyard screen, is set. */
static void check_bells(void) {
    enum { BELL_BITS = 0xF56F, SCREEN_BITS = 0x8355 };
    for (int i = 0; i < BELL_COUNT; i++) {
        const Bell *bell = &world_bells[i];
        int screen = -1;
        for (int w = 0; w < world_way_count; w++)
            if (world_ways[w].when == WHEN_BELL_LEFT && world_ways[w].to == i + 1) screen = world_ways[w].screen;
        const bool right = world_area(bell->room) == (AreaId)(AREA_TOWER_1 + i) && rom_byte(&rom, 0, BELL_BITS + (unsigned)bell->room - 0x0F) == bell->original &&
                           screen >= 0 && rom_byte(&rom, 1, SCREEN_BITS + (unsigned)screen) == bell->original;
        if (!right) printf("FAIL the bell of %s\n", area_name[AREA_TOWER_1 + i]), failures++;
    }
}

/* Every item is explained, and the text fits its box when wrapped at spaces. */
static void check_items(void) {
    for (int item = ITEM_NONE + 1; item < ITEM_COUNT; item++) {
        if (!item_name(&rom, item)) continue; /* the original's numbers for wearing nothing */
        const char *help = item_help(&rom, item);
        int lines = 0;
        while (help && *help) {
            int end = 0;
            for (int i = 0; i <= ITEM_HELP_WIDTH; i++) {
                if (help[i] == ' ' || !help[i]) end = i;
                if (!help[i]) break;
            }
            lines++;
            if (!end) lines = ITEM_HELP_LINES + 1; /* a word wider than the box */
            if (!end) break;
            help += end + (help[end] == ' ');
        }
        if (lines < 1 || lines > ITEM_HELP_LINES) printf("FAIL the explanation of item %02X takes %d lines\n", item, lines), failures++;
    }
    /* None, the starting gear of a careful buyer, the fake shield, and the best of all. */
    if (item_defense(&rom, ITEM_NONE, ITEM_NONE, ITEM_NONE) != 0 ||
        item_defense(&rom, ITEM_CHAIN_HELMET, ITEM_SHIELD, ITEM_LEATHER_ARMOR) != 13 ||
        item_defense(&rom, ITEM_CHAIN_HELMET, ITEM_CURSED_SHIELD, ITEM_LEATHER_ARMOR) != item_defense(&rom, ITEM_CHAIN_HELMET, ITEM_NONE, ITEM_LEATHER_ARMOR) ||
        item_defense(&rom, ITEM_HYPER_HELMET, ITEM_KINGS_SHIELD, ITEM_HYPER_ARMOR) != 62)
        printf("FAIL the defense table\n"), failures++;
}

/* Every ring that lies on a floor leads somewhere, and all that lead somewhere are there. With
 * the switch off, those that lead nowhere are too. */
static void check_rings(int index, bool no_decoys, bool planned) {
    enum { RING_TILE = 0x30, RING_ROW = 19, RING_COL = 13 };
    Dungeon d;
    dungeon_load(&d, &rom, index, planned);
    change_set(&game, CHANGE_NEW_DUNGEONS, planned);
    change_set(&game, CHANGE_NO_DECOYS, no_decoys);
    for (int cell = 0; cell < MAZE_CELLS; cell++) {
        if (!maze_has(d.maze, (uint8_t)cell)) continue;
        const int ring = maze_cell(d.maze, (uint8_t)cell).ring;
        maze_enter(&game, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)index, .cell = (uint8_t)cell });
        const bool there = game.room.tile[RING_ROW][RING_COL] == RING_TILE;
        if (there == (ring != RING_NONE && !(no_decoys && ring == RING_BLIND))) continue;
        printf("FAIL Dungeon %d cell %02X: its ring\n", index + 1, cell);
        failures++;
    }
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: world ROM [--mazes | --shops]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    if (argc > 2 && strcmp(argv[2], "--mazes") == 0) return print_mazes(), 0;
    if (argc > 2 && strcmp(argv[2], "--shops") == 0) return print_shops(), 0;

    game.room.id = -1;
    for (int i = 0; i < world_way_count; i++) check_way(&world_ways[i]);
    check_bells();
    check_items();
    for (int area = 0; area < AREA_COUNT; area++) {
        if (area >= AREA_DUNGEON_1 && area <= AREA_DUNGEON_10) {
            check_dungeon(area - AREA_DUNGEON_1, true);
            check_dungeon(area - AREA_DUNGEON_1, false);
            check_rings(area - AREA_DUNGEON_1, true, true);
            check_rings(area - AREA_DUNGEON_1, false, true);
            check_rings(area - AREA_DUNGEON_1, false, false);
            continue;
        }
        printf("%-14s rooms", area_name[area]);
        for (int room = 0; room < ROOM_COUNT; room++) {
            if ((int)world_area(room) != area) continue;
            printf(" %02X", room);
            if (area != AREA_SHOP && area != AREA_UNUSED) check_complete(room);
        }
        puts("");
    }
    printf("%d ways, %d problems\n", world_way_count, failures);
    return failures > 0;
}
