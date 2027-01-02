/* Checks the coins: that every enemy slain leaves one or a heart where the prince can get
 * it, the odds of each value, and that hearts come oftener the less health he has left; that a beaten boss's shower has five to ten
 * coins of 10, 25 or 50; that every dead end of the dungeons has a chest that a sword
 * breaks for good, with five to fifteen coins of one value from 5 up, or an item that merchants
 * sell and that may lie in that dungeon; and that all these come down where the prince can walk.
 *
 * usage: coins_check ROM [FOLDER], where pictures go as raw NES color numbers */
#include "game/camera.h"
#include "game/chests.h"
#include "game/coins.h"
#include "game/game.h"
#include "game/links.h"
#include "game/render.h"
#include "game/treasures.h"
#include "game/status.h"
#include "game/world.h"
#include "view.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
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
    static Color view[VIEW_H][VIEW_W];
    char path[600];
    if (!folder) return;
    snprintf(path, sizeof path, "%s/%s%d.raw", folder, name, number);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    render_game(&g, &rom, view);
    render_status(&g, view);
    write_view(view[0], VIEW_H * VIEW_W, f);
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

static int in_air;

/* He keeps to one coin after another as they fly, and gets none before it has come down, but then
 * at once. Leaves the game as it was. */
static void check_air(void) {
    const Game before = g;
    for (int follow = 0; follow < SHOWER_MOST; follow++) {
        g = before;
        g.coins = 0;
        g.enemy[HEART_SLOT].built = false; /* a boss's bell, which would end it all if he flew into it */
        const Coin *c = &g.coin[follow];
        if (!c->value) continue;
        check(c->flight > 0, "it flies at first");
        for (int i = 0; i < 100 && c->value && g.leaving == LEAVE_NO; i++) {
            Coin was[SHOWER_MOST];
            memcpy(was, g.coin, sizeof was);
            g.x = c->x, g.y = c->y, g.hp = g.hp_max, g.hurt = 0, g.hit_safe = 200;
            game_step(&g, &rom, 0);
            for (int k = 0; k < SHOWER_MOST; k++) check(!was[k].flight || g.coin[k].value == was[k].value, "no coin is taken in the air");
            check(was[follow].flight || !c->value, "a coin is taken once it lies there");
        }
        check(!c->value && g.coins > 0, "he gets it in the end");
        in_air++;
    }
    g = before;
}

static void pick_up_all(void) {
    for (int i = 0; i < SHOWER_MOST; i++) {
        const Coin *c = &g.coin[i];
        if (!c->value) continue;
        check(can_take(c), "a coin he can reach");
        check(g.leaving == LEAVE_NO, "time to pick them up");
        g.x = c->x, g.y = c->y;
        g.hp = g.hp_max;
        int lay = 0, lie = 0;
        for (int k = 0; k < SHOWER_MOST; k++) lay += g.coin[k].value != 0;
        g.coins_heard = 0;
        game_step(&g, &rom, 0);
        for (int k = 0; k < SHOWER_MOST; k++) lie += g.coin[k].value != 0;
        check(lay > lie && g.coins_heard == lay - lie, "every coin of a shower is heard");
    }
}

static int chests, chest_coins[COIN_VALUES], chests_of[COIN_VALUES], count_of[SHOWER_MOST + 1];

static int foes(void) {
    int count = 0;
    for (int i = 0; i < ENEMY_MAX; i++) count += i != SHOT_SLOT && (g.enemy[i].built || g.enemy[i].type != KIND_NONE);
    return count;
}

static int items, items_far, all_items[ITEM_COUNT];

static bool is_sold(int item) {
    for (int i = 0; i < SHOP_COUNT * SHOP_STAGES * SHOP_GOODS; i++)
        if (shop_good(&rom, i / 9, i / 3 % 3, i % 3).item == item) return true;
    return false;
}

static const Enemy *item_lying(void) {
    const Enemy *e = &g.enemy[HEART_SLOT];
    return e->built && e->type == KIND_TREASURE ? e : NULL;
}

