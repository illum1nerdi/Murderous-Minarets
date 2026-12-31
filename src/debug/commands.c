/* What can be typed besides the switches: shortcuts for testing. */
#include "console.h"

#include "game/bells.h"
#include "game/ending.h"
#include "game/links.h"
#include "game/world.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TOWERS = 8, LAST_ROOM = 0x39, BOSS_COUNT = 10, HEALTH_MOST = 299, DUNGEON_X = 0x78, DUNGEON_Y = 0x87, START_Y = 0xA0, LINK_COUNT = 0x56 };

/* A number, in hex if base is 16. False if there is none, or more than that. */
static bool number(const char *text, int base, int from, int to, int *value) {
    char *end;
    const long n = strtol(text, &end, base);
    if (end == text || *end || n < from || n > to) return false;
    *value = (int)n;
    return true;
}

/* Two words, the second of which may be missing. */
static void split(const char *rest, char first[CONSOLE_INPUT], char second[CONSOLE_INPUT]) {
    first[0] = second[0] = 0;
    sscanf(rest, "%63s %63s", first, second);
}

static void go(Console *c, Game *g, const Rom *rom, Warp warp) {
    g->ending = ENDING_NONE;
    g->ending_clock = 0;
    g->found = g->found_item = g->found_clock = 0;
    if (!g->hp) g->hp = 100;
    game_enter(g, rom, warp);
    c->went = true;
    c->open = false;
}

/* A way into a room that the game itself uses. */
static bool way_into(const Rom *rom, int room, Warp *warp) {
    if (room == ROOM_START) *warp = (Warp){ .mode = MODE_WIDE, .room = ROOM_START };
    else if (room >= 0x01 && room <= 0x0E) *warp = (Warp){ .mode = MODE_TALL, .room = (uint8_t)room, .spawn = (uint8_t)room };
    else if (is_bell_room(room)) *warp = (Warp){ .mode = MODE_SINGLE, .room = (uint8_t)room, .spawn = 0x0F, .fixed_screen = (uint8_t)(room + 0x29) };
    else {
        for (int link = 0; link < LINK_COUNT; link++) {
            *warp = link_record(rom, link);
            if (warp->room == room) return true;
        }
        return false;
    }
    return true;
}

static void where(Console *c, Game *g, const Rom *rom, const char *rest) {
    (void)rom, (void)rest;
    int area = world_area(g->room.id);
    const bool maze = g->room.id == ROOM_MAZE;
    if (maze) area += g->map.dungeon;
    if (maze) console_say(c, "%s, cell %02X, x %d y %d", area_name[area], g->map.cell, g->x, g->y);
    else console_say(c, "Room %02X, %s, screen %d, x %d y %d", (unsigned)g->room.id, area_name[area], g->screen, g->x, g->y);
}

static void room(Console *c, Game *g, const Rom *rom, const char *rest) {
    int id;
    Warp warp;
    if (!number(rest, 16, 0, ROOM_COUNT - 1, &id) || id == ROOM_MAZE) console_say(c, "Say room and 00 to 3D. For 38, say dungeon.");
    else if (!way_into(rom, id, &warp)) console_say(c, "No way leads into room %02X.", (unsigned)id);
    else go(c, g, rom, warp);
}

static void tower(Console *c, Game *g, const Rom *rom, const char *rest) {
    int n;
    Warp warp;
    if (!number(rest, 10, 1, TOWERS, &n)) console_say(c, "Say tower and 1 to 8.");
    else if (way_into(rom, n == TOWERS ? LAST_ROOM : world_bells[n - 1].room - 0x0E, &warp)) go(c, g, rom, warp);
}

static void boss(Console *c, Game *g, const Rom *rom, const char *rest) {
    int n;
    Warp warp;
    if (!number(rest, 10, 1, BOSS_COUNT, &n)) console_say(c, "Say boss and 1 to 10: the towers' seven, then the Final Tower's.");
    else if (way_into(rom, n <= BELL_COUNT ? world_bells[n - 1].room : ROOM_LAST_BOSSES + n - BELL_COUNT - 1, &warp)) go(c, g, rom, warp);
}

static void dungeon(Console *c, Game *g, const Rom *rom, const char *rest) {
    char first[CONSOLE_INPUT], second[CONSOLE_INPUT];
    int n, cell = 0;
    split(rest, first, second);
    if (!number(first, 10, 1, DUNGEON_COUNT, &n) || (second[0] && !number(second, 16, 0, MAZE_CELLS - 1, &cell))) {
        console_say(c, "Say dungeon, 1 to 10, and a cell from 00 to FF if you like.");
        return;
    }
    Dungeon d;
    dungeon_load(&d, rom, n - 1, change_on(g, CHANGE_NEW_DUNGEONS));
    go(c, g, rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)(n - 1), .cell = second[0] ? (uint8_t)cell : d.start,
                          .x = DUNGEON_X, .y = second[0] ? DUNGEON_Y : START_Y });
}

static bool contains(const char *text, const char *part) {
    for (; *text; text++) {
        size_t i = 0;
        while (part[i] && tolower((unsigned char)text[i]) == tolower((unsigned char)part[i])) i++;
        if (!part[i]) return true;
    }
    return false;
}

