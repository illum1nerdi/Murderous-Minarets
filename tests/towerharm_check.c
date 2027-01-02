/* Lets every enemy, boss and shot of the towers hit the prince, in each set of armor and at each
 * number of bells, and checks the cost: that better armor always helps, that with the best set and
 * 400 health a boss's touch kills in 5 to 8 hits, and that small fast enemies cost less than
 * middling ones and those less than tall and large ones. With the switch towerharm off, and outside
 * the towers, a hit is the original's.
 *
 * usage: towerharm_check ROM [--list] */
#include "game/bosses.h"
#include "game/game.h"
#include "game/links.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

enum { SETS = 4, FULL = 400 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static int problems, hits;

static void check(bool ok, const char *what, int room, int bells, int type) {
    if (!ok && problems++ < 30) printf("FAIL %s (room %02X, %d bells, kind %02X)\n", what, (unsigned)room, bells, (unsigned)type);
}

static void enter(int room, int bells, bool on) {
    memset(&g, 0, sizeof g);
    game_start(&g, &rom);
    change_set(&g, CHANGE_TOWER_HARM, on);
    change_set(&g, CHANGE_DEPTH, false); /* all can touch him wherever they are */
    const int own = is_bell_room(room) ? room - 0x0F : -1;
    for (int i = 0, taken = 0; i < BELL_COUNT && taken < bells; i++)
        if (i != own) g.bells_taken |= (uint8_t)(1 << i), taken++;
    int fixed = own >= 0 ? room + 0x29 : 0;
    for (int link = 0; link < 0x55; link++) {
        const Warp warp = link_record(&rom, link);
        if (warp.room == room && warp.mode == MODE_SINGLE) fixed = warp.fixed_screen;
    }
    game_enter(&g, &rom, (Warp){ .mode = world_mode(room), .room = (uint8_t)room, .fixed_screen = (uint8_t)fixed, .x = 0x20, .y = 0x20 });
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
    static const uint8_t small[] = { 0x05, 0x07, 0x09, 0x0A, 0x0E, 0x11, 0x23, 0x2E, 0x2F }, tall[] = { 0x00, 0x0C, 0x0D, 0x24, 0x26, 0x27, 0x47, 0x48, 0x49, 0x4A };
    return memchr(small, type, sizeof small) ? 0 : memchr(tall, type, sizeof tall) ? 2 : 1;
}

int main(int argc, char **argv) {
    const bool list = argc == 3 && !strcmp(argv[2], "--list");
    FILE *f = argc == 2 || list ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: towerharm_check ROM [--list]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    int least[3] = { FULL, FULL, FULL }, most[3] = { 0 };
    static bool listed[256][256];
    for (int bells = 0; bells <= BELL_COUNT; bells++)
        for (int room = 1; room < ROOM_COUNT; room++) {
            const int area = world_area(room);
            const bool tower = area >= AREA_TOWER_1 && area <= AREA_TOWER_8;
            if (area == AREA_SHOP || area == AREA_UNUSED || room == ROOM_MAZE || room == ROOM_MAZE_SHOP || (is_bell_room(room) && bells == BELL_COUNT)) continue;
            enter(room, bells, true);
            if (g.room.id != room) continue;
            bool seen[256] = { false };
            for (int i = 0; i < ENEMY_MAX; i++) {
                enter(room, bells, true);
                const int type = g.enemy[i].type;
                if (!g.enemy[i].built || type == KIND_NONE || type == KIND_HEART || type == KIND_TREASURE || seen[type]) continue;
                seen[type] = true;
                const bool guard = i == 0 && room == 0x0E;
                int now[SETS];
                for (int set = 0; set < SETS; set++) now[set] = cost(i, set, false);
                const int raised = cost(i, SETS - 1, true), harm = g.enemy[i].damage;
                enter(room, bells, false);
                const int was = g.enemy[i].damage;
                for (int set = 0; set < SETS; set++) {
                    static const int defense[SETS] = { 0, 13, 24, 62 };
                    const int right = was >= defense[set] && was ? was - defense[set] : 4, old = cost(i, set, false);
                    if (old || now[set]) check(old == right, "the original's harm with the switch off", room, bells, type);
                    if (!tower) check(now[set] == old, "the same outside the towers", room, bells, type);
                }
                if (!tower || !now[0]) continue;
                check(now[0] >= now[1] && now[1] > now[2] && now[2] > now[3], "better armor helps", room, bells, type);
                check(now[3] == (harm + 1) / 2, "the best set halves it", room, bells, type);
                check(type == KIND_SHOT || is_boss_shot(type) ? raised == 0 : raised * 2 < now[3] + 2, "the raised shield helps", room, bells, type);
                if (is_boss(type)) check(now[3] * 8 >= FULL && now[3] * 4 < FULL, "a boss kills in 5 to 8 hits", room, bells, type);
                else if (!guard && !is_boss_shot(type) && type != KIND_SHOT && type != 0x4E && type != 0x4F) {
                    const int s = size_of(type);
                    if (now[3] < least[s]) least[s] = now[3];
                    if (now[3] > most[s]) most[s] = now[3];
                }
                if (list && !listed[type][harm]) printf("kind %02X%s, %s, %d bells: none %d, first %d, second %d, best %d, best raised %d; %d hits for %d\n", (unsigned)type,
                    is_boss(type) ? " boss" : is_boss_shot(type) ? " boss's shot" : guard ? " guard" : "", area_name[area], bells, now[0], now[1], now[2], now[3], raised, (FULL + now[3] - 1) / now[3], FULL);
                listed[type][harm] = true;
            }
        }
    printf("best set: small %d-%d, middling %d-%d, tall and large %d-%d\n", least[0], most[0], least[1], most[1], least[2], most[2]);
    check(most[0] < least[1] && most[1] < least[2], "harm by size", 0, 0, 0);
    check(least[1] * 20 >= FULL && most[1] * 15 < FULL + most[1], "middling ones kill in 15 to 20 hits", 0, 0, 0);
    printf("%d hits, %d problems\n", hits, problems);
    return problems != 0;
}
