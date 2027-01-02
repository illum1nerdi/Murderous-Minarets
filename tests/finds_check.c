/* Checks each dungeon's Map and Compass: how many enemies must die before they drop,
 * that they fall where the prince can walk and stay there, that he takes them, and that
 * the maps then show the right cells.
 * Usage: finds_check ROM [FOLDER]; with a folder, saves pictures as raw NES colors. */
#include "game/dungeonmap.h"
#include "game/finds.h"
#include "game/minimap.h"
#include "game/secondmap.h"
#include "game/status.h"
#include "game/world.h"
#include "view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game game;
static Color view[VIEW_H][VIEW_W];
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

static void write(const char *name, int dungeon) {
    if (!folder) return;
    char path[600];
    snprintf(path, sizeof path, "%s/d%d-%s.raw", folder, dungeon + 1, name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    write_view(view[0], VIEW_H * VIEW_W, f);
    fclose(f);
}

static void save(int dungeon, const char *name, bool full) {
    if (!folder) return;
    if (full) {
        render_dungeonmap(&game, 0, view);
    } else {
        render_game(&game, &rom, view);
        render_minimap(&game, view);
        render_status(&game, view);
    }
    write(name, dungeon);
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
    change_set(&plain, CHANGE_SEEN_MARKS, false);
    render_dungeonmap(&plain, 30, view); /* while his own marker is hidden */
    for (int at = 0; at < 24 * 24; at++) {
        uint8_t tile[64];
        for (int i = 0; i < 64; i++) tile[i] = view[40 + at / 24 * 8 + i / 8][8 + at % 24 * 8 + i % 8];
        int same = 0;
        while (same < count && memcmp(tiles[same], tile, 64) != 0) same++;
        if (same == count) memcpy(tiles[count++], tile, 64);
    }
    return count;
}

/* He has one of them already, or not. */
static void own(int d, int item, bool has) {
    uint16_t *owned = item == FIND_MAP ? &game.map.dungeon_maps : &game.map.compasses;
    *owned = (uint16_t)(has ? *owned | 1u << d : *owned & ~(1u << d));
}

static MapMark mark_at(int cell) { return map_mark(&game.map, (MapSquare){ ROOM_MAZE, cell }); }

static void enter(int d, int cell);

/* The corner of the screen with the minimap at this moment. */
static void minimap_at(unsigned clock, Color out[VIEW_H][VIEW_W]) {
    game.clock = clock;
    render_minimap(&game, out);
}

/* Without the Compass a shop or a chest is marked once he has been there, and a broken
 * chest has its check with the Compass and without. */
static void check_seen_marks(void) {
    static Color one[VIEW_H][VIEW_W], two[VIEW_H][VIEW_W];
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        game_start(&game, &rom);
        game_step(&game, &rom, 0);
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, d, true);
        enter(d, dungeon.start);
        int shops = 0, chests = 0;
        for (int i = 0; i < MAZE_CELLS; i++) {
            if (!(game.map.maze_reach[i / 8] >> i % 8 & 1) || i == dungeon.start) continue;
            const bool shop = maze_cell(dungeon.maze, (uint8_t)i).ring == RING_SHOP, chest = map_chest(&game.map, i);
            check(mark_at(i) == MARK_NONE, d, "a room is marked before he has been there");
            enter(d, i);
            check(mark_at(i) == (shop ? MARK_SHOP : chest ? MARK_ITEM : MARK_NONE), d, "a room he is in has the wrong mark");
            minimap_at(0, one);
            minimap_at(63, two);
            check((memcmp(one, two, sizeof one) != 0) == (shop || chest), d, "the minimap does not show the mark of the room he is in");
            shops += shop;
            if (!chest) continue;
            if (!chests) save(d, "seen-chest-full", true);
            chests++;
            game.map.chests_broken[d][i / 8] |= (uint8_t)(1 << i % 8);
            check(mark_at(i) == MARK_TAKEN, d, "a broken chest has no check");
            minimap_at(63, one);
            check(memcmp(one, two, sizeof one) != 0, d, "the minimap does not show the check");
            own(d, FIND_COMPASS, true);
            check(mark_at(i) == MARK_TAKEN, d, "a broken chest has no check with the Compass");
            change_set(&game, CHANGE_SEEN_MARKS, false);
            check(mark_at(i) == MARK_NONE, d, "a check though switched off");
            change_set(&game, CHANGE_SEEN_MARKS, true);
            own(d, FIND_COMPASS, false);
            if (chests % 2) game.map.chests_broken[d][i / 8] &= (uint8_t)~(1 << i % 8);
        }
        check(count_marks(MARK_SHOP) == shops && count_marks(MARK_TAKEN) == chests / 2 && count_marks(MARK_ITEM) == chests - chests / 2, d, "not every mark stays");
        check(count_marks(MARK_EXIT) == 0, d, "the exit shows without the Compass");
        save(d, "seen-full", true);
        for (int i = 0; i < MAZE_CELLS && folder; i++) {
            const int beside = maze_neighbor((uint8_t)i, SIDE_LEFT);
            if (mark_at(i) != MARK_TAKEN) continue;
            game.clock = 0;
            enter(d, beside);
            save(d, "seen-room", false);
            break;
        }
        change_set(&game, CHANGE_SEEN_MARKS, false);
        check(count_marks(MARK_SHOP) + count_marks(MARK_ITEM) + count_marks(MARK_TAKEN) == 0, d, "marks though switched off");

        /* The minimap's sprites on the NES, 8x16: 12 for the window, and one for each thing in other colors. */
        change_set(&game, CHANGE_SEEN_MARKS, true);
        int most = 0, line = 0;
        for (int i = 0; i < MAZE_CELLS; i++) {
            if (!map_visited(&game.map, ROOM_MAZE, i)) continue;
            int count[3] = { 0, 1, 0 }; /* he is in the middle */
            for (int row = -1; row <= 1; row++)
                for (int col = -2; col <= 2; col++) {
                    const int x = i % MAZE_SIZE + col, y = i / MAZE_SIZE + row;
                    if ((row || col) && x >= 0 && x < MAZE_SIZE && y >= 0 && y < MAZE_SIZE) count[row + 1] += mark_at(y * MAZE_SIZE + x) == MARK_SHOP;
                }
            const int all = count[0] + count[1] + count[2];
            if (all > most) most = all;
            for (int row = 0; row < 2; row++)
                if (count[row] + count[row + 1] > line) line = count[row] + count[row + 1];
        }
        printf("dungeon %d: the minimap takes up to %d sprites, %d on a line\n", d + 1, 12 + most, 6 + line);
    }
}

