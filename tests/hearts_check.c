/* The hearts that raise his most health, but for the bosses': walks the prince everywhere he can go in the
 * castle, the towers and the last cell of each dungeon, with the hearts moved and where the original has them,
 * and counts those he can take.
 *
 * usage: hearts_check ROM */
#include "game/game.h"
#include "game/world.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STRIDE = 10, SPOT = 4, DOWN = ROOM_SCREENS * SCREEN_ROWS * 8 / SPOT, ACROSS = ROOM_WIDTH / SPOT, WARPS_MAX = 256, HEARTS = 13 };

/* A Game without its room, which stays loaded. */
enum { AFTER = offsetof(Game, room) + sizeof(Room), STATE = sizeof(Game) - AFTER };
typedef struct { uint8_t bytes[STATE]; } State;

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static bool stood[ROOM_COUNT][DOWN][ACROSS];
static Warp warps[WARPS_MAX];
static State queue[DOWN * ACROSS];
static int warp_count, problems;
static bool moved;
static uint64_t taken; /* bits as in Game.hearts_taken */

static void check(bool ok, const char *what, int where) {
    if (ok) return;
    printf("FAIL %s (%02X, hearts %s)\n", what, where, moved ? "moved" : "as in the original");
    problems++;
}

static void begin(void) {
    memset(&g, 0, sizeof g);
    change_defaults(&g);
    change_set(&g, CHANGE_MOVED_HEARTS, moved);
    game_start(&g, &rom);
}

static void add_warp(Warp warp) {
    for (int i = 0; i < warp_count; i++)
        if (memcmp(&warps[i], &warp, sizeof warp) == 0) return;
    if (warp_count == WARPS_MAX) abort();
    warps[warp_count++] = warp;
}

static State save(void) {
    State state;
    memcpy(state.bytes, (uint8_t *)&g + AFTER, STATE);
    return state;
}

static void restore(const State *state) { memcpy((uint8_t *)&g + AFTER, state->bytes, STATE); }

static bool new_spot(void) {
    const bool tall = g.room.mode == MODE_TALL;
    const int x = g.x + (tall ? 0 : g.screen * 256 + g.scroll);
    const int y = tall ? (g.screen + 1) * SCREEN_ROWS * 8 + 239 - g.y - g.scroll : g.y;
    bool *spot = &stood[g.room.id][y / SPOT % DOWN][x / SPOT % ACROSS];
    const bool first = !*spot;
    *spot = true;
    return first;
}

/* A step with nothing else about. */
static void step(uint8_t buttons) {
    for (int i = 0; i < ENEMY_MAX; i++) if (g.enemy[i].type != KIND_HEART) g.enemy[i].built = false;
    const int before = g.hp_max;
    game_step(&g, &rom, buttons);
    if (moved && g.room.id == ROOM_MAZE) check(dungeon_done(&g, g.map.dungeon) == (g.hearts_taken != 0), "done once he has its heart", g.map.dungeon + 1);
    if (g.hp_max == before) return;
    check(g.hp_max == before + (g.room.id == ROOM_MAZE ? 20 : 10) && g.hearts_taken, "ten more, or twenty in a dungeon", g.room.id);
    taken |= g.hearts_taken;
    g.found = g.found_item = g.found_clock = 0;
}

static void explore(Warp warp) {
    static const uint8_t held[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_UP | BTN_RIGHT, BTN_DOWN | BTN_LEFT, BTN_DOWN | BTN_RIGHT };
    int head = 0, tail = 0;
    begin();
    game_enter(&g, &rom, warp);
    step(0);
    if (new_spot()) queue[tail++] = save();
    while (head < tail) {
        const State from = queue[head++];
        for (size_t way = 0; way < sizeof held; way++) {
            restore(&from);
            for (int i = 0; i < STRIDE && g.leaving == LEAVE_NO; i++) step(held[way]);
            if (g.leaving != LEAVE_NO) {
                if (g.leaving != LEAVE_PLUNGE && warp.room != ROOM_MAZE && g.warp.room != ROOM_MAZE) add_warp(g.warp);
            } else if (new_spot()) {
                queue[tail++] = save();
            }
        }
    }
}

static int count(uint64_t bits) {
    int n = 0;
    for (; bits; bits &= bits - 1) n++;
    return n;
}