static void strike_chest(void) {
    const ChestPlace at = chest_place(&g, g.map.cell);
    g.sword = (Sword){ .active = true, .x = at.x + 4, .y = at.y + 4 };
    chest_struck(&g, &rom);
}

static bool floor_at(int x, int y) {
    const Cell at = game_cell(&g, x, y);
    return g.room.terrain[g.room.tile[at.row][at.col]] == TERRAIN_FLOOR;
}

/* It stands on the floor with the wall close behind it, and is as far from the door as the room is deep. */
static void check_place(int door) {
    enum { CLOSE = 16 };
    const ChestPlace at = chest_place(&g, g.map.cell);
    const int left = at.x + CHEST_EDGE, right = at.x + CHEST_SIZE - CHEST_EDGE - 1, foot = at.y + CHEST_SIZE - CHEST_EDGE - 1, top = at.y + CHEST_EDGE;
    check(floor_at(left, foot) && floor_at(right, foot), "a chest stands on the floor");
    check(reached[at.stand.y][at.stand.x], "room to stand before a chest");
    switch (door) {
    case SIDE_UP: check(!floor_at(left, foot + 1) && !floor_at(right, foot + 1), "a chest at the front wall"); break;
    case SIDE_DOWN: check(!floor_at(left, top) && !floor_at(right, top), "a chest at the back wall"); break;
    case SIDE_LEFT: check(right > VIEW_W / 2 && !floor_at(right + CLOSE, foot), "a chest at the right wall"); break;
    default: check(left < VIEW_W / 2 && !floor_at(left - CLOSE, foot), "a chest at the left wall");
    }
    change_set(&g, CHANGE_CHEST_WALL, false);
    const ChestPlace middle = chest_place(&g, g.map.cell);
    check(middle.x + CHEST_SIZE / 2 == VIEW_W / 2 && reached[middle.stand.y][middle.stand.x], "in the middle with chestwall off");
    change_set(&g, CHANGE_CHEST_WALL, true);
}

/* The chest again, with items in some: until this one has held one. */
static void check_chest_item(const Warp warp) {
    change_set(&g, CHANGE_CHEST_ITEMS, true);
    uint8_t *broken = &g.map.chests_broken[warp.dungeon][warp.cell / 8];
    const uint8_t bit = (uint8_t)(1 << warp.cell % 8);
    const uint16_t treasures = g.maze_treasures_taken;
    const Enemy *e = NULL;
    for (int i = 0; i < 100 && !e; i++) {
        *broken &= (uint8_t)~bit;
        game_enter(&g, &rom, warp);
        for (int k = 0; k < 3 + i; k++) hold(warp.x, warp.y);
        strike_chest();
        check((*broken & bit) && !g.sword.active, "the sword breaks it");
        e = item_lying();
        check(!e == coins_lie_about(&g), "coins or an item, never both or nothing");
    }
    check(e != NULL, "an item in one of 100 tries");
    if (!e) return;
    const int item = e->timer, tier = gear_tier(item);
    const bool better = g.map.dungeon >= 4 && (item == ITEM_NORMAL_SWORD || item == ITEM_GLOVES || item == ITEM_NORMAL_GLOVES); /* without the first armor too */
    check(is_sold(item) && (!tier || tier == 1 + better), "an item that may lie here");
    const ChestPlace at = chest_place(&g, warp.cell);
    items_far += e->x != at.x + 4 || e->y != at.y + 4;
    items++;
    all_items[item]++;
    for (int k = 0; k < 20; k++) hold(warp.x, warp.y);
    if (items <= 6) g.new_art = items != 2, shoot("item", items), g.new_art = false;
    check(can_take(&(Coin){ .x = e->x, .y = e->y }), "an item he can reach");
    g.hurt = 0;
    memset(g.inv.carried, ITEM_RED_DRINK, sizeof g.inv.carried);
    g.x = e->x, g.y = e->y;
    game_step(&g, &rom, 0);
    check(item_lying() && g.hands_full, "with full hands it stays there");
    memset(g.inv.carried, 0, sizeof g.inv.carried);
    g.x = e->x, g.y = e->y;
    game_step(&g, &rom, 0);
    check(!item_lying() && (item == ITEM_CURSED_SHIELD ? is_cursed(&g) : carried_count(&g.inv) == 1 && g.inv.carried[0] == item) && g.found_item == item, "he takes it and holds it up");
    if (items <= 6) g.new_art = items != 2, shoot("held", items), g.new_art = false;
    while (g.found_clock) game_step(&g, &rom, 0);
    check(g.maze_treasures_taken == treasures, "it is no treasure of the dungeon");
    g.inv.carried[0] = ITEM_NONE;
    game_enter(&g, &rom, warp);
    check(!item_lying() && !chest_here(&g), "nothing there the next time");
    change_set(&g, CHANGE_CHEST_ITEMS, false);
}

