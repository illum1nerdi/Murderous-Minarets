/* Saves and loads in every room, shop and dungeon with random belongings, plays on, and
 * compares with the game that was saved. Then: damaged saves, moments when he can't save,
 * and that the maps leave room for the words about it.
 *
 * usage: save_check ROM [folder for pictures] */
#include "game/bells.h"
#include "game/dungeonmap.h"
#include "game/ending.h"
#include "game/finds.h"
#include "game/savemenu.h"
#include "game/world.h"
#include "game/worldmap.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LINKS = 0x55, STEPS = 240 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Color view[VIEW_H][VIEW_W], other_view[VIEW_H][VIEW_W];
static Rom rom;
static Game game, again, before;
static int problems, saves;

static bool check(bool ok, const char *what) {
    if (!ok) printf("FAIL room %02X cell %02X: %s\n", game.room.id, game.map.cell, what), problems++;
    return ok;
}

static uint8_t any(int from, int to) { return (uint8_t)(from + rand() % (to - from + 1)); }

static void any_bytes(uint8_t *at, int count) {
    while (count--) *at++ = any(0, 255);
}

/* Things he could have found on the way, or nearly. */
static void belongings(Game *g) {
    static const uint8_t worn[WORN_COUNT][2] = {
        { ITEM_CHAIN_HELMET, ITEM_HYPER_HELMET }, { ITEM_SHIELD, ITEM_KINGS_SHIELD }, { ITEM_LEATHER_ARMOR, ITEM_HYPER_ARMOR },
        { ITEM_SHORT_SWORD, ITEM_SPLENDOR }, { ITEM_DOUBLE_SHOT, ITEM_PARALLEL_SHOT }, { ITEM_GLOVES, ITEM_GAUNTLETS },
    };
    g->hp_max = (uint16_t)(260 + rand() % 40);
    g->hp = (uint16_t)(257 + rand() % 3);
    g->coins = (uint16_t)(rand() % 1000);
    g->bells_taken = any(0, 127);
    g->bells_burned = g->bells_taken & any(0, 127);
    g->bells_again = any(0, BELL_COUNT - bells_taken(g));
    g->again_burned = any(0, g->bells_again);
    g->map.gate_open = bells_burned(g) == BELL_COUNT;
    any_bytes((uint8_t *)&g->hearts_taken, sizeof g->hearts_taken);
    g->maze_treasures_taken = (uint16_t)(rand() & 0x3FF);
    const int carried = rand() % (CARRY_MAX + 1);
    for (int i = 0; i < CARRY_MAX; i++) g->inv.carried[i] = i < carried ? any(ITEM_SHORT_SWORD, ITEM_COUNT - 1) : ITEM_NONE;
    for (int i = 0; i < WORN_COUNT; i++) g->inv.worn[i] = any(worn[i][0], worn[i][1]);
    if (rand() & 1) g->inv.spare_shot = (uint8_t)(ITEM_DOUBLE_SHOT + ITEM_PARALLEL_SHOT - g->inv.worn[WORN_SHOT]);
    g->inv.agate = rand() & 1;
    g->inv.boots = rand() & 1;
    g->inv.magic_key = rand() & 1;
    g->inv.fire_magic = rand() & 1;
    g->inv.orange_crystal = rand() & 1;
    g->inv.curse = (uint16_t)(rand() & 1 ? rand() % 1486 : 0);
    defense_settle(g, &rom);
    Map *map = &g->map;
    any_bytes(map->visited, sizeof map->visited);
    any_bytes(&map->maze_visited[0][0], sizeof map->maze_visited);
    any_bytes(&map->chests_broken[0][0], sizeof map->chests_broken);
    for (int i = 0; i < ENTRANCE_COUNT; i++) map->maze_kills[i] = any(0, FIND_ODDS - 1); /* finds_slay counts no further */
    g->own_slot = any(0, SAVE_SLOTS);
    g->played = (uint32_t)rand() * 7u;
    map->entrances = (uint16_t)(rand() & 0x3FF);
    map->dungeon_maps = (uint16_t)(rand() & 0x3FF);
    map->compasses = (uint16_t)(rand() & 0x3FF);
    map->exits_shown = (uint16_t)(rand() & 0x3FF);
    for (int i = 0; i < ENTRANCE_COUNT; i++)
        for (int find = 0; find < FIND_KINDS; find++)
            map->dropped[i][find] = (Dropped){ .lies = rand() & 1, .cell = any(0, 255), .x = any(16, 240), .y = any(16, 200) };
}

