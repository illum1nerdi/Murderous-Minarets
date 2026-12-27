/* Checks the coins: what enemies are good for; that a beaten boss's shower has five to ten
 * coins of 10, 25 or 50; that every dead end of the dungeons has a chest that a sword
 * breaks for good, with five to fifteen coins of one value from 5 up; and that all these
 * coins come down where the prince can walk.
 *
 * usage: coins_check ROM [FOLDER], where pictures go as raw NES color numbers */
#include "game/chests.h"
#include "game/coins.h"
#include "game/game.h"
#include "game/links.h"
#include "game/render.h"
#include "game/status.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static const char *folder;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    if (problems++ < 40) printf("FAIL %s (room %02X)\n", what, g.room.id);
}

static void shoot(const char *name, int number) {
    static uint8_t view[VIEW_H][VIEW_W];
    char path[600];
    if (!folder) return;
    snprintf(path, sizeof path, "%s/%s%d.raw", folder, name, number);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    render_game(&g, &rom, view);
    render_status(&g, view);
    fwrite(view, 1, sizeof view, f);
    fclose(f);
}

/* Every place he gets to by walking, a step at a time. */
static bool reached[256][256];
static void walk_all(void) {
    static struct { uint8_t x, y; } open[256 * 256];
    static const uint8_t ways[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT };
    static Game before;
    int count = 0;
    memset(reached, 0, sizeof reached);
    before = g;
    for (int i = 0; i < ENEMY_MAX; i++) before.enemy[i].built = false;
    before.bell_scene = 0;
    open[count].x = g.x, open[count++].y = g.y;
    reached[g.y][g.x] = true;
    while (count) {
        const uint8_t x = open[--count].x, y = open[count].y;
        for (int i = 0; i < 4; i++) {
            g = before;
            g.x = x, g.y = y;
            g.last_v = g.last_h = 0;
            game_step(&g, &rom, ways[i]);
            if (g.leaving != LEAVE_NO || reached[g.y][g.x]) continue;
            reached[g.y][g.x] = true;
            open[count].x = g.x, open[count++].y = g.y;
        }
    }
    g = before;
}

static bool can_take(const Coin *c) {
    for (int dy = -7; dy <= 7; dy++)
        for (int dx = -7; dx <= 7; dx++) {
            const int x = c->x + dx, y = c->y + dy;
            if (x >= 0 && x < 256 && y >= 0 && y < 256 && reached[y][x]) return true;
        }
    return false;
}

/* Nothing hurts him or pushes him about, and he can't pick anything up. */
static void hold(uint8_t x, uint8_t y) {
    g.x = x, g.y = y, g.hurt = 1;
    game_step(&g, &rom, 0);
    g.x = x, g.y = y, g.hp = g.hp_max;
}

static void pick_up_all(void) {
    for (int i = 0; i < SHOWER_MOST; i++) {
        const Coin *c = &g.coin[i];
        if (!c->value) continue;
        check(can_take(c), "a coin he can reach");
        check(g.leaving == LEAVE_NO, "time to pick them up");
        g.x = c->x, g.y = c->y;
        g.hp = g.hp_max;
        game_step(&g, &rom, 0);
    }
}

static int chests, chest_coins[COIN_VALUES], chests_of[COIN_VALUES], count_of[SHOWER_MOST + 1];

static void check_chest(int dungeon, int cell) {
    static const struct { uint8_t x, y; } from[SIDES] = { [SIDE_UP] = { 0x78, 0x87 }, [SIDE_RIGHT] = { 0xC0, 0x94 }, [SIDE_DOWN] = { 0x78, 0xA8 }, [SIDE_LEFT] = { 0x30, 0x94 } };
    const MazeCell here = maze_cell(g.map.seed, (uint8_t)cell);
    int side = 0;
    while (!here.open[side]) side++;
    const Warp warp = { .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)dungeon, .cell = (uint8_t)cell, .x = from[side].x, .y = from[side].y };
    game_enter(&g, &rom, warp);
    for (int i = 0; i < 3; i++) hold(warp.x, warp.y);
    g.hurt = 0;
    walk_all();
    const bool shown = chests == 0 || chests == 1 || chests == 60 || chests == 120;
    if (shown) g.new_art = chests != 1, shoot("chest", chests), g.new_art = false;
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].built = false;
    g.coins = 0;
    g.hurt = 0;
    int steps = 0;
    for (; chest_here(&g) && steps < 400; steps++) {
        const uint8_t way = side == SIDE_LEFT ? BTN_RIGHT : side == SIDE_RIGHT ? BTN_LEFT : side == SIDE_UP ? BTN_DOWN : BTN_UP;
        game_step(&g, &rom, way | (steps & 8 ? BTN_A : 0));
    }
    check(!chest_here(&g), "a sword breaks the chest");
    int count = 0, sum = 0, value = 0;
    for (int i = 0; i < SHOWER_MOST; i++) {
        if (!g.coin[i].value) continue;
        count++;
        sum += g.coin[i].value;
        check(!value || value == g.coin[i].value, "all of one value");
        value = g.coin[i].value;
    }
    check(count >= 5 && count <= 15 && value >= 5, "five to fifteen coins, but no ones");
    const uint8_t x = g.x, y = g.y;
    for (int i = 0; i < 60; i++) {
        hold(x, y);
        if (shown && i == 12) g.new_art = chests != 1, shoot("burst", chests), g.new_art = false;
    }
    if (shown) g.new_art = chests != 1, shoot("spread", chests), g.new_art = false;
    g.hurt = 0;
    pick_up_all();
    check(g.coins == (sum < 999 ? sum : 999) && !coins_lie_about(&g), "he gets what the chest held");
    game_enter(&g, &rom, warp);
    check(!chest_here(&g), "a broken chest stays gone");
    chests++;
    chests_of[coin_index(value)]++;
    chest_coins[coin_index(value)] += count;
    count_of[count]++;
}