static void check_chest(int dungeon, int cell) {
    static const struct { uint8_t x, y; } from[SIDES] = { [SIDE_UP] = { 0x78, 0x87 }, [SIDE_RIGHT] = { 0xC0, 0x94 }, [SIDE_DOWN] = { 0x78, 0xA8 }, [SIDE_LEFT] = { 0x30, 0x94 } };
    const MazeCell here = maze_cell(g.map.maze, (uint8_t)cell);
    int side = 0;
    while (!here.open[side]) side++;
    const Warp warp = { .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)dungeon, .cell = (uint8_t)cell, .x = from[side].x, .y = from[side].y };
    change_set(&g, CHANGE_CHEST_ITEMS, false);
    change_set(&g, CHANGE_CHEST_PEACE, false);
    game_enter(&g, &rom, warp);
    check(foes() > 0, "the original's enemies are there with chestpeace off");
    change_set(&g, CHANGE_CHEST_PEACE, true);
    change_set(&g, CHANGE_CHESTS, false);
    game_enter(&g, &rom, warp);
    check(foes() > 0, "and with chests off");
    change_set(&g, CHANGE_CHESTS, true);
    game_enter(&g, &rom, warp);
    check(!foes(), "no enemies beside a chest");
    for (int i = 0; i < 3; i++) hold(warp.x, warp.y);
    g.hurt = 0;
    walk_all();
    check_place(side);
    const bool shown = chests == 0 || chests == 1 || chests == 60 || chests == 120;
    if (shown) g.new_art = chests != 1, shoot("chest", chests), g.new_art = false;
    g.coins = 0;
    g.hurt = 0;
    int steps = 0;
    for (; chest_here(&g) && steps < 400; steps++) {
        const uint8_t way = side == SIDE_LEFT ? BTN_RIGHT : side == SIDE_RIGHT ? BTN_LEFT : side == SIDE_UP ? BTN_DOWN : BTN_UP;
        game_step(&g, &rom, way | (steps & 8 ? BTN_A : 0));
    }
    check(!chest_here(&g), "a sword breaks the chest");
    check_air();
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
    check(!foes(), "no enemies come once the chest is broken");
    chests++;
    chests_of[coin_index(value)]++;
    chest_coins[coin_index(value)] += count;
    count_of[count]++;
    check_chest_item(warp);
}