static void play(Game *g, unsigned seed, int steps) {
    uint8_t buttons = 0;
    for (int i = 0; i < steps; i++) {
        seed = seed * 1103515245u + 12345u;
        if (i % 16 == 0) buttons = (uint8_t)(seed >> 16 & 0xF1);
        game_step_with(g, &rom, buttons, (uint8_t)(seed >> 20));
        g->jingle = g->music = g->effect = 0;
    }
}

static bool same(const Game *a, const Game *b) {
    for (int i = 0; i < ENEMY_MAX; i++) {
        const Enemy *p = &a->enemy[i], *q = &b->enemy[i];
        if (p->built != q->built || p->type != q->type || (p->built && (p->x != q->x || p->y != q->y || p->hp != q->hp))) return false;
    }
    return a->room.id == b->room.id && a->x == b->x && a->y == b->y && a->screen == b->screen && a->scroll == b->scroll &&
           a->hp == b->hp && a->hp_max == b->hp_max && a->coins == b->coins && a->hearts_taken == b->hearts_taken &&
           a->bells_taken == b->bells_taken && a->bells_burned == b->bells_burned && a->bells_again == b->bells_again && a->again_burned == b->again_burned && a->maze_treasures_taken == b->maze_treasures_taken &&
           memcmp(&a->inv, &b->inv, sizeof a->inv) == 0 && a->leaving == b->leaving && a->map.sheet == b->map.sheet &&
           a->map.cell == b->map.cell && (!in_dungeon(a) || (a->map.maze.seed == b->map.maze.seed && a->map.maze.plan == b->map.maze.plan && a->map.way_out == b->map.way_out)) && a->map.gate_open == b->map.gate_open &&
           a->map.entrances == b->map.entrances && a->map.dungeon_maps == b->map.dungeon_maps && a->map.compasses == b->map.compasses &&
           a->map.exits_shown == b->map.exits_shown && memcmp(a->map.visited, b->map.visited, ROOM_COUNT) == 0 &&
           memcmp(a->map.maze_visited, b->map.maze_visited, sizeof a->map.maze_visited) == 0 &&
           memcmp(a->map.chests_broken, b->map.chests_broken, sizeof a->map.chests_broken) == 0 &&
           memcmp(a->map.maze_kills, b->map.maze_kills, sizeof a->map.maze_kills) == 0 &&
           memcmp(a->map.dropped, b->map.dropped, sizeof a->map.dropped) == 0;
}

/* game is somewhere: saved, loaded into a new game, and played on beside a copy that
 * came into the room again. */
static void try_here(void) {
    uint8_t data[SAVE_SIZE], twice[SAVE_SIZE];
    if (save_check(&game) != SAVE_READY) return;
    saves++;
    save_store(&game, 7, data);
    memset(&again, 0xA5, sizeof again);
    again.seed = 77;
    again.original = false;
    again.new_art = true, again.sixteen = false;
    again.extra = game.extra;
    again.undone = game.undone;
    if (!check(save_load(&again, &rom, data, sizeof data), "a save can be loaded")) return;
    check(again.own_slot == game.own_slot && again.played == game.played && again.seed == 77 && again.new_art && !memcmp(&again.undone, &game.undone, sizeof game.undone), "loading keeps the switches");

    before = game;
    Warp in = game.entered;
    in.dungeon = game.map.dungeon;
    in.cell = game.map.cell;
    game_enter(&before, &rom, in);
    check(before.room.id == game.room.id, "he is in the room he saved in");
    check(same(&before, &again), "the loaded game is the saved one");
    save_store(&again, 7, twice);
    /* Coming in marks the screen as visited, which was so before. */
    save_store(&before, 7, data);
    check(memcmp(data, twice, sizeof data) == 0, "saving it again gives the same bytes");

    /* What is not saved, and only matters for a moment. */
    again.hit_safe = before.hit_safe;
    again.clock = before.clock;
    again.seed = before.seed;
    again.diagonal_step = before.diagonal_step;
    again.sword_diagonal_step = before.sword_diagonal_step;
    again.second_diagonal_step = before.second_diagonal_step;
    again.slow_step = before.slow_step;
    again.slowed = before.slowed;
    again.last_h = before.last_h;
    again.last_v = before.last_v;
    again.sword_button = before.sword_button;
    again.second_button = before.second_button;
    again.dir = before.dir;
    again.buttons = before.buttons;
    again.hurt_buttons = before.hurt_buttons;
    /* From cell to cell he keeps his stride, but a loaded game finds him standing. */
    before.frame_top = again.frame_top;
    before.frame_bottom = again.frame_bottom;
    before.frame_between = again.frame_between;
    before.shown_dir = again.shown_dir;
    before.shot = again.shot;
    before.sword = again.sword;
    before.second = again.second;
    before.mace = again.mace;
    /* Nor is he still holding up what he had just found; it is his all the same. */
    before.found = again.found;
    before.found_item = again.found_item;
    before.found_clock = again.found_clock;
    again.inv.mace_x = before.inv.mace_x;
    again.inv.mace_y = before.inv.mace_y;
    render_game(&before, &rom, view);
    render_game(&again, &rom, other_view);
    check(memcmp(view, other_view, sizeof view) == 0, "it looks the same");
    const unsigned seed = (unsigned)rand();
    play(&before, seed, STEPS);
    play(&again, seed, STEPS);
    check(same(&before, &again), "it plays on in the same way");
}

