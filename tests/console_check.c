/* Plays the debug console: flips every switch both ways, sets them all, runs every
 * command, and plays on after each to see that no mix of switches breaks a room.
 *
 * usage: console_check ROM */
#include "debug/console.h"
#include "game/render.h"
#include "game/world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Color view[VIEW_H][VIEW_W];
static Rom rom;
static Game g;
static Console c;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s: %s\n", what, c.line[CONSOLE_LINES - 1]);
    problems++;
}

static void run(const char *command) { console_run(&c, &g, &rom, command); }

/* The console opens with every button taken as held, so the first press only lets go. */
static void press(uint8_t buttons) {
    console_step(&c, &g, &rom, buttons);
    console_step(&c, &g, &rom, 0);
}

static void play(int steps) {
    uint8_t buttons = 0;
    for (int i = 0; i < steps; i++) {
        if (i % 16 == 0) buttons = (uint8_t)(rand() & 0xF1);
        console_tick(&c, &g);
        game_step(&g, &rom, buttons);
        if (i % 8 == 0) {
            render_game(&g, &rom, view);
            render_health(&g, &rom, view);
        }
    }
}

static void check_switches(void) {
    for (int i = 0; i < CHANGE_COUNT; i++) {
        const Change change = (Change)i;
        const char *name = change_info[i].name;
        char command[CONSOLE_INPUT];
        check(change_on(&g, change), name);
        check(strlen(name) <= 14 && !strchr(name, ' '), "a name is too long for the list");
        for (int other = 0; other < i; other++) check(!same_text(name, change_info[other].name), "two switches have one name");
        run(name);
        check(!change_on(&g, change) && c.row == ROW_FIRST_CHANGE + i, name);
        play(200);
        for (int other = 0; other < CHANGE_COUNT; other++) check(change_on(&g, (Change)other) == (other != i), "a switch flips only itself");
        snprintf(command, sizeof command, "%s new", name);
        run(command);
        check(change_on(&g, change), name);
        press(BTN_LEFT);
        check(!change_on(&g, change), "left is the original's way");
        press(BTN_RIGHT);
        check(change_on(&g, change), "right is the new way");
        press(BTN_A);
        check(!change_on(&g, change), "A flips");
        press(BTN_A);
    }
    run("original");
    for (int i = 0; i < CHANGE_COUNT; i++) check(!change_on(&g, (Change)i), "original sets every switch");
    game_start(&g, &rom);
    for (int i = 0; i < CHANGE_COUNT; i++) check(!change_on(&g, (Change)i), "a new game keeps the switches");
    check(g.map.no_finds && coins_most(&g) == 250, "and what depends on them");
    c.row = ROW_ALL_NEW;
    press(BTN_A);
    for (int i = 0; i < CHANGE_COUNT; i++) check(change_on(&g, (Change)i), "the first row sets every switch");
    check(!g.map.no_finds && coins_most(&g) == 999, "and what depends on them");
}

static void check_mute(void) {
    check(!c.mute, "the sound is on at first");
    run("mute");
    check(c.mute && c.row == ROW_MUTE, "mute");
    run("original");
    run("new");
    check(c.mute, "the other switches leave mute alone");
    run("mute on");
    check(c.mute, "mute on");
    run("mute off");
    check(!c.mute, "mute off");
    run("mute loud");
    check(!c.mute, "mute takes only on and off");
    c.row = ROW_MUTE;
    press(BTN_RIGHT);
    check(c.mute, "right mutes");
    press(BTN_LEFT);
    check(!c.mute, "left brings the sound back");
    press(BTN_A);
    check(c.mute, "A flips mute");
    press(BTN_A);
    check(!c.mute, "A flips it back");
    for (int i = 0; i < CHANGE_COUNT; i++) check(change_on(&g, (Change)i), "mute flips no other switch");
}