/* Every place he gets to by walking, a step at a time. */
static bool reached[256][256];
static void walk_all(void) {
    static struct { uint8_t x, y; } open[256 * 256];
    static const uint8_t ways[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT };
    static Game before;
    int count = 0;
    memset(reached, 0, sizeof reached);
    before = game;
    for (int i = 0; i < FIND_KINDS; i++) before.map.dropped[game.map.dungeon][i].lies = false;
    open[count].x = game.x, open[count++].y = game.y;
    reached[game.y][game.x] = true;
    const Game kept = game;
    while (count) {
        const uint8_t x = open[--count].x, y = open[count].y;
        for (int i = 0; i < 4; i++) {
            game = before;
            game.x = x, game.y = y;
            game.last_v = game.last_h = 0;
            step(ways[i]);
            if (game.leaving != LEAVE_NO || reached[game.y][game.x]) continue;
            reached[game.y][game.x] = true;
            open[count].x = game.x, open[count++].y = game.y;
        }
    }
    game = kept;
}

static bool can_take(const Dropped *drop) {
    for (int dy = -11; dy <= 11; dy++)
        for (int dx = -11; dx <= 11; dx++) {
            const int x = drop->x + dx, y = drop->y + dy;
            if (x >= 0 && x < 256 && y >= 0 && y < 256 && reached[y][x]) return true;
        }
    return false;
}

