/* Coming into a dungeon room: through every door of every room that can be reached, at several
 * places in the doorway, standing still and walking on. No monster may hit him before he has had a
 * moment to look around. Also the ways in that are no doors.
 *
 * usage: arrival_check ROM [STEPS] */
#include "game/game.h"
#include "game/world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A hit within so many steps of his arrival is no fault of his: three quarters of a second. */
enum { FAIR = 45, LONG = 400, X = 0x78, CHAIN = 0x1C, SEEDS = 3 };
enum { BY_SIDE = 4, FALLING = BY_SIDE, FROM_SHOP, BY_SCROLL, WAYS };
static const char *const way_name[WAYS] = { [SIDE_UP] = "north door", [SIDE_RIGHT] = "east door", [SIDE_DOWN] = "south door", [SIDE_LEFT] = "west door",
                                            [FALLING] = "falling in", [FROM_SHOP] = "from a shop", [BY_SCROLL] = "by a scroll" };
static const uint8_t ahead[BY_SIDE] = { [SIDE_UP] = BTN_DOWN, [SIDE_RIGHT] = BTN_LEFT, [SIDE_DOWN] = BTN_UP, [SIDE_LEFT] = BTN_RIGHT };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static int problems, fair = FAIR;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

typedef struct { bool clear, asleep, planned; } Setting;
typedef struct { int walks, hit, still, first; uint8_t dungeon, cell, kind; } Tally;

static void begin(Setting set, uint32_t seed) {
    memset(&g, 0, sizeof g);
    g.seed = seed;
    game_start(&g, &rom);
    change_defaults(&g);
    change_set(&g, CHANGE_CLEAR_DOORS, set.clear);
    change_set(&g, CHANGE_ASLEEP, set.asleep);
    change_set(&g, CHANGE_NEW_DUNGEONS, set.planned);
}

static Warp into(int dungeon, int cell, int x, int y) {
    return (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)dungeon, .cell = (uint8_t)cell, .x = (uint8_t)x, .y = (uint8_t)y, .face_out = true };
}

/* He has just arrived. Holds the button, and notes when he is first hit. */
static void stay(Tally *t, int dungeon, int cell, uint8_t button) {
    t->walks++;
    for (int i = 1; i <= fair && g.room.id == ROOM_MAZE && g.map.cell == cell && g.leaving == LEAVE_NO; i++) {
        game_step(&g, &rom, button);
        if (!g.hurt) continue;
        t->hit++;
        t->still += !button;
        if (!t->first || i < t->first) {
            t->first = i;
            t->dungeon = (uint8_t)dungeon;
            t->cell = (uint8_t)cell;
            t->kind = g.enemy[0].type;
        }
        return;
    }
}

static bool walk_in(Setting set, int dungeon, int cell, int side, int place, uint32_t seed) {
    const bool upright = side == SIDE_UP || side == SIDE_DOWN;
    const int from = maze_neighbor((uint8_t)cell, side);
    begin(set, seed);
    game_enter(&g, &rom, upright ? into(dungeon, from, place, side == SIDE_UP ? 0xA0 : 0x90) : into(dungeon, from, side == SIDE_RIGHT ? 0x40 : 0xB8, place));
    for (int i = 0; i < LONG && g.map.cell == from; i++) {
        enemies_clear(&g);
        game_step(&g, &rom, ahead[side]);
    }
    return g.map.cell == cell && g.room.id == ROOM_MAZE;
}

static void measure(Setting set, Tally tally[WAYS]) {
    memset(tally, 0, sizeof(Tally[WAYS]));
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        uint8_t reach[MAZE_CELLS / 8];
        dungeon_load(&dungeon, &rom, d, set.planned);
        maze_reach(dungeon.maze, dungeon.start, reach);
        for (int cell = 0; cell < MAZE_CELLS; cell++) {
            if (!(reach[cell / 8] >> cell % 8 & 1)) continue;
            const MazeCell here = maze_cell(dungeon.maze, (uint8_t)cell);
            for (uint32_t s = 1; s <= SEEDS; s++) {
                const uint32_t seed = (uint32_t)(d * 256 + cell) * SEEDS + s;
                for (int side = 0; side < BY_SIDE; side++) {
                    if (!here.open[side]) continue;
                    const bool upright = side == SIDE_UP || side == SIDE_DOWN;
                    for (int place = upright ? 0x68 : 0x90; place <= (upright ? 0x88 : 0x9C); place += upright ? 8 : 4)
                        for (int go = 0; go < 2; go++)
                            if (walk_in(set, d, cell, side, place, seed)) stay(&tally[side], d, cell, go ? ahead[side] : 0);
                }
                static const uint8_t ways[3] = { 0, BTN_DOWN, BTN_UP };
                for (int way = FALLING; way < WAYS; way++) {
                    if (way == FALLING && cell != dungeon.start) continue;
                    if (way == FROM_SHOP && here.ring != RING_SHOP) continue;
                    for (int go = 0; go < 3; go++) {
                        begin(set, seed);
                        if (way == BY_SCROLL) change_set(&g, CHANGE_CHEST_SCROLL, false); /* which then goes to any room */
                        game_enter(&g, &rom, into(d, cell, X, way == FALLING ? 0xA0 : 0x87));
                        stay(&tally[way], d, cell, ways[go]);
                    }
                }
            }
        }
    }
}