static void go(Warp warp) {
    game.seed = (uint32_t)rand() | 1;
    game_start(&game, &rom);
    belongings(&game);
    if (warp.room == ROOM_MAZE_SHOP) game_enter(&game, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = any(0, 9), .cell = any(0, 255), .x = 0x78, .y = 0x87 });
    game_enter(&game, &rom, warp);
    try_here();
    play(&game, (unsigned)rand(), 100);
    try_here();
}

static void check_damage(void) {
    uint8_t data[SAVE_SIZE + 1] = { 0 };
    go((Warp){ .mode = MODE_WIDE, .room = ROOM_START });
    game_start(&game, &rom);
    save_store(&game, 1, data);
    check(!data[SAVE_SIZE] && save_good(data, SAVE_SIZE), "a new game's save is good");
    before = game;
    for (int i = 0; i < SAVE_SIZE; i++)
        for (int bit = 0; bit < 8; bit++) {
            data[i] ^= (uint8_t)(1 << bit);
            check(!save_good(data, SAVE_SIZE) && !save_load(&game, &rom, data, SAVE_SIZE), "one wrong bit is noticed");
            data[i] ^= (uint8_t)(1 << bit);
        }
    check(!save_good(data, 0) && !save_good(data, SAVE_SIZE - 1) && !save_good(data, SAVE_SIZE + 1), "so is a wrong length");
    check(memcmp(&before, &game, sizeof game) == 0, "a bad save changes nothing");

    /* The last field is the last byte. */
    game.bells_again = 2, game.again_burned = 1, game.inv.spare_shot = ITEM_PARALLEL_SHOT, game.inv.curse = 0x0234;
    save_store(&game, 0x5A33, data);
    check(data[SAVE_SIZE_2 - 2] == 0x33 && data[SAVE_SIZE_2 - 1] == 0x5A && data[SAVE_SIZE_3 - 2] == 2 && data[SAVE_SIZE_3 - 1] == 1 && data[SAVE_SIZE_4 - 1] == ITEM_PARALLEL_SHOT && data[SAVE_SIZE - 2] == 0x34 && data[SAVE_SIZE - 1] == 2 && !data[SAVE_SIZE], "SAVE_SIZE fits the fields");
}

static void seal(uint8_t *data, int size) {
    unsigned sum = 0xFFFF;
    for (int i = SAVE_HEAD; i < size; i++)
        for (int bit = 7; bit >= 0; bit--) {
            const unsigned out = (sum >> 15 ^ (unsigned)data[i] >> bit) & 1;
            sum = (sum << 1 & 0xFFFF) ^ (out ? 0x1021 : 0);
        }
    data[3] = (uint8_t)sum;
    data[4] = (uint8_t)(sum >> 8);
}

