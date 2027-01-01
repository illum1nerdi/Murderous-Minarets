/* Strikes every enemy and boss of the towers with each sword until it dies, at each number of
 * bells, and checks the count: with the switch hardtowers on, the first two swords are weaker, and off,
 * all is as in the original. Outside the towers the switch changes nothing.
 *
 * usage: towers_check ROM */
#include "game/game.h"
#include "game/links.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

enum { SWORDS = 4, LONGEST = 999 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static int problems, struck;

static void enter(int room, int bells, bool hard) {
    memset(&g, 0, sizeof g);
    game_start(&g, &rom);
    change_set(&g, CHANGE_HARD_TOWERS, hard);
    const int own = is_bell_room(room) ? room - 0x0F : -1; /* the boss is gone once its bell is taken */
    for (int i = 0, taken = 0; i < BELL_COUNT && taken < bells; i++)
        if (i != own) g.bells_taken |= (uint8_t)(1 << i), taken++;
    int fixed = own >= 0 ? room + 0x29 : 0; /* as when climbing there */
    for (int link = 0; link < 0x55; link++) {
        const Warp warp = link_record(&rom, link);
        if (warp.room == room && warp.mode == MODE_SINGLE) fixed = warp.fixed_screen;
    }
    game_enter(&g, &rom, (Warp){ .mode = world_mode(room), .room = (uint8_t)room, .fixed_screen = (uint8_t)fixed, .x = 0x20, .y = 0x20 });
}

static int blows(int slot, int sword) {
    Enemy *e = &g.enemy[slot];
    int count = 0;
    g.inv.worn[WORN_SWORD] = (uint8_t)(ITEM_SHORT_SWORD + sword);
    change_set(&g, CHANGE_DEPTH, false); /* every part can be struck wherever it is */
    while (!e->slain && count < LONGEST) {
        for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].hidden = i != slot;
        e->view_x = e->view_y = 0x80;
        g.sword = (Sword){ .active = true, .x = 0x80, .y = 0x80 };
        enemies_struck(&g, &rom);
        count++;
    }
    return count;
}

/* One more than what health over strength, in sixths, holds. */
static int expected(int hp, bool boss, int sword, bool hard) {
    static const int weak[2][2] = { { 18, 36 }, { 3, 8 } };
    const int strength = sword_strength(&rom, sword);
    return hp * 6 / (hard && sword < 2 ? weak[boss][sword] : (boss ? strength / 4 : strength) * 6) + 1;
}

static void check_room(int room, int bells) {
    const int area = world_area(room);
    const bool tower = area >= AREA_TOWER_1 && area <= AREA_TOWER_8;
    enter(room, bells, true);
    if (g.room.id != room) return;
    Enemy first[ENEMY_MAX];
    memcpy(first, g.enemy, sizeof first);
    for (int i = 0; i < HEART_SLOT; i++) {
        const Enemy *e = &first[i];
        const bool part = (e->body >= 0 && e->body != i) || (e->twin >= 0 && e->twin < i);
        if (!e->built || part || e->type == KIND_NONE || e->type == 0x06 || e->type == 0x29 || e->type == 0x2A) continue; /* nor the tower tops and the gate posts */
        for (int way = 0; way < SWORDS * 2; way++) {
            const int sword = way / 2;
            const bool hard = way % 2;
            enter(room, bells, hard);
            const int count = blows(i, sword), right = expected(e->hp, is_boss(e->type), sword, hard && tower);
            struck++;
            if (count == right) continue;
            if (problems++ < 20) printf("FAIL room %02X, %d bells, kind %02X, sword %d, hard %d: %d blows, not %d\n", (unsigned)room, bells, e->type, sword, hard, count, right);
        }
    }
}

int main(int argc, char **argv) {
    FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: towers_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    for (int bells = 0; bells < BELL_COUNT; bells++)
        for (int room = 0; room < ROOM_COUNT; room++) {
            const int area = world_area(room);
            if (area != AREA_SHOP && area != AREA_UNUSED && room != ROOM_MAZE && room != ROOM_MAZE_SHOP) check_room(room, bells);
        }
    /* The boss he meets first and last, as the player was told. */
    static const int told[2][SWORDS] = { { 65, 25, 9, 6 }, { 225, 85, 29, 19 } };
    for (int i = 0; i < 2 * SWORDS; i++) {
        enter(0x0F, i / SWORDS ? 6 : 0, true);
        const int count = blows(0, i % SWORDS);
        if (count != told[i / SWORDS][i % SWORDS]) printf("FAIL a tower's boss takes %d blows\n", count), problems++;
    }
    printf("%d fights, %d problems\n", struck, problems);
    return problems != 0;
}