static int report(const char *name, const Tally tally[WAYS]) {
    int hit = 0;
    printf("%s\n", name);
    for (int way = 0; way < WAYS; way++) {
        const Tally *t = &tally[way];
        printf("  %-12s %6d arrivals, hit at once in %5d (%d standing still)", way_name[way], t->walks, t->hit, t->still);
        if (t->hit) printf(", soonest after %d steps: dungeon %d cell %02X kind %02X", t->first, t->dungeon + 1, t->cell, t->kind);
        puts("");
        hit += t->hit;
        check(t->walks > 0, "nobody came in this way");
    }
    return hit;
}

/* While they sleep they stay where they are, throw nothing and can be struck. */
static void sleeping(void) {
    int rooms = 0;
    for (int cell = 0; cell < MAZE_CELLS; cell++) {
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, 9, true);
        begin((Setting){ true, true, true }, (uint32_t)cell + 1);
        game_enter(&g, &rom, into(9, cell, X, 0xA0));
        if (!g.enemy[0].built) continue;
        game_step(&g, &rom, 0);
        rooms++;
        Enemy before[ENEMY_MAX];
        memcpy(before, g.enemy, sizeof before);
        for (int i = 1; i <= 30; i++) {
            if (i == 10) { /* right on one of them */
                g.x = (uint8_t)g.enemy[0].view_x;
                g.y = (uint8_t)(g.enemy[0].view_y + g.enemy[0].height);
            }
            game_step(&g, &rom, 0);
            check(!g.hurt, "a sleeping monster hurts him");
            check(!g.shot.straight && !g.shot.lobbed, "a sleeping monster throws");
            for (int k = 0; k < ENEMY_MAX; k++) check(g.enemy[k].x == before[k].x && g.enemy[k].y == before[k].y, "a sleeping monster moves");
        }
        check(!enemies_asleep(&g), "they sleep too long");
        game_enter(&g, &rom, into(9, cell, X, 0xA0));
        game_step(&g, &rom, 0);
        g.sword = (Sword){ .active = true, .x = g.enemy[0].view_x, .y = (uint8_t)(g.enemy[0].view_y + g.enemy[0].height) };
        if (g.enemy[0].height > 16) continue; /* over the sword */
        enemies_struck(&g, &rom);
        check(g.enemy[0].stun || g.enemy[0].slain, "a sleeping monster can't be struck");
    }
    printf("asleep: looked at %d rooms\n", rooms);
    check(rooms > 0, "no monsters to look at");
}

/* Nobody is put into a wall, or onto another. */
static void places(void) {
    int moved = 0, rooms = 0;
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, d, true);
        static const uint8_t at[7][2] = { { 0x30, 0x90 }, { 0xC0, 0x9C }, { X, 0x87 }, { X, 0xA8 }, { 0x68, 0x87 }, { 0x88, 0xA8 }, { X, 0xA0 } };
        for (int cell = 0; cell < MAZE_CELLS; cell++) for (int from = 0; from < 7; from++) {
            if (!maze_has(dungeon.maze, (uint8_t)cell)) continue;
            begin((Setting){ true, true, true }, 1);
            change_set(&g, CHANGE_DEPTH, false);
            game_enter(&g, &rom, into(d, cell, at[from][0], at[from][1]));
            if (!g.enemy[0].built || g.enemy[0].type == CHAIN) continue;
            rooms++;
            const MazeEnemies all = maze_enemies(&rom, dungeon.maze, (uint8_t)cell);
            for (int i = 0; i < all.count; i++) {
                const Enemy *e = &g.enemy[i];
                if (e->twin >= 0) check(g.enemy[e->twin].x == e->x && g.enemy[e->twin].y == e->y - 16, "its halves are apart");
                if (e->x == all.at[i].x) continue;
                moved++;
                for (int corner = 0; corner < 4; corner++) {
                    const Cell c = game_cell(&g, e->x + (corner >= 2 ? 12 : 4), e->y + 8 + (corner & 1) * 8);
                    check(g.room.terrain[g.room.tile[c.row][c.col]] == TERRAIN_FLOOR, "a monster was put off the floor");
                }
                for (int k = 0; k < all.count; k++) {
                    const int dx = e->x - g.enemy[k].x, dy = e->y - g.enemy[k].y;
                    check(k == i || dx >= 16 || dx <= -16 || dy >= 16 || dy <= -16, "two monsters in one place");
                }
            }
        }
    }
    printf("places: %d arrivals, %d monsters moved\n", rooms, moved);
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: arrival_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    if (argc > 2) fair = atoi(argv[2]);
    static Tally t[WAYS];
    measure((Setting){ false, false, true }, t);
    check(report("without the changes", t) > 0, "nothing hit him before either, so this proves nothing");
    measure((Setting){ true, false, true }, t);
    report("only kept clear of the door", t);
    measure((Setting){ false, true, true }, t);
    report("only asleep", t);
    measure((Setting){ true, true, true }, t);
    check(!report("with both", t), "he is hit as he comes in");
    measure((Setting){ true, true, false }, t);
    check(!report("with both, in the original's dungeons", t), "he is hit as he comes in");
    sleeping();
    places();
    puts(problems ? "FAIL" : "ok");
    return problems > 0;
}