static void check_chests(void) {
    game_start(&g, &rom);
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, d);
        game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = dungeon.start, .x = 0x78, .y = 0xA0, .face_out = true });
        const int before = chests;
        for (int cell = 0; cell < MAZE_CELLS; cell++) if (map_chest(&g.map, cell)) check_chest(d, cell);
        printf("dungeon %d: %d chests\n", d + 1, chests - before);
    }
    printf("%d chests; of 5: %d, of 10: %d, of 25: %d, of 50: %d; with 5 to 15 coins:", chests, chests_of[1], chests_of[2], chests_of[3], chests_of[4]);
    for (int i = 5; i <= 15; i++) printf(" %d", count_of[i]);
    puts("");
}

static void check_boss(int room) {
    enum { RUNS = 60 };
    static Game start;
    game_start(&g, &rom);
    Warp warp = { 0 };
    if (room < ROOM_LAST_BOSSES) { /* from the ledge below */
        game_enter(&g, &rom, (Warp){ .mode = MODE_TALL, .room = (uint8_t)(room - 7) });
        g.screen = 3;
        check(link_fall(&g, &warp), "the way in");
    } else {
        for (int link = 0; warp.room != room; link++) warp = link_record(&rom, link);
    }
    game_enter(&g, &rom, warp);
    for (int i = 0; i < 3; i++) game_step(&g, &rom, 0);
    start = g;
    walk_all();
    int fewest = 99, most = 0, of[COIN_VALUES] = { 0 };
    for (int run = 0; run < RUNS; run++) {
        g = start;
        const uint8_t x = g.x, y = g.y;
        for (int i = 0; i < 30 + run * 7; i++) hold(x, y);
        g.enemy[0].hp = 0;
        for (int i = 0; i < BOSS_PARTS; i++) if (g.enemy[i].body == 0) g.enemy[i].slain = true;
        int steps = 0;
        while (!coins_lie_about(&g) && steps++ < 1000) hold(x, y);
        check(steps < 1000, "a shower of coins");
        int count = 0, sum = 0;
        for (int i = 0; i < SHOWER_MOST; i++) {
            if (!g.coin[i].value) continue;
            count++;
            sum += g.coin[i].value;
            of[coin_index(g.coin[i].value)]++;
        }
        if (count < fewest) fewest = count;
        if (count > most) most = count;
        for (int i = 0; i < 60; i++) {
            hold(x, y);
            if (run == 0 && i == 14) shoot("shower", room);
        }
        if (run == 0) shoot("lying", room);
        if (run == 1) g.new_art = true, shoot("new", room), g.new_art = false;
        g.hurt = 0;
        g.coins = 0;
        pick_up_all();
        check(g.coins == sum && !coins_lie_about(&g), "he gets what they are worth");
        if (room >= ROOM_LAST_BOSSES) {
            game_step(&g, &rom, 0);
            game_step(&g, &rom, 0);
            check(g.leaving != LEAVE_NO || g.ending, "then the way leads on");
        }
    }
    check(fewest == 5 && most == 10, "five to ten coins");
    check(!of[0] && !of[1] && of[2] && of[3] && of[4], "of the three high values");
    printf("room %02X: %d to %d coins; %d of 10, %d of 25, %d of 50\n", room, fewest, most, of[2], of[3], of[4]);
}

static void check_enemies(void) {
    static const struct { uint8_t type; uint8_t low, high; } kinds[] = { { 0x03, 1, 5 }, { 0x21, 5, 10 }, { 0x12, 10, 25 }, { 0x00, 25, 50 } };
    game_start(&g, &rom);
    for (int i = 0; i < 4; i++) {
        g.enemy[0] = (Enemy){ .type = kinds[i].type, .twin = -1, .body = -1 };
        check(coin_of_enemy(&g, &rom, 0, false) == kinds[i].low && coin_of_enemy(&g, &rom, 0, true) == kinds[i].high, "what an enemy is worth");
    }
    g.enemy[3] = (Enemy){ .type = 0x1C, .twin = -1, .body = 0 };
    check(coin_of_enemy(&g, &rom, 3, true) == 5, "the other parts of a large one");
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: coins_check ROM [FOLDER]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    folder = argc > 2 ? argv[2] : NULL;
    check_enemies();
    check_chests();
    for (int room = 0x0F; room <= 0x15; room++) check_boss(room);
    for (int room = ROOM_LAST_BOSSES; room <= ROOM_LAST; room++) check_boss(room);
    printf("%d problems\n", problems);
    return problems != 0;
}