/* What the chests hold, for one who has nothing and for one who has it all. */
static void check_goods(void) {
    enum { TRIES = 200000 };
    static const uint8_t best[WORN_COUNT] = { ITEM_HYPER_HELMET, ITEM_KINGS_SHIELD, ITEM_HYPER_ARMOR, ITEM_SPLENDOR, ITEM_DOUBLE_SHOT, ITEM_GAUNTLETS };
    static const uint8_t first[WORN_COUNT] = { ITEM_CHAIN_HELMET, ITEM_SHIELD, ITEM_LEATHER_ARMOR, ITEM_SHORT_SWORD };
    for (int rich = 0; rich < 3; rich++)
        for (int d = 0; d < DUNGEON_COUNT; d++) {
            const bool late = d >= 4; /* from Dungeon 5 on */
            game_start(&g, &rom);
            g.map.dungeon = (uint8_t)d;
            if (rich == 2) memcpy(g.inv.worn, first, sizeof first);
            if (rich == 1) memcpy(g.inv.worn, best, sizeof best), g.inv.agate = g.inv.boots = g.inv.magic_key = true;
            int of[ITEM_COUNT] = { 0 };
            for (uint32_t i = 0; i < TRIES; i++) of[chest_item(&g, &rom, i * 0x9E3779B9u)]++;
            printf("%s, in dungeon %d:", rich == 2 ? "with the first set" : rich ? "with the best gear" : "with nothing", d + 1);
            for (int item = 0; item < ITEM_COUNT; item++) {
                const int tier = gear_tier(item);
                const bool good = item == ITEM_AGATE_NECKLACE || item == ITEM_HYPER_BOOTS || item == ITEM_MAGIC_KEY;
                const bool may = is_sold(item) && item != ITEM_SHORT_SWORD && (rich == 1 ? (!tier && !good) || (late && item == ITEM_CURSED_SHIELD) : rich ? !tier || item == ITEM_GLOVES + late || (late && tier == 2) : !tier || tier == 1 + (late && (item == ITEM_NORMAL_SWORD || item == ITEM_GLOVES || item == ITEM_NORMAL_GLOVES)));
                check(may == (of[item] > 0), "every item that may be in a chest, and no other");
                if (of[item]) printf(" %s %.1f%%,", item_name(&rom, item), of[item] * 100.0 / TRIES);
            }
            puts("");
        }
    /* The set, piece by piece in his hands or on him: the first tier until it is full. */
    for (int have = 0; have < 32; have++) {
        game_start(&g, &rom);
        g.map.dungeon = DUNGEON_COUNT - 1;
        g.inv.worn[WORN_HELMET] = have & 1 ? ITEM_IRON_HELMET : ITEM_NONE;
        g.inv.worn[WORN_SHIELD] = have & 8 ? ITEM_CURSED_SHIELD : have & 2 ? ITEM_SHIELD : ITEM_NONE;
        if (have & 8 && have & 2) g.inv.carried[0] = ITEM_SHIELD;
        if (have & 4) *(have & 16 ? &g.inv.carried[1] : &g.inv.worn[WORN_ARMOR]) = ITEM_LEATHER_ARMOR;
        if (have & 4 && have & 16 && !g.inv.carried[0]) g.inv.carried[0] = ITEM_RED_DRINK;
        const bool full = (have & 7) == 7;
        int of[ITEM_COUNT] = { 0 };
        for (uint32_t i = 0; i < 5000; i++) of[chest_item(&g, &rom, i * 0x9E3779B9u)]++;
        check((of[ITEM_CHAIN_HELMET] > 0) == !(have & 1) && (of[ITEM_SHIELD] > 0) == !(have & 2) && (of[ITEM_LEATHER_ARMOR] > 0) == !(have & 4), "the pieces of the first set he lacks");
        check((of[ITEM_LION_SHIELD] > 0) == full && (of[ITEM_PLATE_ARMOR] > 0) == full && of[ITEM_NORMAL_SWORD] && of[ITEM_NORMAL_GLOVES] && !of[ITEM_GLOVES] && !of[ITEM_IRON_HELMET] == !(full && !(have & 1)), "the better ones once it is full, but sword and gloves at once");
    }
    change_set(&g, CHANGE_CHEST_ITEMS, true);
    game_start(&g, &rom);
    int held = 0;
    enum { BLOWS = 30000 };
    Dungeon start;
    dungeon_load(&start, &rom, 0, true);
    game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .cell = start.start, .x = 0x78, .y = 0xA0, .face_out = true });
    int cell = 0;
    while (cell < MAZE_CELLS - 1 && !map_chest(&g.map, cell)) cell++;
    game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .cell = (uint8_t)cell, .x = 0x78, .y = 0xA0 });
    for (int i = 0; i < BLOWS; i++) {
        hold(0x78, 0xA0);
        memset(g.map.chests_broken, 0, sizeof g.map.chests_broken);
        g.enemy[HEART_SLOT].built = false;
        strike_chest();
        held += item_lying() != NULL;
    }
    printf("%.1f%% of the chests hold an item\n", held * 100.0 / BLOWS);
    check(held > BLOWS / 3 - 600 && held < BLOWS / 3 + 600, "one chest in three holds an item");
}

