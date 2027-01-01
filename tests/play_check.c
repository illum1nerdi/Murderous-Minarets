/* Plays the new game through: beats each tower's boss, takes its bell, burns it at the
 * Holy Flame, then goes through the gate and up the Final Tower to the ending.
 * He is put where he has to be in each room, and bosses are weakened first.
 *
 * usage: play_check ROM [FOLDER], where pictures go as raw NES color numbers */
#include "game/bells.h"
#include "game/depth.h"
#include "game/ending.h"
#include "game/game.h"
#include "game/links.h"
#include "game/render.h"
#include "game/world.h"
#include "view.h"

#include <stdio.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static Color view[VIEW_H][VIEW_W];
static const char *folder;
static int problems, steps;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s (room %02X, step %d)\n", what, g.room.id, steps);
    problems++;
}

static void shoot(const char *name) {
    char path[600];
    if (!folder) return;
    snprintf(path, sizeof path, "%s/%s.raw", folder, name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    render_game(&g, &rom, view);
    write_view(view[0], VIEW_H * VIEW_W, f);
    fclose(f);
}

static void step(uint8_t buttons) {
    g.hp = g.hp_max; /* he is not to die here, */
    g.hurt = 0;      /* nor to be pushed about */
    const uint8_t x = g.x, y = g.y;
    const bool stay = !buttons && g.leaving == LEAVE_NO && !g.arriving;
    game_step(&g, &rom, buttons);
    if (stay && g.leaving == LEAVE_NO) g.x = x, g.y = y;
    steps++;
}

/* Lets a warp or a scene take its time. */
static bool until_room(int room) {
    for (int i = 0; i < 1000; i++) {
        if (g.room.id == room && g.leaving == LEAVE_NO) return true;
        step(0);
    }
    return false;
}

static void enter(int room) {
    game_enter(&g, &rom, (Warp){ .mode = room == 0 || room >= 0x16 ? MODE_WIDE : MODE_TALL, .room = (uint8_t)room });
    step(0);
}

/* Which spots of a wide room he can walk to from where he is, by the tile of his upper left corner. */
static bool reached[SCREEN_ROWS][ROOM_COLS];

static void walk_from(int row, int col) {
    static struct { int row, col; } open[SCREEN_ROWS * ROOM_COLS * 4 + 1];
    int count = 0;
    memset(reached, 0, sizeof reached);
    open[count].row = row, open[count++].col = col;
    while (count) {
        row = open[--count].row, col = open[count].col & (ROOM_COLS - 1);
        if (row < 0 || row >= SCREEN_ROWS - 1 || reached[row][col]) continue;
        bool wall = false;
        for (int i = 0; i < 4; i++) wall |= g.room.terrain[g.room.tile[row + (i & 1)][(col + (i >> 1)) & (ROOM_COLS - 1)]] == TERRAIN_WALL;
        if (wall) continue;
        reached[row][col] = true;
        for (int i = 0; i < 4; i++) open[count].row = row + (i == 0) - (i == 1), open[count++].col = col + (i == 2) - (i == 3);
    }
}

/* Looks for a place where one step leads out of this room to another, and takes it. */
static bool take_way(int room) {
    step(0); /* he cannot move in the first step */
    const bool wide = g.room.mode == MODE_WIDE;
    const Cell at = game_cell(&g, g.x + 4, g.y + 8);
    if (wide) walk_from(at.row, at.col);
    static Game before;
    static const uint8_t ways[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT };
    before = g;
    for (int screen = 0; screen < (wide ? ROOM_SCREENS : g.room.mode == MODE_TALL ? 4 : 1); screen++)
        for (int y = 0x20; y < 0xE0; y += 4)
            for (int x = 8; x < 0xE8; x += 4)
                for (int i = 0; i < 4 && (!wide || reached[(y + 8) >> 3][screen * SCREEN_COLS + ((x + 4) >> 3)]); i++) {
                    g.screen = (uint8_t)screen;
                    g.x = (uint8_t)x;
                    g.y = (uint8_t)y;
                    g.last_v = g.last_h = 0;
                    step(ways[i]);
                    if (g.leaving != LEAVE_NO && g.leaving != LEAVE_PLUNGE && g.leaving != LEAVE_DEAD && g.warp.room == room) return true;
                    if (g.x != before.x || g.y != before.y || g.screen != before.screen || g.leaving != LEAVE_NO) g = before;
                }
    g = before;
    return false;
}

static bool beat_boss(void) {
    const int room = g.room.id;
    for (int i = 0; i < 3000; i++) {
        Enemy *e = &g.enemy[0];
        if (e->slain || g.bell_scene != BELL_NONE || g.ending || g.room.id != room || g.leaving != LEAVE_NO) return true;
        if (e->built && !e->hidden) {
            e->hp = 0; /* one blow is enough */
            g.sword = (Sword){ .active = true, .x = e->view_x, .y = (uint8_t)(depth_foot(&g, e) - 16) }; /* at its feet */
        }
        step(0);
    }
    return false;
}

static void burn(int tower) {
    char name[20];
    enter(0);
    g.screen = 1;
    g.x = 0x58;
    g.y = 0x50;
    const uint8_t before = g.bells_burned;
    for (int i = 0; i < 1500 && g.bells_burned == before; i++) {
        step(g.bell_scene == BELL_NONE ? BTN_UP : 0);
        if (g.bell_scene == BELL_OFFERED && g.bell_clock == 0x20) shoot("offered");
        if (g.bell_scene == BELL_BURNS && g.bell_clock == 0x60) snprintf(name, sizeof name, "burns%d", tower), shoot(name);
    }
    check(g.bells_burned == (before | 1 << tower), "the bell burns");
    check(g.hp == g.hp_max && g.bell_scene == BELL_NONE && !g.flash, "and he is well again");
}

static void start_over_at_home(void) {
    g.found = g.found_item = g.found_clock = 0;
    g.hp = 0;
    for (int n = 0; n < 1000 && !(g.hp && g.room.id == ROOM_START && g.leaving == LEAVE_NO); n++) game_step(&g, &rom, 0);
    check(g.hp == 100 && g.room.id == ROOM_START, "he dies and starts again");
}

static const Enemy *boss_heart(void) {
    const Enemy *e = &g.enemy[SHOT_SLOT];
    return e->built && !e->gone && e->type == KIND_HEART ? e : NULL;
}

/* The heart a boss left lies there however often he leaves or dies, and the tower stays open for it. */
static void take_heart(int i, Warp warp) {
    enter(0);
    check(take_way(i + 1), "a tower is open while its boss's heart waits");
    start_over_at_home();
    game_enter(&g, &rom, warp);
    for (int n = 0; n < 1000; n++) step(0);
    check(boss_heart() && !boss_heart()->hidden && !g.enemy[0].built, "the heart still lies there, without the boss");
    if (!boss_heart()) return;
    g.hp_max = 210;
    g.x = boss_heart()->x, g.y = boss_heart()->y;
    step(0);
    check(g.hp_max == 220 && g.found == FOUND_HEART && !boss_heart(), "it raises his most health");
    while (g.found_clock) step(0);
    start_over_at_home();
    game_enter(&g, &rom, warp);
    for (int n = 0; n < 60; n++) step(0);
    check(!boss_heart() && g.hp_max == 220, "and is gone for good, also after dying");
    g.hp_max = 299;
}

static void tower(int i) {
    char name[20];
    const int ledge = 8 + i, room = world_bells[i].room;
    Warp warp;
    enter(0);
    check(take_way(i + 1), "a tower is open until its bell is taken");
    game_enter(&g, &rom, (Warp){ .mode = MODE_TALL, .room = (uint8_t)ledge });
    g.screen = 3;
    check(link_fall(&g, &warp) && warp.room == room, "the ledge leads to the boss");
    game_enter(&g, &rom, warp);
    for (int n = 0; n < 200; n++) step(0);
    snprintf(name, sizeof name, "boss%d", i), shoot(name);
    check(beat_boss(), "the boss can be beaten");
    for (int n = 0; n < 1000 && g.bell_scene != BELL_HANGS; n++) step(0);
    check(g.bell_scene == BELL_HANGS, "its bell appears");
    step(0);
    snprintf(name, sizeof name, "bell%d", i), shoot(name);
    g.x = g.enemy[HEART_SLOT].x;
    g.y = g.enemy[HEART_SLOT].y + 8;
    for (int n = 0; n < 300 && !(g.bells_taken >> i & 1); n++) {
        step(0);
        if (g.bell_scene == BELL_HELD && g.bell_clock == 0x10) snprintf(name, sizeof name, "held%d", i), shoot(name);
    }
    check(g.bells_taken == (2 << i) - 1, "he takes the bell");
    check(boss_heart(), "the boss left a heart");
    check(take_way(ledge), "he can leave again");
    game_enter(&g, &rom, warp);
    for (int n = 0; n < 60; n++) step(0);
    check(!g.enemy[0].built && g.bell_scene == BELL_NONE, "a beaten boss stays away");
    take_heart(i, warp);
    burn(i);
    enter(0);
    check(!take_way(i + 1), "a tower is closed once its bell and heart are taken");
}

/* With the original's bosses, which come back: the Japanese release counts a bell taken again. */
static void take_again(void) {
    game_start(&g, &rom);
    g.hp_max = 299;
    change_set(&g, CHANGE_BOSSES, false);
    const bool counts = rom.release == ROM_JAPAN;
    for (int times = 1; times <= BELL_COUNT + 1; times++) {
        game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = world_bells[0].room, .fixed_screen = link_record(&rom, 0).fixed_screen });
        for (int n = 0; n < 200; n++) step(0);
        check(beat_boss(), "the boss is back");
        for (int n = 0; n < 1000 && g.bell_scene != BELL_HANGS; n++) step(0);
        g.x = g.enemy[HEART_SLOT].x;
        g.y = g.enemy[HEART_SLOT].y + 8;
        for (int n = 0; n < 300 && g.bell_scene != BELL_NONE; n++) step(0);
        const int most = times < BELL_COUNT ? times : BELL_COUNT;
        check(g.bells_taken == 1 && bells_taken(&g) == (counts ? most : 1), "how many bells he has");
        check(bells_shown(&g) == (counts ? (1 << most) - 1 : 1), "and is shown to have");
    }
    for (int times = 1; times <= (counts ? BELL_COUNT : 1); times++) {
        check(!g.map.gate_open, "the gate waits for seven");
        enter(0);
        g.screen = 1, g.x = 0x58, g.y = 0x50;
        for (int i = 0; i < 1500 && bells_burned(&g) < times; i++) step(g.bell_scene == BELL_NONE ? BTN_UP : 0);
        check(bells_burned(&g) == times, "each burns");
    }
    check(g.map.gate_open == counts && bells_shown_burned(&g) == (counts ? 127 : 1), "seven open the gate");
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: play_check ROM [FOLDER]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    folder = argc > 2 ? argv[2] : NULL;
    game_start(&g, &rom);
    g.new_art = true;
    g.hp_max = 299; /* the last boss is too strong for a beginner */

    for (int i = 0; i < BELL_COUNT; i++) {
        enter(ROOM_START);
        check(!take_way(0x39), "the gate is closed before the last bell burns");
        check(!g.map.gate_open, "nor do the maps show it open");
        tower(i);
    }
    check(g.hearts_taken == (uint64_t)0x7F << world_bells[0].room, "seven hearts from seven bosses");
    enter(ROOM_START);
    for (int s = 0; s < 4; s++) {
        char name[20];
        g.screen = (uint8_t)s;
        snprintf(name, sizeof name, "gate%d", s), shoot(name);
    }
    check(take_way(0x39) && until_room(0x39), "the gate opens after the last bell");
    check(g.map.gate_open, "and the maps show it");
    shoot("final0");
    check(take_way(0x3A) && until_room(0x3A), "up to the first of the last bosses");
    for (int room = 0x3A; room <= ROOM_LAST; room++) {
        char name[20];
        for (int n = 0; n < 150; n++) step(0);
        snprintf(name, sizeof name, "final%d", room - 0x39), shoot(name);
        check(beat_boss(), "a last boss can be beaten");
        if (room < ROOM_LAST) check(until_room(room + 1), "its defeat leads on");
    }
    for (int n = 0; n < 2000 && !g.ending; n++) step(0);
    check(g.ending == ENDING_FLASH, "the ending begins");
    static const int length[] = { [ENDING_FLASH] = 100, [ENDING_FIRE] = 500, [ENDING_FADE] = 10, [ENDING_STORY] = 1200, [ENDING_THRONE] = 60, [ENDING_WALK] = 150, [ENDING_TALK] = 300, [ENDING_CREDITS] = 1500, [ENDING_DONE] = 60 };
    for (int scene = ENDING_FLASH; scene <= ENDING_DONE; scene++) {
        char name[20];
        for (int n = 0; n < 8000 && g.ending < scene; n++) step(0);
        check(g.ending == scene, "the ending goes on");
        for (int n = 0; n < length[scene] && g.ending == scene; n++) step(0);
        snprintf(name, sizeof name, "end%d", scene), shoot(name);
    }
    for (int n = 0; n < 200; n++) step(0);
    check(g.ending == ENDING_DONE, "it waits for him");
    const Game waits = g;
    int slow = 0, quick = 0;
    g.ending = ENDING_CREDITS, g.ending_clock = 0;
    for (; slow < 8000 && g.ending == ENDING_CREDITS; slow++) step(0);
    g.ending = ENDING_CREDITS, g.ending_clock = 0;
    for (; quick < 8000 && g.ending == ENDING_CREDITS; quick++) step(BTN_A);
    check(quick * 4 < slow && slow < 8000, "holding A hurries the credits along");
    for (int n = 0; n < 200; n++) step(BTN_A);
    check(g.ending == ENDING_DONE, "but starts no new game until he lets go");
    g = waits;
    step(BTN_A);
    check(!g.ending && g.room.id == ROOM_START && !g.bells_taken && !g.bells_burned, "a new game starts");
    take_again();
    printf("%d problems, %d steps\n", problems, steps);
    return problems != 0;
}