static void check_commands(void) {
    int rooms = 0;
    char command[CONSOLE_INPUT];
    run("safe");
    for (int room = 0; room < ROOM_COUNT; room++) {
        if (room == ROOM_MAZE) continue;
        snprintf(command, sizeof command, "room %02X", (unsigned)room);
        console_open(&c);
        run(command);
        if (c.open) {
            printf("no way into room %02X (%s)\n", (unsigned)room, area_name[world_area(room)]);
            continue;
        }
        check(g.room.id == room, command);
        rooms++;
        /* He has to stand where he can walk. */
        bool moved = false;
        const int x = g.x, y = g.y, at = g.screen * 256 + g.scroll;
        for (int way = 0; way < 4 && !moved; way++)
            for (int i = 0; i < 20 && !moved; i++) {
                game_step(&g, &rom, (uint8_t)(BTN_UP << way));
                moved = abs(g.x - x) + abs(g.y - y) > 3 || g.screen * 256 + g.scroll != at;
            }
        check(moved, command);
        run(rand() & 1 ? "original" : "new");
        play(600);
    }
    run("new");
    check(g.hp > 0, "safe");
    for (int n = 1; n <= 10; n++) {
        snprintf(command, sizeof command, "dungeon %d", n);
        run(command);
        check(g.room.id == ROOM_MAZE && g.map.dungeon == n - 1, command);
        play(300);
        snprintf(command, sizeof command, "boss %d", n);
        run(command);
        check(is_boss(g.enemy[0].type), command);
        run("slay");
        run("load");
        check(!strcmp(c.line[CONSOLE_LINES - 1], "There is no saved game."), "load without a save says so");
        play(600);
        if (n > 8) continue;
        snprintf(command, sizeof command, "tower %d", n);
        run(command);
        check(world_area(g.room.id) == (AreaId)(AREA_TOWER_1 + n - 1), command);
    }
    run("dungeon 3 87");
    check(g.map.dungeon == 2 && g.map.cell == 0x87, "a dungeon's cell");
    run("dungeon 3 7F");
    check(g.map.cell == 0x90, "a cell that the dungeon does not have is its start");
    run("where");
    game_start(&g, &rom);
    run("give SPLENDOR");
    check(g.inv.carried[0] == ITEM_SPLENDOR, "give");
    run("give crystal");
    check(!g.inv.carried[1], "give asks when there are several");
    run("give blue crystal");
    check(g.inv.carried[1] == ITEM_BLUE_CRYSTAL, "give two words");
    run("give shield");
    check(g.inv.carried[2] == ITEM_SHIELD, "a full name wins");
    run("ludder 700");
    check(g.coins == 700, "ludder");
    run("ludder 1000");
    check(g.coins == 700, "too much ludder");
    run("health 80 150");
    check(g.hp == 80 && g.hp_max == 150, "health");
    run("bells 5 2");
    check(g.bells_taken == 0x1F && g.bells_burned == 3, "bells");
    run("nonsense");
    run("help");
    /* Dying, both ways, and what it costs: half and all above 200, or in the original all,
     * with 50 to start again on before the first bell. */
    static const int purse[][2] = { { 0, 0 }, { 1, 1 }, { 50, 25 }, { 301, 151 }, { 399, 200 }, { 400, 200 }, { 402, 200 }, { 999, 200 } }; /* held, left */
    const uint64_t taken = 1 << 0x01 | 1 << 0x0F | 1 << 0x18; /* a hidden heart, a boss's and a treasure */
    for (int way = 0; way < 16 * (int)(sizeof purse / sizeof purse[0]); way++) {
        const bool keep = way & 1, half = way & 2, bell = way & 4, once = way / 8 & 1;
        run(keep ? "keep new" : "keep original");
        run(half ? "halfludder new" : "halfludder original");
        run(once ? "heartsonce new" : "heartsonce original");
        g.bells_taken = g.bells_burned = bell;
        g.coins = purse[way / 16][0];
        g.hearts_taken = taken;
        g.inv.carried[0] = ITEM_FIGURE;
        g.inv.worn[WORN_SWORD] = ITEM_SPLENDOR;
        g.hp = 0;
        c.safe = false;
        for (int i = 0; i < 400 && g.hp == 0; i++) game_step(&g, &rom, 0);
        check(g.hp == 100 && g.room.id == ROOM_START && g.inv.worn[WORN_SWORD] == ITEM_SPLENDOR && g.hp_max == 150, "back after dying");
        check(g.coins == (half ? purse[way / 16][1] : bell ? 0 : 50), "the Ludder he keeps");
        check(g.hearts_taken == (keep ? taken : once ? taken & 0xFFFF : 0) && (g.inv.carried[0] != 0) == keep, "what he keeps");
    }
    /* What a player starts with. */
    change_defaults(&g);
    for (int i = 0; i < CHANGE_COUNT; i++) check(change_on(&g, (Change)i) == (i != CHANGE_KEEP && i != CHANGE_SIXTEEN), "the defaults");
    check(modern_state(&g, MODERN_GAMEPLAY) == MODERN_ON, "which count as modern gameplay");
    modern_set(&g, MODERN_GAMEPLAY, false);
    check(!change_on(&g, CHANGE_HALF_LUDDER), "the option brings back what dying costs in the original");
    modern_set(&g, MODERN_GAMEPLAY, true);
    check(!change_on(&g, CHANGE_KEEP) && change_on(&g, CHANGE_HALF_LUDDER), "the option leaves the items he loses alone");
    printf("%d rooms\n", rooms);
}

static void check_typing(void) {
    run("new");
    console_open(&c);
    console_type(&c, "`mini");
    console_type(&c, "mapp");
    console_key(&c, &g, &rom, CONSOLE_ERASE);
    console_key(&c, &g, &rom, CONSOLE_ENTER);
    check(!change_on(&g, CHANGE_MINIMAP) && !c.input[0], "a typed switch");
    console_key(&c, &g, &rom, CONSOLE_REPEAT);
    console_key(&c, &g, &rom, CONSOLE_ENTER);
    check(change_on(&g, CHANGE_MINIMAP), "the last command again");
    for (int i = 0; i < 200; i++) console_type(&c, "long ");
    console_key(&c, &g, &rom, CONSOLE_ENTER);
    press(BTN_B);
    check(c.open, "a button held since before it opened does nothing");
    press(BTN_B);
    check(!c.open, "B closes");
}

int main(int argc, char **argv) {
    FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: console_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    g.new_art = g.sixteen = true;
    game_start(&g, &rom);
    check_switches();
    check_mute();
    check_commands();
    check_typing();
    printf("%d switches, %d problems\n", CHANGE_COUNT, problems);
    return problems > 0;
}