static void check_chests(void) {
    game_start(&g, &rom);
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, d, true);
        game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = dungeon.start, .x = 0x78, .y = 0xA0, .face_out = true });
        const int before = chests;
        int enemies = 0, spared = 0;
        for (int cell = 0; cell < MAZE_CELLS; cell++) {
            if (!(g.map.maze_reach[cell / 8] >> cell % 8 & 1)) continue;
            const int here = maze_enemies(&rom, dungeon.maze, (uint8_t)cell).count;
            enemies += here;
            if (!map_chest(&g.map, cell)) continue;
            spared += here;
            check_chest(d, cell);
        }
        printf("dungeon %d: %d chests, which keep away %d of %d enemies\n", d + 1, chests - before, spared, enemies);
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
        Enemy *heart = &g.enemy[SHOT_SLOT];
        if (room < ROOM_LAST_BOSSES) {
            const Coin at = { .x = heart->x, .y = heart->y };
            check(heart->built && heart->type == KIND_HEART && can_take(&at), "a heart he can reach");
            for (int i = 0; i < SHOWER_MOST; i++) check(!g.coin[i].value || abs(g.coin[i].to_x - at.x) >= 16 || abs(g.coin[i].to_y - at.y) >= 16, "no coin lies on it");
        }
        heart->built = false; /* its tune would hold up the rest */
        if (run % 20 == 0) check_air();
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

/* Every class rolls what its table says, and never less than its least. */
static void check_classes(void) {
    enum { ROLLS = 100000 };
    game_start(&g, &rom);
    for (int c = 0; c < DROP_CLASSES; c++) {
        const DropClass *class = &drop_class[c];
        const int last = c + 1 < DROP_CLASSES ? drop_class[c + 1].health - 1 : 255;
        int of[COIN_VALUES] = { 0 }, sum = 0, percent = 0, of_hearts[HEARTS_MOST] = { 0 }, all_hearts = 0;
        for (int i = 0; i < ROLLS; i++) {
            game_step(&g, &rom, 0);
            const int value = coin_of_enemy(&g, i % HEART_SLOT, i & 1 ? class->health : last);
            of[coin_index(value)]++;
            sum += value;
            const int many = drop_hearts(heart_of_enemy(&g, i % HEART_SLOT, i & 1 ? class->health : last));
            of_hearts[many - 1]++;
            all_hearts += many;
        }
        printf("health %d to %d:", class->health, last);
        for (int i = 0; i < COIN_VALUES; i++) {
            const double share = of[i] * 100. / ROLLS;
            check(share > class->coins[i] - .8 && share < class->coins[i] + .8 && (class->coins[i] || !of[i]), "the odds of a coin");
            percent += class->coins[i];
            printf(" %.1f%%", share);
        }
        check(percent == 100, "odds in percent");
        printf(", %.2f a coin; hearts:", (double)sum / ROLLS);
        percent = 0;
        for (int i = 0; i < HEARTS_MOST; i++) {
            const double share = of_hearts[i] * 100. / ROLLS;
            check(share > class->hearts[i] - .8 && share < class->hearts[i] + .8, "the odds of two and three hearts");
            percent += class->hearts[i];
            printf(" %.1f%%", share);
        }
        check(percent == 100, "odds in percent");
        printf(", %.2f HP a drop\n", all_hearts * 10. / ROLLS);
    }
}