static void enter(int d, int cell) {
    game_enter(&game, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = (uint8_t)cell,
                                    .x = 0x78, .y = 0xA0, .face_out = true });
}

/* An enemy dies here, and the game runs until it is gone. */
static void slay(int x, int y) {
    const uint8_t at_x = game.x, at_y = game.y;
    game.hp = game.hp_max; /* the smoke of an enemy can still hurt */
    for (int i = 1; i < ENEMY_MAX; i++) game.enemy[i].built = false;
    game.enemy[0] = (Enemy){ .type = 0x03, .built = true, .slain = true, .x = (uint8_t)x, .y = (uint8_t)y, .twin = -1, .body = -1 };
    for (int i = 0; i < 40 && !game.enemy[0].gone && !game.enemy[0].drop; i++) {
        game.x = at_x, game.y = at_y;
        game_step(&game, &rom, 0);
    }
}

static bool lies(int d, int item) { return game.map.dropped[d][item - 1].lies; }

/* How many must die before one drops, and how many more before the other, over many games. */
static void check_odds(void) {
    enum { RUNS = 3000 };
    static Game start;
    long first = 0, second = 0;
    int most = 0, first_tenth = 0, soon = 0, maps = 0;
    enter(0, game.map.cell);
    step(0);
    start = game;
    for (int run = 0; run < RUNS; run++) {
        const uint32_t seed = game.seed;
        game = start;
        game.seed = seed;
        int at = 0;
        for (int kills = 1; kills <= 400; kills++) {
            const int before = game.map.maze_kills[0];
            slay(0x20, 0xA8);
            const bool map = lies(0, FIND_MAP), compass = lies(0, FIND_COMPASS);
            check(!(map && compass), 0, "both lie in one room");
            const int counted = before < FIND_ODDS - 1 ? before + 1 : before;
            check(game.map.maze_kills[0] == (map || compass ? counted / 2 : counted), 0, "the count is wrong, or not halved by a drop");
            if (!map && !compass) continue;
            if (!at) {
                at = kills;
                first += kills;
                first_tenth += kills <= 20;
                maps += map;
                own(0, map ? FIND_MAP : FIND_COMPASS, true);
                enter(0, game.map.cell); /* only another visit can bring the other */
                continue;
            }
            check(map != compass && (game.map.dungeon_maps & 1) != map, 0, "it drops again after he has it");
            second += kills - at;
            soon += kills - at <= 20;
            if (kills - at > most) most = kills - at;
            at = -1;
            break;
        }
        check(at == -1, 0, "not both dropped");
    }
    printf("over %d games one drops after %ld enemies on average, within 20 in %d of 100; the other after %ld more, at most %d, within 20 in %d of 100; the Map first in %d of 100\n",
           RUNS, first / RUNS, first_tenth * 100 / RUNS, second / RUNS, most, soon * 100 / RUNS, maps * 100 / RUNS);
    check(labs(first / RUNS - 67) <= 4 && most <= FIND_ODDS && labs(maps - RUNS / 2) < RUNS / 20, 0, "the odds are off");

    /* Both would be certain: one falls, as often the Map as the Compass, and nothing more in that room. */
    int which[2] = { 0 };
    for (int run = 0; run < 400; run++) {
        const uint32_t seed = game.seed;
        game = start;
        game.seed = seed;
        game.map.maze_kills[0] = FIND_ODDS - 1;
        slay(0x20, 0xA8);
        check(lies(0, FIND_MAP) != lies(0, FIND_COMPASS), 0, "not one of two");
        which[lies(0, FIND_COMPASS)]++;
        game.map.maze_kills[0] = FIND_ODDS - 1;
        slay(0x40, 0xA8);
        check(lies(0, FIND_MAP) != lies(0, FIND_COMPASS), 0, "a second one drops in the same room");
        check(game.map.maze_kills[0] == FIND_ODDS - 1, 0, "kills count on in the room where one dropped");
        game.map.maze_kills[0] = 40;
        for (int i = 0; i < 5; i++) slay(0x40, 0xA8);
        check(game.map.maze_kills[0] == 40, 0, "kills count on in the room where one dropped");
        enter(0, game.map.cell);
        slay(0x40, 0xA8);
        check(game.map.maze_kills[0] == 41 || game.map.find_fell, 0, "kills don't count again in the next room");
    }
    check(which[0] > 150 && which[1] > 150, 0, "one of them is preferred");
    game = start;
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
    check_odds();
    game_start(&game, &rom);
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, d, true);
        enter(d, dungeon.start);
        check(count_seen(SEEN_ON_MAP) == 0 && count_seen(SEEN_VISITED) == 1, d, "the map is not empty at first");
        check(game.map.maze_kills[d] == 0, d, "it counts what died elsewhere");
        int reachable = 0, shops = 0, chests = 0, enemies = 0, drops = 0;

        /* In every cell, enemies that die where they start: what they drop must be in reach. */
        static Game clean;
        clean = game;
        for (int i = 0; i < MAZE_CELLS; i++) {
            if (!(clean.map.maze_reach[i / 8] >> i % 8 & 1)) continue;
            const MazeEnemies here = maze_enemies(&rom, dungeon.maze, (uint8_t)i);
            reachable++;
            shops += maze_cell(dungeon.maze, (uint8_t)i).ring == RING_SHOP;
            chests += map_chest(&clean.map, i);
            enemies += here.count;
            if (i % 8) continue; /* a sample, for time */
            game = clean;
            enter(d, i);
            step(0);
            walk_all();
            for (int k = 0; k < here.count; k++) {
                finds_enter(&game); /* as if he came in anew */
                game.map.maze_kills[d] = FIND_ODDS - 1;
                slay(here.at[k].x, here.at[k].y);
                check(lies(d, FIND_MAP) != lies(d, FIND_COMPASS), d, "the 200th drops nothing, or both");
                check(can_take(&game.map.dropped[d][lies(d, FIND_MAP) ? 0 : 1]), d, "it fell out of reach");
                drops++;
            }
        }
        game = clean;

        for (int item = FIND_MAP; item <= FIND_COMPASS; item++) {
            const bool map = item == FIND_MAP;
            int kills = 0;
            if (map) own(d, FIND_COMPASS, true); /* so that it is this one that drops */
            finds_enter(&game); /* as if he came in anew */
            while (!lies(d, item) && kills < 250) slay(0x40, 0xA8), kills++;
            check(lies(d, item), d, "it never drops");
            const Dropped drop = game.map.dropped[d][item - 1];
            game.x = 0xA0, game.y = 0xA8; /* out of reach of it */
            static Game kept;
            kept = game;
            int stays = drop.age;
            for (; lies(d, item) && stays < 1000; stays++) step(0);
            check(stays >= FIND_STAYS - 1 && stays <= FIND_STAYS + 1, d, "it does not lie there for 15 seconds");
            game.map.maze_kills[d] = FIND_ODDS - 1;
            slay(0x40, 0xA8);
            check(!lies(d, item), d, "one that vanished drops again in the same room");
            enter(d, maze_neighbor(drop.cell, SIDE_LEFT));
            check(!lies(d, item), d, "it lies there though he left");
            game.map.maze_kills[d] = FIND_ODDS - 1;
            slay(0x40, 0xA8);
            check(lies(d, item) && map_find(&game.map, game.map.cell) != FIND_NONE, d, "one left behind doesn't drop again elsewhere");
            enter(d, drop.cell);
            check(!lies(d, item), d, "it lies there though he left");
            game = kept;
            if (map) own(d, FIND_COMPASS, false);
            save(d, map ? "map-room" : "compass-room", false);
            game.x = drop.x, game.y = drop.y;
            for (int i = 0; i < 300 && game.found != item; i++) step(0);
            check(game.found == item && !lies(d, item), d, map ? "the Map was not taken" : "the Compass was not taken");
            save(d, map ? "map-found" : "compass-found", false);
            const int x = game.x, y = game.y;
            for (int i = 0; i < 99; i++) step(BTN_LEFT);
            check(game.x == x && game.y == y && game.found, d, "he moved while holding an item up");
            step(0);
            if (!map) check(!game.found, d, "he never puts the item away");
            save(d, map ? "map-full" : "compass-full", true);
        }
        check(count_seen(SEEN_VISITED) + count_seen(SEEN_ON_MAP) == reachable, d, "the Map shows the wrong cells");
        check(count_marks(MARK_SHOP) == shops && count_marks(MARK_EXIT) == 1 && count_marks(MARK_ITEM) == chests, d, "the Compass marks the wrong cells");
        for (int i = 0; i < 210; i++) slay(0x40, 0xA8);
        check(!lies(d, FIND_MAP) && !lies(d, FIND_COMPASS), d, "it drops again after he has it");

        const uint16_t maps = game.map.dungeon_maps;
        game.map.dungeon_maps = 0;
        check(count_seen(SEEN_ON_MAP) == 0 && count_marks(MARK_ITEM) == chests, d, "the Compass alone shows cells");
        game.map.dropped[d][0] = (Dropped){ .lies = true, .cell = dungeon.start, .x = 0x78, .y = 0x98 };
        check(map_mark(&game.map, (MapSquare){ ROOM_MAZE, dungeon.start }) == MARK_ITEM, d, "the Compass does not mark a dropped Map");
        game.map.dropped[d][0].lies = false;
        game.map.dungeon_maps = maps;
        const int tiles = count_tiles();
        check(tiles <= 256, d, "the full-screen map needs too many tiles");
        printf("dungeon %d: %d cells, %d shops, %d chests, %d enemies (%d.%d a cell); %d drops in reach; %d tiles\n", d + 1, reachable, shops, chests,
               enemies, enemies / reachable, enemies * 10 / reachable % 10, drops, tiles);
    }
    check(game.map.dungeon_maps == 0x3FF && game.map.compasses == 0x3FF, 0, "not every item is kept");

    check_seen_marks();

    /* The Fire Magic shows the way out, and nothing else, with neither Map nor Compass. */
    static Color before[VIEW_H][VIEW_W];
    game_start(&game, &rom);
    game_step(&game, &rom, 0);
    item_take(&game, ITEM_FIRE_MAGIC);
    item_use(&game, &rom, 0);
    check(!game.map.exits_shown, 0, "the Fire Magic works outside a dungeon");
    enter(0, 0xF8);
    check(!exit_glow(&game, 0), 0, "a wasted Fire Magic glows");
    render_minimap(&game, before);
    save(0, "fire-before-room", false);
    save(0, "fire-before-full", true);
    render_minimap(&game, before);
    item_take(&game, ITEM_FIRE_MAGIC);
    item_use(&game, &rom, 0);
    render_minimap(&game, view);
    check(memcmp(before, view, sizeof view) != 0, 0, "the minimap does not show the way out");
    check(count_seen(SEEN_ON_MAP) == 1 && map_seen(&game.map, ROOM_MAZE, maze_out(game.map.maze)) == SEEN_ON_MAP, 0, "the Fire Magic shows the wrong cells");
    check(count_marks(MARK_EXIT) == 1 && count_marks(MARK_SHOP) == 0 && count_marks(MARK_ITEM) == 0, 0, "the Fire Magic marks the wrong cells");
    check(exit_glow(&game, 0) && exit_glow(&game, 0) != exit_glow(&game, 16), 0, "the way out does not glow");
    save(0, "fire-room", false);
    save(0, "fire-full", true);
    enter(1, 0xF8);
    check(!map_exit_shown(&game.map) && count_seen(SEEN_ON_MAP) == 0, 1, "the Fire Magic works in another dungeon");
    game_enter(&game, &rom, (Warp){ .mode = MODE_WIDE, .room = 0x00, .spawn = 0x16, .screen = 1 });
    enter(0, 0xF8);
    check(!exit_glow(&game, 0) && count_seen(SEEN_ON_MAP) == 1 && count_marks(MARK_EXIT) == 1, 0, "the way out is forgotten, or glows on");
    save(0, "fire-later-full", true);
    change_set(&game, CHANGE_FIRE_MAGIC, false);
    check(count_seen(SEEN_ON_MAP) == 0 && count_marks(MARK_EXIT) == 0, 0, "the way out shows though switched off");

    /* The Orange Crystal: each cell's arrow leads through an open doorway to one that is a step nearer. */
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        static int steps[MAZE_CELLS];
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, d, true);
        for (int i = 0; i < MAZE_CELLS; i++) steps[i] = i == maze_out(dungeon.maze) ? 0 : MAZE_CELLS;
        for (bool changed = true; changed;) {
            changed = false;
            for (int i = 0; i < MAZE_CELLS; i++)
                for (int side = 0; side < SIDES; side++) {
                    const int next = maze_neighbor((uint8_t)i, side);
                    if (maze_cell(dungeon.maze, (uint8_t)i).open[side] && steps[next] + 1 < steps[i]) steps[i] = steps[next] + 1, changed = true;
                }
        }
        for (int i = 0; i < MAZE_CELLS; i++) {
            const int side = maze_way(dungeon.maze, (uint8_t)i);
            if (steps[i] == 0 || steps[i] == MAZE_CELLS) check(side < 0, d, "a way where there is none");
            else check(side >= 0 && maze_cell(dungeon.maze, (uint8_t)i).open[side] && steps[maze_neighbor((uint8_t)i, side)] == steps[i] - 1, d, "not the shortest way");
        }
        printf("dungeon %d: %d rooms from the start to the way out\n", d + 1, steps[dungeon.start]);
        check(steps[dungeon.start] < MAZE_CELLS, d, "no way out");
    }
    game_start(&game, &rom);
    game_step(&game, &rom, 0);
    enter(0, 0xE1);
    render_minimap(&game, before);
    item_take(&game, ITEM_ORANGE_CRYSTAL);
    item_use(&game, &rom, 0);
    game.clock = 0;
    memcpy(view, before, sizeof view);
    render_minimap(&game, view);
    check(memcmp(before, view, sizeof view) != 0, 0, "the minimap shows no arrow");
    render_dungeonmap(&game, 0, before);
    render_secondmap(&game, 0, view);
    check(memcmp(before, view, sizeof view) != 0, 0, "the second screen shows no arrow");
    write("orange-second", 0);
    enter(0, 0xF7);
    check(game.inv.orange_crystal && game.map.way_out == maze_way(game.map.maze, 0xF7), 0, "the arrow does not follow him");
    check(game.room.palette[3] != 0x10, 0, "the floor still changes color");
    game_enter(&game, &rom, (Warp){ .mode = MODE_WIDE, .room = 0x00, .spawn = 0x16, .screen = 1 });
    check(!game.inv.orange_crystal, 0, "the Orange Crystal works on after he leaves");
    change_set(&game, CHANGE_ORANGE_CRYSTAL, false);
    game.inv.orange_crystal = true;
    enter(0, 0xF7);
    check(game.room.palette[3] == 0x10, 0, "switched off, the floor does not change color");

    /* Switched off, nothing counts or drops. */
    game_start(&game, &rom);
    change_set(&game, CHANGE_MAP_ITEMS, false);
    enter(0, 0x08);
    game.map.maze_kills[0] = FIND_ODDS - 1;
    slay(0x40, 0xA8);
    check(!lies(0, FIND_MAP) && !lies(0, FIND_COMPASS), 0, "it drops though switched off");
    printf("%d problems\n", bad);
    return bad != 0;
}
