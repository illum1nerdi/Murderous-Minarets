/* Checks the health of the enemies in every cell the prince can walk to of every dungeon:
 * how much less than the original's it is, that in the first two the small ones die from two
 * blows of the first sword or one of the second, and the tall ones and the ball chain from five or three, that the swords do feel it, and that what they
 * leave and the harm they do are the same. Prints how many blows each kind takes.
 *
 * usage: weaker_check ROM */
#include "game/game.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static int problems;

static void check(bool ok, const char *what, int dungeon, int cell) {
    if (ok) return;
    if (problems++ < 40) printf("FAIL %s (dungeon %d, cell %02X)\n", what, dungeon + 1, cell);
}

static void enter(int dungeon, int cell, bool weaker) {
    game_start(&g, &rom);
    change_defaults(&g);
    change_set(&g, CHANGE_WEAKER, weaker);
    game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)dungeon, .cell = (uint8_t)cell, .x = 0x78, .y = 0xA0 });
}

/* Strikes the first enemy with a sword until it dies. */
static int blows(int sword, int *drop) {
    static const uint8_t swords[2] = { ITEM_SHORT_SWORD, ITEM_NORMAL_SWORD };
    g.inv.worn[WORN_SWORD] = swords[sword];
    Enemy *e = &g.enemy[0];
    int count = 0;
    while (!e->slain && count < 100) {
        for (int i = 1; i < ENEMY_MAX; i++) g.enemy[i].view_y = 0; /* the blow is for this one */
        e->hidden = false;
        e->view_x = e->view_y = 0x80;
        g.sword = (Sword){ .active = true, .x = 0x80, .y = 0x80 };
        enemies_struck(&g, &rom);
        count++;
    }
    for (int i = 0; i < 40 && !e->drop && !e->gone; i++) enemies_settle(&g, &rom);
    *drop = e->drop;
    return count;
}

int main(int argc, char **argv) {
    static const int percent[DUNGEON_COUNT] = { 100, 100, 0, 0, 75, 75, 100, 100, 100, 100 }; /* 0: two thirds */
    FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: weaker_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        uint8_t reach[MAZE_CELLS / 8];
        bool seen[256] = { false };
        int cells = 0, all = 0, all_before = 0;
        dungeon_load(&dungeon, &rom, d);
        maze_reach(dungeon.seed, dungeon.start, reach);
        printf("dungeon %d, health and blows with the first sword/the second:", d + 1);
        for (int cell = 0; cell < MAZE_CELLS; cell++) {
            if (!(reach[cell / 8] >> cell % 8 & 1)) continue;
            Enemy before[ENEMY_MAX];
            enter(d, cell, false);
            if (g.room.id != ROOM_MAZE || g.enemy[0].type == KIND_NONE) continue;
            memcpy(before, g.enemy, sizeof before);
            int drop_before, drop;
            const int blows_before = blows(0, &drop_before);
            enter(d, cell, true);
            cells++;
            for (int i = 0; i < ENEMY_MAX; i++) {
                const int part = percent[d] ? before[i].hp * percent[d] / 100 : before[i].hp * 2 / 3;
                check(d < 2 ? g.enemy[i].hp <= part : g.enemy[i].hp == part, "the health", d, cell);
                check(g.enemy[i].damage == before[i].damage && g.enemy[i].type == before[i].type, "the rest is as before", d, cell);
            }
            const int type = g.enemy[0].type, hp = g.enemy[0].hp, now = blows(0, &drop);
            check(now <= blows_before && blows_before < 100, "no more blows than before", d, cell);
            check(hp <= 6 || percent[d] == 100 || now < blows_before, "fewer blows", d, cell); /* 8 less a quarter still takes two of 6 */
            const bool tough = g.enemy[0].twin >= 0 || type == 0x1C;
            check(d >= 2 || now == (tough ? 5 : 2), "blows of the Short Sword", d, cell);
            int other;
            enter(d, cell, true);
            const int better = blows(1, &other);
            check(d >= 2 || better == (tough ? 3 : 1), "blows of the Normal Sword", d, cell);
            check(drop && drop == drop_before, "it leaves the same", d, cell);
            all += now;
            all_before += blows_before;
            if (!seen[type]) printf(" %02X %d>%d %d>%d/%d,", type, before[0].hp, hp, blows_before, now, better);
            seen[type] = true;
        }
        printf("\n  %d rooms with enemies, %.2f blows on average, before %.2f\n", cells, cells ? (double)all / cells : 0, cells ? (double)all_before / cells : 0);
    }
    printf("%d problems\n", problems);
    return problems != 0;
}