/* The game without its room, which stays loaded. */
enum { AFTER = offsetof(Game, room) + sizeof(Room), STATE = sizeof(Game) - AFTER };
typedef struct { uint8_t bytes[STATE]; } State;
static State save(void) { State s; memcpy(s.bytes, (uint8_t *)&g + AFTER, STATE); return s; }
static void restore(const State *s) { memcpy((uint8_t *)&g + AFTER, s->bytes, STATE); }

/* Walks everywhere until he picks up the drop in this slot, which waits for him. */
static bool can_get(int slot) {
    enum { SPOTS = 40000, STRIDE = 10 };
    static State queue[SPOTS];
    static bool been[ROOM_SCREENS * SCREEN_ROWS * 8 / 4 + 64][ROOM_WIDTH / 4];
    static const uint8_t held[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_UP | BTN_RIGHT, BTN_DOWN | BTN_LEFT, BTN_DOWN | BTN_RIGHT };
    memset(been, 0, sizeof been);
    for (int i = 0; i < ENEMY_MAX; i++) if (i != slot) g.enemy[i].built = false;
    g.hurt = 0;
    for (int i = 0; i < FIND_KINDS; i++) g.map.dropped[g.map.dungeon][i].lies = false; /* he would stop to hold it up */
    int head = 0, tail = 0;
    queue[tail++] = save();
    while (head < tail) {
        const State from = queue[head++];
        for (size_t way = 0; way < sizeof held; way++) {
            /* Where a whole stride takes him out by a door, he goes less far: his way may lead past it. */
            for (int stride = STRIDE; stride; stride /= 2) {
                restore(&from);
                for (int i = 0; i < stride && g.leaving == LEAVE_NO; i++) {
                    g.enemy[slot].remains = 0x20;
                    game_step(&g, &rom, held[way]);
                    if (g.enemy[slot].gone) return true;
                }
                if (g.leaving == LEAVE_NO) break;
            }
            if (g.leaving != LEAVE_NO) continue;
            const bool tall = g.room.mode == MODE_TALL;
            const int x = g.x + (tall ? 0 : g.screen * 256 + g.scroll), y = tall ? (g.screen + 1) * SCREEN_ROWS * 8 + 239 - g.y - g.scroll : g.y;
            bool *spot = &been[y / 4 % (int)(sizeof been / sizeof *been)][x / 4 % (ROOM_WIDTH / 4)];
            if (*spot || tail == SPOTS) continue;
            *spot = true;
            queue[tail++] = save();
        }
    }
    return false;
}

static int kills, hearts, healed, coins, worth, moved, beside;

/* Slays one creature in sight and looks for what it leaves. */
static void check_kill(int slot) {
    Enemy *e = &g.enemy[slot];
    const uint8_t type = e->type;
    const int twin = e->twin, body = e->body, x = e->view_x, y = e->view_y;
    for (int i = 0; i < HEART_SLOT; i++) if (i == slot || i == twin || (body >= 0 && g.enemy[i].body == body)) g.enemy[i].slain = true;
    for (int i = 0; i < 40 && !e->drop && !e->gone; i++) {
        g.hp = g.hp_max;
        g.hurt = 1; /* so that he can't take it yet */
        game_step(&g, &rom, 0);
        if (g.leaving != LEAVE_NO) return;
    }
    kills++;
    if (!e->drop) {
        printf("kind %02X slot %d: ", type, slot);
        check(false, "a creature left nothing");
        return;
    }
    for (int i = 0; i < HEART_SLOT; i++) if (i != slot && (i == twin || (body >= 0 && g.enemy[i].body == body))) check(!g.enemy[i].drop, "a creature drops once");
    if (drop_hearts(e->drop)) hearts++, healed += drop_hearts(e->drop) * 10;
    else coins++, worth += e->drop;
    check(!e->hidden, "what it left is in sight");
    beside += e->view_x < 0 || e->view_x > 240;
    check(e->view_x >= sight_left(&g) && e->view_x <= sight_right(&g) - 16, "all of it is in the picture");
    moved += e->view_x != x || e->view_y != y;
    const bool is_coin = !drop_hearts(e->drop);
    g.coins_heard = 0;
    const int spot_x = e->view_x, spot_y = e->view_y, prince_x = g.x, prince_y = g.y;
    if (!can_get(slot)) {
        printf("room %02X kind %02X at %d %d, drop at %d %d, prince at %d %d\n", g.room.id, type, x, y, spot_x, spot_y, prince_x, prince_y);
        check(false, "he can't reach what it left");
    } else {
        check(g.coins_heard == is_coin, "an enemy's coin is heard, and a heart is not one");
    }
}