static bool heart_here(void) { return g.enemy[HEART_SLOT].type == KIND_HEART && g.enemy[HEART_SLOT].built; }

static Warp last_cell(int d) {
    Dungeon dungeon;
    dungeon_load(&dungeon, &rom, d, true);
    return (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = maze_out(dungeon.maze) };
}

/* From each of its doors. He may be in a wall for a moment where he walks out of a doorway, so there is no other way in. */
static void explore_dungeon(int d) {
    static const uint8_t x[SIDES] = { 0x78, 0xC0, 0x78, 0x30 }, y[SIDES] = { 0x87, 0x98, 0xA8, 0x98 };
    Warp in = last_cell(d);
    Dungeon dungeon;
    dungeon_load(&dungeon, &rom, d, true);
    const MazeCell cell = maze_cell(dungeon.maze, in.cell);
    for (int side = 0; side < SIDES; side++) {
        if (!cell.open[side]) continue;
        const uint64_t before = taken;
        taken = 0;
        memset(stood[ROOM_MAZE], 0, sizeof stood[ROOM_MAZE]);
        in.x = x[side], in.y = y[side];
        begin();
        game_enter(&g, &rom, in);
        for (int i = 0; i < 2; i++) step(0);
        check(!taken, "no heart right where he comes in", d + 1);
        explore(in);
        check(count(taken) == moved, "a heart he can walk to from each door", d + 1);
        taken |= before;
    }
}

static void start_over(void) {
    g.hp = 0;
    for (int n = 0; n < 1000 && !(g.hp && g.room.id == ROOM_START && g.leaving == LEAVE_NO); n++) game_step(&g, &rom, 0);
}

/* One that was taken, here or in its old place, stays away. */
static void check_gone(Warp in) {
    begin();
    game_enter(&g, &rom, in);
    check(heart_here() == moved, "a heart in its new place", in.room);
    if (!moved) return;
    const int bit = heart_bit(&g);
    g.hearts_taken = (uint64_t)1 << bit;
    game_enter(&g, &rom, in);
    check(!heart_here(), "not once it was taken", in.room);
    start_over();
    game_enter(&g, &rom, in);
    check(!heart_here(), "nor after dying", in.room);
    g.hearts_taken = ~((uint64_t)1 << bit);
    game_enter(&g, &rom, in);
    check(heart_here(), "no other heart's bit takes it away", in.room);
}

/* All twenty of them make 400, or the original's limit with the switch. */
static void check_sum(void) {
    for (int big = 0; big < 2; big++) {
        begin();
        change_set(&g, CHANGE_BIG_HEARTS, big);
        for (int i = 0; i < 20; i++) {
            if (i < DUNGEON_COUNT) game_enter(&g, &rom, last_cell(i));
            else game_enter(&g, &rom, (Warp){ .mode = MODE_WIDE, .room = ROOM_START });
            enemies_clear(&g);
            g.enemy[HEART_SLOT] = (Enemy){ .built = true, .twin = -1, .body = -1, .type = KIND_HEART, .view_x = g.x, .view_y = g.y };
            g.found = g.found_clock = 0;
            enemies_touch(&g);
            check(g.hp_max == (big ? i < DUNGEON_COUNT ? 120 + i * 20 : 210 + i * 10 : i < 19 ? 110 + i * 10 : 299), "what each is worth", i);
        }
    }
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: hearts_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    uint64_t all[2];
    for (int way = 0; way < 2; way++) {
        moved = way;
        taken = 0;
        warp_count = 0;
        memset(stood, 0, sizeof stood);
        add_warp((Warp){ .mode = MODE_WIDE, .room = ROOM_START });
        for (int i = 0; i < warp_count; i++) explore(warps[i]);
        check(count(taken) == (moved ? 3 : HEARTS), "hearts in the castle and the towers", count(taken));
        for (int d = 0; d < DUNGEON_COUNT; d++) explore_dungeon(d);
        all[way] = taken;
        check(count(taken) == HEARTS, "hearts in all", count(taken));
        for (int d = 0; d < DUNGEON_COUNT; d++) check_gone(last_cell(d));
        check_gone((Warp){ .mode = MODE_WIDE, .room = LATE_HEART_ROOM });
    }
    moved = true;
    check_sum();
    check(all[0] == all[1], "each keeps the bit of its old place", 0);
    printf("%d problems\n", problems);
    return problems > 0;
}