/* The saves of older versions are the start of today's, without the last fields. */
static void check_older(int version, int size) {
    uint8_t data[SAVE_SIZE];
    game_start(&game, &rom);
    belongings(&game);
    game_enter(&game, &rom, (Warp){ .mode = MODE_TALL, .room = 3, .spawn = 3 });
    game.played = 600;
    save_store(&game, 9, data);
    data[2] = (uint8_t)version;
    seal(data, size);
    check((size == SAVE_SIZE || !save_good(data, SAVE_SIZE)) && save_good(data, (size_t)size), "an older save is good");
    const SaveSlot slot = save_describe(data, (size_t)size);
    check(slot.state == SLOT_GOOD && slot.area == AREA_TOWER_3 && slot.seconds == (version < 2 ? 0 : 10) && slot.order == (version < 2 ? 0 : 9) && slot.hp == game.hp, "and can be described");
    check(save_load(&again, &rom, data, (size_t)size) && again.played == (version < 2 ? 0u : 600u) && (version < 3 ? !again.bells_again && !again.again_burned : again.bells_again == game.bells_again && again.again_burned == game.again_burned) && again.inv.spare_shot == (version < 4 ? 0 : game.inv.spare_shot) && again.inv.curse == (version < 5 ? 0 : game.inv.curse), "and loaded");
    check(again.room.id == 3 && again.coins == game.coins && again.hearts_taken == game.hearts_taken &&
          memcmp(again.map.dropped, game.map.dropped, sizeof again.map.dropped) == 0, "with all it holds");
}

/* The dungeons' hearts were worth 10 before version 6, and the most was 299: 300 once, with all of them. */
static void check_old_hearts(void) {
    static const uint8_t dungeons[] = { 0x2A, 0x08, 0x02, 0x03, 0x04, 0x0B, 0x0C, 0x06, 0x0D, 0x07 }, others[] = { 0x28, 0x2B, 0x2D, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15 };
    uint8_t data[SAVE_SIZE];
    for (int version = 5; version <= SAVE_VERSION; version++)
        for (int big = 0; big <= 10; big++)
            for (int small = 0; small <= 10; small++) {
                game_start(&game, &rom);
                for (int i = 0; i < big; i++) game.hearts_taken |= (uint64_t)1 << dungeons[i];
                for (int i = 0; i < small; i++) game.hearts_taken |= (uint64_t)1 << others[i];
                const int old = 100 + (big + small) * 10;
                game.hp_max = (uint16_t)(version < 6 && old > 299 ? 299 : old);
                game.hp = 77;
                save_store(&game, 1, data);
                data[2] = (uint8_t)version;
                seal(data, SAVE_SIZE);
                const int want = version < 6 ? 100 + big * 20 + small * 10 : old;
                check(save_describe(data, SAVE_SIZE).hp_max == want && save_load(&again, &rom, data, SAVE_SIZE) && again.hp_max == want && again.hp == 77, "older hearts are worth as much as new ones");
                save_store(&again, 2, data);
                check(save_load(&game, &rom, data, SAVE_SIZE) && game.hp_max == want, "but only once");
            }
}

static void check_slots(void) {
    uint8_t data[SAVE_SIZE];
    SaveSlot slot[SAVE_SLOTS] = { { 0 } };
    game_start(&game, &rom);
    check(save_latest(slot) < 0 && save_next_order(slot) == 1, "no save is the latest of none");
    game.played = 3725 * 60;
    game.bells_taken = 3;
    save_store(&game, 5, data);
    slot[0] = save_describe(data, SAVE_SIZE);
    check(slot[0].state == SLOT_GOOD && slot[0].order == 5 && slot[0].seconds == 3725 && slot[0].area == AREA_CASTLE &&
          slot[0].bells_taken == 3 && slot[0].worn[WORN_SWORD] == ITEM_SHORT_SWORD, "what a slot says");
    data[100] ^= 1;
    slot[1] = save_describe(data, SAVE_SIZE);
    check(slot[1].state == SLOT_BAD && save_describe(data, 0).state == SLOT_BAD, "a damaged save is no empty slot");
    slot[2] = slot[0];
    slot[2].order = 2;
    check(save_latest(slot) == 0 && save_next_order(slot) == 6, "the latest is found");
    game.own_slot = 3;
}