/* How long a drop lies there, and that it blinks only at the end. */
static void check_time(bool longer) {
    game_start(&g, &rom);
    change_set(&g, CHANGE_LINGER, longer);
    for (int i = 0; i < 3; i++) game_step(&g, &rom, 0);
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].built = false;
    g.enemy[0] = (Enemy){ .type = 0x03, .built = true, .slain = true, .x = (uint8_t)(g.x + 48), .y = g.y, .screen = g.screen, .twin = -1, .body = -1 };
    int steps = 0, first_blink = 0;
    for (int i = 0; i < 1000 && !g.enemy[0].gone; i++) {
        game_step(&g, &rom, 0);
        steps += g.enemy[0].drop != 0;
        if (!first_blink && drop_blinks(&g, &g.enemy[0])) first_blink = steps;
    }
    printf("a drop lies there for %d steps and blinks from %d on\n", steps, first_blink);
    check(longer ? steps >= 598 && steps <= 602 && first_blink >= 478 && first_blink <= 490 : steps >= 222 && steps <= 226 && !first_blink, "how long a drop lies there");
}

/* Kills him many enemies with so much health left, and counts the hearts: with the switch as
 * often as the table says, by plain chance, and without it always as often. */
static void check_need(void) {
    enum { KILLS = 20000, MOST = 200 };
    static const struct { int hp, chance; } need[] = { { 200, 25 }, { 150, 25 }, { 149, 30 }, { 100, 30 }, { 99, 40 }, { 50, 40 }, { 49, 55 }, { 1, 55 } };
    static Game start;
    double off = 0;
    game_start(&start, &rom);
    for (int i = 0; i < ENEMY_MAX; i++) start.enemy[i].built = false;
    for (int on = 1; on >= 0; on--)
        for (size_t n = 0; n < sizeof need / sizeof *need; n++) {
            int found = 0, after = 0, pairs = 0;
            bool last = false;
            uint32_t dice = 12345;
            for (int i = 0; i < KILLS; i++) {
                g = start;
                change_set(&g, CHANGE_LOW_HEARTS, on);
                dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5;
                g.seed = dice;
                g.roll = (uint8_t)(dice >> 8);
                g.hp_max = MOST;
                g.hp = (uint16_t)need[n].hp;
                const int slot = i % HEART_SLOT;
                g.enemy[slot] = (Enemy){ .type = 0x03, .built = true, .slain = true, .remains = 0x10, .x = (uint8_t)(g.x + 48), .y = g.y, .screen = g.screen, .twin = -1, .body = -1 };
                enemies_settle(&g, &rom);
                check(g.enemy[slot].drop, "there is always something");
                const bool heart = drop_hearts(g.enemy[slot].drop) != 0;
                found += heart;
                if (last) pairs++, after += heart;
                last = heart;
            }
            const double share = found * 100. / KILLS, next = after * 100. / (pairs ? pairs : 1);
            printf("%s %3d of %d health left: hearts from %.1f%% of the enemies, %.1f%% right after another\n", on ? "with" : "without", need[n].hp, MOST, share, next);
            if (on) check(share > need[n].chance - 1.5 && share < need[n].chance + 1.5 && next > share - 3 && next < share + 3, "hearts as often as his health says");
            else if (!n) off = share;
            else check(share == off, "without the switch his health makes no difference");
        }
}