static void give(Console *c, Game *g, const Rom *rom, const char *rest) {
    char names[1100] = "";
    size_t used = 0;
    int found = ITEM_NONE, count = 0;
    for (int item = ITEM_NONE + 1; item < ITEM_COUNT; item++) {
        if (!item_name(rom, item) || !contains(item_name(rom, item), rest)) continue;
        if (same_text(item_name(rom, item), rest)) {
            found = item;
            count = 1;
            break;
        }
        found = item;
        used += (size_t)snprintf(names + used, sizeof names - used, "%s%s", count++ ? ", " : "", item_name(rom, item));
    }
    if (!count) console_say(c, "There is no %s.", rest);
    else if (count > 1) console_say(c, "Which one? %s.", names);
    else if (item_take(g, found)) console_say(c, "He has the %s.", item_name(rom, found));
    else console_say(c, "His hands are full.");
}

static void ludder(Console *c, Game *g, const Rom *rom, const char *rest) {
    (void)rom;
    int n;
    if (!number(rest, 10, 0, coins_most(g), &n)) console_say(c, "Say ludder and 0 to %d.", coins_most(g));
    else g->coins = (uint16_t)n;
}

static void health(Console *c, Game *g, const Rom *rom, const char *rest) {
    (void)rom;
    char first[CONSOLE_INPUT], second[CONSOLE_INPUT];
    int now, most = g->hp_max;
    split(rest, first, second);
    if (!number(first, 10, 1, HEALTH_MOST, &now) || (second[0] && !number(second, 10, now, HEALTH_MOST, &most))) {
        console_say(c, "Say health and 1 to %d, and the most he can have if you like.", HEALTH_MOST);
        return;
    }
    g->hp = (uint16_t)now;
    g->hp_max = (uint16_t)(most > now ? most : now);
}

static void bells(Console *c, Game *g, const Rom *rom, const char *rest) {
    (void)rom;
    char first[CONSOLE_INPUT], second[CONSOLE_INPUT];
    int taken, burned = 0;
    split(rest, first, second);
    if (!number(first, 10, 0, BELL_COUNT, &taken) || (second[0] && !number(second, 10, 0, taken, &burned))) {
        console_say(c, "Say bells, how many he has taken, and how many of them are burned.");
        return;
    }
    g->bells_taken = (uint8_t)((1 << taken) - 1);
    g->bells_burned = (uint8_t)((1 << burned) - 1);
    g->bells_again = g->again_burned = 0;
    g->map.gate_open = burned == BELL_COUNT;
    console_say(c, "The rooms follow when he next enters one.");
}

static void safe(Console *c, Game *g, const Rom *rom, const char *rest) {
    (void)rom, (void)rest;
    c->safe = !c->safe;
    if (!c->safe) g->inv.spell[SPELL_BLUE_NECKLACE] = 0;
    console_say(c, c->safe ? "No enemy can hurt him. Say safe again to end it." : "Enemies hurt him again.");
}

static void slay(Console *c, Game *g, const Rom *rom, const char *rest) {
    (void)rom, (void)rest;
    enum { TOWERTOP = 0x06, GATE_LEFT = 0x29, GATE_RIGHT = 0x2A };
    int count = 0;
    for (int i = 0; i < HEART_SLOT; i++) {
        Enemy *e = &g->enemy[i];
        if (!e->built || e->slain || e->type >= KIND_BELL || e->type == TOWERTOP || e->type == GATE_LEFT || e->type == GATE_RIGHT) continue;
        e->slain = true;
        count++;
    }
    console_say(c, count ? "Every enemy here is slain." : "There is no enemy here.");
}

static void load(Console *c, Game *g, const Rom *rom, const char *rest) {
    (void)rest;
    if (c->load && c->load(g, rom)) c->went = true, c->open = false;
    else console_say(c, "There is no saved game.");
}

static void leave(Console *c, Game *g, const Rom *rom, const char *rest) {
    (void)g, (void)rom, (void)rest;
    c->open = false;
}

static void help(Console *c, Game *g, const Rom *rom, const char *rest);

static const struct {
    const char *name, *help;
    void (*run)(Console *c, Game *g, const Rom *rom, const char *rest);
} COMMANDS[] = {
    { "help", "this list", help },
    { "where", "the room and place he is in", where },
    { "room", "28: go to a room", room },
    { "tower", "3: go to a tower", tower },
    { "boss", "3: go to a boss", boss },
    { "dungeon", "3 7F: go to a dungeon, and cell", dungeon },
    { "give", "blue crystal: an item", give },
    { "ludder", "500", ludder },
    { "health", "80 150: now, and at most", health },
    { "bells", "5 2: taken, and burned", bells },
    { "safe", "enemies can't hurt him", safe },
    { "slay", "the enemies here", slay },
    { "load", "the saved game", load },
    { "close", "back to the game", leave },
};

static void help(Console *c, Game *g, const Rom *rom, const char *rest) {
    (void)g, (void)rom, (void)rest;
    console_say(c, "new, original: every switch");
    console_say(c, "minimap: flips that switch");
    console_say(c, "mute: no sound at all");
    for (size_t i = 1; i < sizeof COMMANDS / sizeof *COMMANDS - 1; i++) console_say(c, "%s %s", COMMANDS[i].name, COMMANDS[i].help);
}

bool command_run(Console *c, Game *g, const Rom *rom, const char *name, const char *rest) {
    for (size_t i = 0; i < sizeof COMMANDS / sizeof *COMMANDS; i++)
        if (same_text(name, COMMANDS[i].name)) {
            COMMANDS[i].run(c, g, rom, rest);
            return true;
        }
    return false;
}