static void picture(const char *folder, const char *name) {
    static const struct { uint8_t color, rgb[3]; } COLORS[] = {
        { 0x01, { 0, 31, 178 } }, { 0x00, { 98, 98, 98 } }, { 0x10, { 171, 171, 171 } }, { 0x06, { 115, 11, 0 } },
        { 0x16, { 199, 46, 0 } }, { 0x27, { 250, 158, 0 } }, { 0x37, { 255, 220, 160 } }, { 0x07, { 82, 40, 0 } }, { 0x17, { 157, 84, 0 } },
        { 0x1C, { 0, 90, 120 } }, { 0x2A, { 60, 200, 60 } }, { 0x30, { 255, 255, 255 } }, { 0x11, { 13, 87, 255 } }, { 0x0F, { 0, 0, 0 } },
    };
    char path[512];
    if (!folder) return;
    snprintf(path, sizeof path, "%s/%s.ppm", folder, name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6 %d %d 255\n", VIEW_W, VIEW_H);
    for (int i = 0; i < VIEW_W * VIEW_H; i++) {
        size_t c = 0;
        while (COLORS[c].color != view[i / VIEW_W][i % VIEW_W] && COLORS[c].color != 0x0F) c++;
        fwrite(COLORS[c].rgb, 1, 3, f);
    }
    fclose(f);
}

static SaveMenu menu;

static SaveMenuAsk press(uint8_t buttons) {
    savemenu_step(&menu, &game, 0);
    return savemenu_step(&menu, &game, buttons);
}

static void draw_menu(const char *name, const char *folder) {
    static struct { uint8_t before[64]; Color view[VIEW_H][VIEW_W]; uint8_t after[64]; } p;
    memset(&p, 0xEE, sizeof p);
    render_savemenu(&menu, &rom, true, false, p.view);
    for (int i = 0; i < 64; i++) check(p.before[i] == 0xEE && p.after[i] == 0xEE, "the list stays inside the picture");
    const int top = menu.use == SAVEMENU_SAVE ? SAVEMENU_TOP : 0;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++)
            if (y < top ? p.view[y][x] != 0xEEEE : p.view[y][x] >= 64) { check(false, "the list draws all of its lines and no other"); return; }
    memcpy(view, p.view, sizeof view);
    picture(folder, name);
}

static void check_menu(const char *folder) {
    SaveSlot slot[SAVE_SLOTS] = { { .state = SLOT_GOOD, .area = AREA_DUNGEON_10, .order = 1, .hp = 400, .hp_max = 400, .seconds = 99 * 3600 + 3599 },
                                  { .state = SLOT_GOOD, .area = AREA_TOWER_8, .order = 2, .hp = 5, .hp_max = 100 }, { 0 } };
    game_start(&game, &rom);
    savemenu_open(&menu, SAVEMENU_SAVE, &game, slot);
    check(savemenu_step(&menu, &game, BTN_A) == ASK_NOTHING, "a button held from before does nothing");
    check(menu.place == 2 && press(BTN_A) == ASK_STORE, "a new game starts on the empty slot, and A saves there");
    draw_menu("list-save", folder);
    savemenu_answer(&menu, &game, true, slot);
    check(menu.note == SAVE_NOTE_DONE && game.effect == SOUND_FOUND, "it says so");
    press(BTN_UP);
    check(menu.place == 1 && press(BTN_A) == ASK_NOTHING && menu.sure, "another game's slot asks first");
    draw_menu("list-sure", folder);
    check(press(BTN_B) == ASK_NOTHING && !menu.sure && press(BTN_A) == ASK_NOTHING && press(BTN_A) == ASK_STORE, "B is no, A twice is yes");
    check(press(BTN_A) == ASK_NOTHING && press(BTN_UP) == ASK_NOTHING && !menu.sure && menu.place == 0, "moving away is no");
    check(press(BTN_UP) == ASK_UP && press(BTN_B) == ASK_BACK, "up and out");
    game.own_slot = 2;
    savemenu_open(&menu, SAVEMENU_SAVE, &game, slot);
    check(menu.place == 1 && press(BTN_A) == ASK_STORE, "his own slot is highlighted, and needs no question");
    game.bell_scene = BELL_HANGS;
    check(press(BTN_A) == ASK_NOTHING && menu.note == SAVE_NOTE_TAKE_BELL, "not before he takes the bell");
    game.bell_scene = BELL_NONE;

    savemenu_open(&menu, SAVEMENU_LOAD, &game, slot);
    check(menu.place == 1 && press(BTN_START) == ASK_LOAD, "the latest save is highlighted to load");
    draw_menu("list-load", folder);
    press(BTN_DOWN);
    check(press(BTN_A) == ASK_NOTHING && press(BTN_DOWN) == ASK_NOTHING && menu.place == 2, "an empty slot can't be loaded");
    slot[2].state = SLOT_BAD;
    savemenu_answer(&menu, &game, false, slot);
    draw_menu("list-bad", folder);
}

