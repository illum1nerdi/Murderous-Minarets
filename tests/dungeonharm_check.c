/* Lets the enemy of every cell he can walk to in every dungeon hit the prince, and a shot, in each set
 * of armor, and checks the cost: that it is the original's in the first seven and with the switch
 * dungeonharm off; that in the last three better armor always helps, small fast enemies cost
 * less than middling ones and those less than tall ones, and all cost less than in the towers and
 * more from one dungeon to the next. Prints what an enemy costs on average.
 *
 * usage: dungeonharm_check ROM [--list] */
#include "game/game.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

enum { SETS = 4, FULL = 400, FIRST_LATE = 7 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static int problems, hits;

static void check(bool ok, const char *what, int dungeon, int type) {
    if (!ok && problems++ < 30) printf("FAIL %s (dungeon %d, kind %02X)\n", what, dungeon + 1, (unsigned)type);
}

static void enter(int dungeon, int cell, bool on) {
    memset(&g, 0, sizeof g);
    game_start(&g, &rom);
    change_set(&g, CHANGE_DUNGEON_HARM, on);
    change_set(&g, CHANGE_DEPTH, false); /* all can touch him wherever they are */
    game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)dungeon, .cell = (uint8_t)cell, .x = 0x78, .y = 0xA0 });
}

/* None, and the three sets. */
static void wear(int set) {
    static const uint8_t sets[SETS][3] = { { ITEM_NONE, ITEM_NONE, ITEM_NONE }, { ITEM_CHAIN_HELMET, ITEM_SHIELD, ITEM_LEATHER_ARMOR },
        { ITEM_CHAIN_HELMET + 1, ITEM_SHIELD + 1, ITEM_LEATHER_ARMOR + 1 }, { ITEM_HYPER_HELMET, ITEM_KINGS_SHIELD, ITEM_HYPER_ARMOR } };
    g.inv.worn[WORN_HELMET] = sets[set][0];
    g.inv.worn[WORN_SHIELD] = sets[set][1];
    g.inv.worn[WORN_ARMOR] = sets[set][2];
    defense_settle(&g, &rom);
}

/* What he loses to the enemy in this slot. */
static int cost(int slot, int set, bool raised) {
    static Game before;
    before = g;
    wear(set);
    g.hp = g.hp_max = FULL;
    g.hit_safe = g.hurt = g.asleep = 0;
    g.clock = 3; /* the most of a scratch */
    g.x = g.y = 0x80;
    g.shown_dir = FACE_RIGHT;
    g.shield = (uint8_t)(raised ? set : 0);
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].hidden = true, g.enemy[i].view_y = 0;
    Enemy *e = &g.enemy[slot];
    e->body = -1; /* the ball chain does no harm as long as it waits */
    e->hidden = false;
    e->view_x = 0x84;
    e->view_y = 0x80;
    enemies_touch(&g);
    const int lost = FULL - g.hp;
    g = before;
    hits++;
    return lost;
}

static int size_of(int type) {
    static const uint8_t small[] = { 0x04, 0x05, 0x07, 0x0E, 0x11, 0x2E, 0x3D, 0x3F }, tall[] = { 0x00, 0x0C, 0x24, 0x26, 0x27, 0x47, 0x48, 0x49, 0x4A, 0x51 };
    return memchr(small, type, sizeof small) ? 0 : memchr(tall, type, sizeof tall) ? 2 : 1;
}

int main(int argc, char **argv) {
    static const int defense[SETS] = { 0, 13, 24, 62 }, towers[3] = { 16, 26, 38 }; /* the most there with the best set, by size */
    const bool list = argc == 3 && !strcmp(argv[2], "--list");
    FILE *f = argc == 2 || list ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: dungeonharm_check ROM [--list]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    static int last[256];
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        uint8_t reach[MAZE_CELLS / 8];
        int cells = 0, sum_now[SETS] = { 0 }, sum_was[SETS] = { 0 }, least[3] = { FULL, FULL, FULL }, most[3] = { 0 };
        bool seen[256] = { false };
        dungeon_load(&dungeon, &rom, d, true);
        maze_reach(dungeon.maze, dungeon.start, reach);
        for (int cell = 0; cell < MAZE_CELLS; cell++) {
            if (!(reach[cell / 8] >> cell % 8 & 1)) continue;
            enter(d, cell, true);
            const int type = g.enemy[0].type;
            if (g.room.id != ROOM_MAZE || type == KIND_NONE || !g.enemy[0].built) continue;
            for (int i = 1; i < SHOT_SLOT; i++) if (g.enemy[i].type == type) check(g.enemy[i].damage == g.enemy[0].damage, "all of them do the same harm", d, type);
            int now[SETS], shot[SETS], was[SETS];
            for (int set = 0; set < SETS; set++) now[set] = cost(0, set, false), shot[set] = cost(SHOT_SLOT, set, false);
            const int raised = cost(0, SETS - 1, true), stopped = cost(SHOT_SLOT, SETS - 1, true);
            enter(d, cell, false);
            const int harm = g.enemy[0].damage;
            for (int set = 0; set < SETS; set++) {
                was[set] = cost(0, set, false);
                const int right = harm >= defense[set] && harm ? harm - defense[set] : 4, old_shot = cost(SHOT_SLOT, set, false);
                check(was[set] == right, "the original's harm with the switch off", d, type);
                if (d < FIRST_LATE) check(now[set] == was[set] && shot[set] == old_shot, "the same in the first seven", d, type);
                sum_now[set] += now[set];
                sum_was[set] += was[set];
            }
            cells++;
            if (d < FIRST_LATE) continue;
            const int s = size_of(type);
            if (now[3] < least[s]) least[s] = now[3];
            if (now[3] > most[s]) most[s] = now[3];
            check(now[0] > now[1] && now[1] > now[2] && now[2] > now[3], "better armor helps", d, type);
            check(shot[0] > shot[1] && shot[1] > shot[2] && shot[2] > shot[3] && shot[3] < 16 && stopped == 0, "a shot", d, KIND_SHOT);
            check(now[3] < towers[s], "less than in the towers", d, type);
            check(raised * 2 < now[3] + 2, "the raised shield helps", d, type);
            if (!seen[type]) {
                check(now[0] > last[type], "more than in the dungeon before", d, type);
                last[type] = now[0];
                if (list) printf("dungeon %d kind %02X size %d: none %d > %d, first %d > %d, second %d > %d, best %d > %d, raised %d\n", d + 1, (unsigned)type, s,
                    was[0], now[0], was[1], now[1], was[2], now[2], was[3], now[3], raised);
            }
            seen[type] = true;
        }
        printf("dungeon %d, %d rooms with enemies, a hit on average before > now: none", d + 1, cells);
        static const char *const names[SETS] = { "", ", first set", ", second", ", best" };
        for (int set = 0; set < SETS; set++) printf("%s %.1f > %.1f", names[set], (double)sum_was[set] / cells, (double)sum_now[set] / cells);
        if (d >= FIRST_LATE) {
            printf("; best set: small %d-%d, middling %d-%d, tall %d-%d", least[0], most[0], least[1], most[1], least[2], most[2]);
            check(most[0] < least[1] && most[1] < least[2], "harm by size", d, 0);
        }
        puts("");
    }
    printf("%d hits, %d problems\n", hits, problems);
    return problems != 0;
}