/* In all rooms, wherever he and the enemies happen to be. */
static void check_kills(void) {
    enum { LINKS = 0x55, RUNS = 12, CELLS = 10 };
    static Game start;
    uint32_t dice = 1;
    for (int from = 0; from < LINKS + DUNGEON_COUNT * CELLS; from++) {
        game_start(&g, &rom);
        Warp warp;
        if (from < LINKS) {
            warp = link_record(&rom, from);
            if (warp.room >= ROOM_COUNT || warp.room == ROOM_MAZE || warp.room == ROOM_MAZE_SHOP) continue;
        } else {
            Dungeon dungeon;
            uint8_t reach[MAZE_CELLS / 8];
            const int d = (from - LINKS) / CELLS;
            dungeon_load(&dungeon, &rom, d, true);
            game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = dungeon.start, .x = 0x78, .y = 0xA0, .face_out = true });
            maze_reach(g.map.maze, dungeon.start, reach);
            int cell;
            do cell = (int)((dice = dice * 1103515245u + 12345u) >> 16 & 255); while (!(reach[cell / 8] >> cell % 8 & 1));
            warp = (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = (uint8_t)cell, .x = 0x78, .y = 0xA0, .face_out = true };
        }
        for (int bells = 0; bells < 8; bells += 3) {
            g.bells_taken = (uint8_t)((1 << bells) - 1);
            game_enter(&g, &rom, warp);
            if (g.room.id >= 0x0F && g.room.id <= 0x15) continue;
            if (g.room.id >= ROOM_LAST_BOSSES) continue;
            for (int i = 0; i < 3; i++) game_step(&g, &rom, 0);
            start = g;
            for (int run = 0; run < RUNS; run++) {
                g = start;
                g.seed += (uint32_t)run * 7919u;
                g.extra = (uint16_t)(run % 3 * 116); /* the NES's picture, 16:9 and wider */
                uint8_t held = 0;
                for (int i = 0; i < 40 + run * 60 && g.leaving == LEAVE_NO; i++) {
                    if (i % 24 == 0) held = (uint8_t)((dice = dice * 1103515245u + 12345u) >> 16 & 0xF0);
                    g.hp = g.hp_max;
                    const Game before = g;
                    game_step(&g, &rom, held);
                    if (g.leaving != LEAVE_NO) g = before, held = 0;
                }
                if (g.leaving != LEAVE_NO || g.found_clock) continue; /* or he holds up what he found */
                const int first = (int)((dice = dice * 1103515245u + 12345u) >> 16) % HEART_SLOT;
                for (int i = 0; i < HEART_SLOT; i++) {
                    const int slot = (first + i) % HEART_SLOT;
                    const Enemy *e = &g.enemy[slot];
                    if (!e->built || e->hidden || e->slain || e->type >= KIND_BELL || e->type == 0x06 || e->type == 0x29 || e->type == 0x2A) continue;
                    if ((e->body >= 0 && e->body != slot) || (e->twin >= 0 && e->twin < slot)) continue;
                    check_kill(slot);
                    break;
                }
            }
        }
    }
    printf("%d kills: %d drops of hearts for %d HP, %d coins worth %d; %d were moved to the ground, %d lay beside the NES's view\n", kills, hearts, healed, coins, worth, moved, beside);
    check(kills > 500, "enough kills");
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: coins_check ROM [FOLDER]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    folder = argc > 2 ? argv[2] : NULL;
    check_classes();
    check_need();
    check_time(true);
    check_time(false);
    check_kills();
    check_chests();
    printf("an item from each chest: %d, %d of them beside where it stood\n", items, items_far);
    check_goods();
    for (int room = 0x0F; room <= 0x15; room++) check_boss(room);
    for (int room = ROOM_LAST_BOSSES; room <= ROOM_LAST; room++) check_boss(room);
    printf("%d coins followed through the air\n", in_air);
    check(in_air > 1000, "enough coins followed");
    printf("%d problems\n", problems);
    return problems != 0;
}