static void check_moments(void) {
    game_start(&game, &rom);
    check(save_check(&game) == SAVE_READY, "he can save at the start");
    game.hp = 0;
    check(save_check(&game) == SAVE_NOT_NOW, "not when he dies");
    game.hp = 5;
    game.leaving = LEAVE_FADE;
    check(save_check(&game) == SAVE_NOT_NOW, "not on his way out");
    game.leaving = LEAVE_NO;
    game.bell_scene = BELL_HANGS;
    check(save_check(&game) == SAVE_TAKE_BELL, "not before he takes the bell");
    game.bell_scene = BELL_BURNS;
    check(save_check(&game) == SAVE_NOT_NOW, "not while one burns");
    game.bell_scene = BELL_NONE;
    game.ending = ENDING_DONE;
    check(save_check(&game) == SAVE_NOT_NOW, "not after the end");
}

/* Saved in every cell of the dungeons as they were: he goes on there, or falls in again
 * where the new ones have no such cell. What he knew of them stays off the map there. */
static void check_old_dungeons(void) {
    int moved = 0;
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon now;
        dungeon_load(&now, &rom, d, true);
        for (int cell = 0; cell < MAZE_CELLS; cell++) {
            uint8_t data[SAVE_SIZE];
            memset(&game, 0, sizeof game);
            game_start(&game, &rom);
            change_set(&game, CHANGE_NEW_DUNGEONS, false);
            game_enter(&game, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = (uint8_t)cell, .x = 0xC0, .y = 0x87 });
            save_store(&game, 7, data);
            memset(&again, 0, sizeof again);
            if (!check(save_load(&again, &rom, data, sizeof data), "an old dungeon's save can be loaded")) return;
            const bool there = maze_has(now.maze, (uint8_t)cell);
            moved += !there;
            check(again.map.cell == (there ? cell : now.start) && again.map.maze.plan == d + 1, "he is in a room that the dungeon has");
            check(there || (again.x == 0x78 && again.y == 0xA0), "he falls in again");
            check(there || map_seen(&again.map, ROOM_MAZE, cell) == SEEN_NO, "a room that is gone is not on the map");
        }
    }
    printf("%d rooms of the old dungeons are gone\n", moved);
    memset(&game, 0, sizeof game);
    game_start(&game, &rom);
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: save_check ROM [folder]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    game.new_art = true;
    srand(1);

    go((Warp){ .mode = MODE_WIDE, .room = ROOM_START });
    for (int room = 0x01; room <= 0x0E; room++) go((Warp){ .mode = MODE_TALL, .room = (uint8_t)room, .spawn = (uint8_t)room });
    for (int room = 0x0F; room <= 0x15; room++) go((Warp){ .mode = MODE_SINGLE, .room = (uint8_t)room, .spawn = 0x0F, .fixed_screen = (uint8_t)(room + 0x29) });
    for (int link = 0; link <= LINKS; link++) go(link_record(&rom, link));
    for (int i = 0; i < 400; i++)
        go((Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)(i % 10), .cell = any(0, 255), .x = 0x78, .y = 0x87 });
    check_damage();
    check_moments();
    check_older(1, SAVE_SIZE_1);
    check_older(2, SAVE_SIZE_2);
    check_older(3, SAVE_SIZE_3);
    check_older(4, SAVE_SIZE_4);
    check_older(5, SAVE_SIZE);
    check_old_hearts();
    check_old_dungeons();
    check_slots();
    check_menu(argc > 2 ? argv[2] : NULL);
    printf("%d saves of %d bytes, %d problems\n", saves, SAVE_SIZE, problems);
    return problems > 0;
}
