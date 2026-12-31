/* The ball chain of the dungeons, which in the original throws the prince back through
 * the door he comes in by. Walks him into every reachable cell that has one, through
 * every door and at every place in the doorway.
 *
 * usage: chain_check ROM */
#include "game/game.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

enum { CHAIN = 0x1C, CHAIN_LENGTH = 9, CLEAR = HURT_LENGTH, LONG = 400 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;

typedef struct {
    bool entered, rose, hit;
    bool early;  /* hit before he was clear of the doorway */
    bool thrown; /* back where he came from */
} Outcome;

static bool risen(void) { return g.enemy[CHAIN_LENGTH - 1].y != 0x90; }

/* He holds his direction all the way, and a sideways one as well once inside. */
static Outcome walk_in(int dungeon, uint8_t from, uint8_t cell, int side, int place, uint8_t aside, bool attack, bool on) {
    static const uint8_t ahead[4] = { [SIDE_UP] = BTN_DOWN, [SIDE_RIGHT] = BTN_LEFT, [SIDE_DOWN] = BTN_UP, [SIDE_LEFT] = BTN_RIGHT };
    Outcome out = { false };
    memset(&g, 0, sizeof g);
    g.seed = (uint32_t)(dungeon * 256 + cell + 1);
    game_start(&g, &rom);
    change_set(&g, CHANGE_BALL_CHAIN, on);
    const bool upright = side == SIDE_UP || side == SIDE_DOWN;
    const int x = upright ? place : side == SIDE_RIGHT ? 0x40 : 0xB8, y = !upright ? place : side == SIDE_UP ? 0xA0 : 0x90;
    game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)dungeon, .cell = from, .x = (uint8_t)x, .y = (uint8_t)y, .face_out = true });
    for (int i = 0; i < LONG && g.map.cell == from; i++) {
        enemies_clear(&g);
        game_step(&g, &rom, ahead[side]);
    }
    if (g.map.cell != cell) return out;
    out.entered = true;
    const int in_x = g.x, in_y = g.y;
    bool clear = false;
    for (int i = 0; i < LONG && g.map.cell == cell && g.room.id == ROOM_MAZE; i++) {
        g.hp = g.hp_max;
        game_step(&g, &rom, ahead[side] | aside | (attack && i >= 1 && i < 5 ? BTN_A : 0));
        if (g.map.cell != cell) break;
        if (g.x - in_x >= CLEAR || in_x - g.x >= CLEAR || g.y - in_y >= CLEAR || in_y - g.y >= CLEAR) clear = true;
        out.rose |= risen();
        out.hit |= g.hurt != 0;
        out.early |= g.hurt != 0 && !clear;
    }
    out.thrown = out.hit && g.map.cell == from;
    return out;
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: chain_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    static const char *const name[4] = { [SIDE_UP] = "north", [SIDE_RIGHT] = "east", [SIDE_DOWN] = "south", [SIDE_LEFT] = "west" };
    int problems = 0;
    for (int side = 0; side < 4; side++) {
        const bool upright = side == SIDE_UP || side == SIDE_DOWN;
        const uint8_t asides[3] = { 0, upright ? BTN_LEFT : BTN_UP, upright ? BTN_RIGHT : BTN_DOWN };
        int doors = 0, before = 0, walks = 0, rose = 0, hit = 0, early = 0, thrown = 0, idle = 0, bold = 0;
        for (int d = 0; d < DUNGEON_COUNT; d++) {
            Dungeon dungeon;
            uint8_t reach[MAZE_CELLS / 8];
            dungeon_load(&dungeon, &rom, d, true);
            maze_reach(dungeon.maze, dungeon.start, reach);
            for (int cell = 0; cell < MAZE_CELLS; cell++) {
                if (!(reach[cell / 8] >> cell % 8 & 1) || maze_enemies(&rom, dungeon.maze, (uint8_t)cell).type != CHAIN) continue;
                if (!maze_cell(dungeon.maze, (uint8_t)cell).open[side]) continue;
                const uint8_t from = maze_neighbor((uint8_t)cell, side);
                bool threw = false;
                doors++;
                for (int place = 0x60; place < 0xA0; place++) {
                    threw |= walk_in(d, from, (uint8_t)cell, side, place, 0, false, false).thrown;
                    for (int a = 0; a < 3; a++) {
                        const Outcome out = walk_in(d, from, (uint8_t)cell, side, place, asides[a], false, true);
                        walks += out.entered;
                        rose += out.rose;
                        hit += out.hit;
                        early += out.early;
                        thrown += out.thrown;
                    }
                }
                before += threw;
                /* One blow from the doorway must wake it. It must not throw him out then either. */
                if (side == SIDE_UP) {
                    const Outcome out = walk_in(d, from, (uint8_t)cell, side, 0x78, 0, true, true);
                    idle += !out.rose;
                    bold += out.thrown;
                }
            }
        }
        printf("%-5s %d doors: thrown back at %d without the change; with it, in %d walks it rose in %d, hit him in %d, too early in %d, threw him back in %d\n",
               name[side], doors, before, walks, rose, hit, early, thrown);
        if (side == SIDE_UP) printf("      struck from the doorway it rose at %d of them, and threw him back at %d\n", doors - idle, bold);
        problems += early + thrown + idle + bold + (walks == 0);
    }
    puts(problems ? "FAIL" : "ok");
    return problems > 0;
}
