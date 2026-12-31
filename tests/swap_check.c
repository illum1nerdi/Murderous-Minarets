/* Goes to every room, at every number of bells that brings other enemies, and every dungeon
 * cell the prince can walk to. Counts the colors of each enemy there, which must be those
 * in src/game/enemy_swap.c, and checks that none blends into its floor once it is swapped.
 * With "list", prints each swap; with "shares", the table for enemy_swap.c.
 * Usage: swap_check ROM [list|shares] */
#include "game/bosses.h"
#include "game/enemy_swap.h"
#include "game/links.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

enum { LINKS = 0x55, STEPS = 600, EVERY = 25, CELL_STEPS = 150, KINDS = 256, PLACES_MOST = 4000, SHOTS = 0x32, HOLY_FLAME = 0x06, NEAR = 6 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static long dots[KINDS][2][SWAP_CODES];

/* Each kind on each set of floors, once. */
typedef struct { uint8_t kind, dungeon, floor_count, floors[FLOOR_COLORS], layers[3][3], room, swapped, worn[3][3]; } Meeting;
static Meeting met[PLACES_MOST];
static int meetings;

static void remember(int kind, bool dungeon) {
    Meeting m = { .kind = (uint8_t)kind, .dungeon = dungeon, .room = (uint8_t)g.room.id };
    m.floor_count = (uint8_t)enemy_floors(&g, m.floors);
    art_creature_layers(&g, kind, false, m.layers);
    const Swap swap = enemy_swap(&g, kind);
    uint8_t from[3][3];
    art_creature_layers(&g, kind, swap.swapped, from);
    for (int i = 0; i < 3; i++) memcpy(m.worn[i], from[swap.layer[i]], 3);
    m.swapped = swap.swapped;
    for (int i = 0; i < meetings; i++) if (!memcmp(&met[i], &m, sizeof m)) return;
    if (meetings < PLACES_MOST) met[meetings++] = m;
}

static void look(void) {
    const bool dungeon = art_dyed(&g);
    for (int i = 0; i < ENEMY_MAX; i++) {
        const Enemy *e = &g.enemy[i];
        int kind;
        if (!e->built || e->hidden || e->slain || e->type >= KIND_BELL || e->type == KIND_NONE || is_boss(g.enemy[0].type)) continue;
        const Picture *p = art_creature_paint(&g, &rom, e, &kind);
        if (!p || kind == SHOTS || kind == HOLY_FLAME) continue;
        for (int y = 0; y < p->h; y++)
            for (int x = 0; x < p->w; x++) if (p->dot[y][x]) dots[kind][dungeon][p->dot[y][x] - 1]++;
        remember(kind, dungeon);
    }
}

static void stay(Warp warp, int bells, int screen, int steps) {
    memset(&g, 0, sizeof g);
    g.new_art = true;
    game_start(&g, &rom);
    g.bells_taken = (uint8_t)((1 << bells) - 1);
    game_enter(&g, &rom, warp);
    if (screen >= 0) g.screen = (uint8_t)screen, g.scroll = 0;
    for (int i = 1; i <= steps && g.leaving == LEAVE_NO; i++) {
        g.hp = g.hp_max;
        g.hit_safe = HIT_SAFE;
        game_step(&g, &rom, 0);
        if (i % EVERY == 0) look();
    }
}

static int percent(int kind, int dungeon, int code) {
    long all = 0;
    for (int i = 0; i < SWAP_CODES; i++) all += dots[kind][dungeon][i];
    return all ? (int)((dots[kind][dungeon][code] * 100 + all / 2) / all) : 0;
}

int main(int argc, char **argv) {
    FILE *f = argc >= 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: swap_check ROM [list|shares]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    const bool list = argc > 2 && !strcmp(argv[2], "list");
    static const int bells[] = { 0, 3, 5 };
    for (int b = 0; b < 3; b++) {
        bool seen[ROOM_COUNT] = { false };
        for (int link = 0; link < LINKS; link++) {
            const Warp warp = link_record(&rom, link);
            if (warp.room >= ROOM_COUNT || warp.room == ROOM_MAZE || seen[warp.room]) continue;
            seen[warp.room] = true;
            const int screens = warp.mode == MODE_SINGLE ? 1 : world_screens(warp.room);
            for (int s = 0; s < screens; s++) stay(warp, bells[b], screens > 1 ? s : -1, STEPS);
        }
    }
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        uint8_t reach[MAZE_CELLS / 8] = { 0 };
        dungeon_load(&dungeon, &rom, d, true);
        maze_reach(dungeon.maze, dungeon.start, reach);
        for (int cell = 0; cell < MAZE_CELLS; cell++)
            if (reach[cell / 8] >> (cell % 8) & 1)
                stay((Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = (uint8_t)cell, .x = 0x78, .y = 0x87 }, 0, -1, CELL_STEPS);
    }
    if (argc > 2 && !strcmp(argv[2], "shares")) {
        for (int k = 0; k < KINDS; k++) {
            if (!enemy_has_paint(k)) continue;
            int any = 0;
            for (int d = 0; d < 2; d++) for (int c = 0; c < SWAP_CODES; c++) any |= percent(k, d, c);
            if (!any) continue;
            printf("    { 0x%02X, {", (unsigned)k);
            for (int d = 0; d < 2; d++) {
                printf(" {");
                for (int c = 0; c < SWAP_CODES; c++) printf(" %d%s", percent(k, d, c), c < SWAP_CODES - 1 ? "," : " }");
                printf(d ? " } },\n" : ",");
            }
        }
        return 0;
    }
    int swaps = 0, blend = 0, wrong = 0;
    for (int i = 0; i < meetings; i++) {
        const Meeting *m = &met[i];
        const int before = enemy_stands_out(m->kind, m->dungeon, m->layers, m->floors, m->floor_count), after = enemy_stands_out(m->kind, m->dungeon, m->worn, m->floors, m->floor_count);
        const bool swapped = m->swapped;
        swaps += swapped;
        blend += after < SWAP_BELOW;
        if (!list && after >= SWAP_BELOW) continue;
        printf("kind %02X%s in room %02X, floor", m->kind, m->dungeon ? " in color" : "", m->room);
        for (int k = 0; k < m->floor_count; k++) printf(" %02X", m->floors[k]);
        printf(": %d", before);
        if (swapped) printf(", wears %02X %02X %02X, %02X %02X %02X, %02X %02X %02X: %d", m->worn[0][0], m->worn[0][1], m->worn[0][2], m->worn[1][0], m->worn[1][1], m->worn[1][2], m->worn[2][0], m->worn[2][1], m->worn[2][2], after);
        puts("");
    }
    for (int k = 0; k < KINDS; k++)
        for (int d = 0; d < 2; d++)
            for (int c = 0; c < SWAP_CODES && enemy_share(k, d); c++) {
                const int off = percent(k, d, c) - enemy_share(k, d)[c];
                wrong += off > NEAR || off < -NEAR;
            }
    printf("%d meetings of enemy and floor, %d swapped, %d still blend in, %d shares off\n", meetings, swaps, blend, wrong);
    return wrong || blend || !swaps;
}
