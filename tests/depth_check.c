/* Where enemies stand on the floor: whom they hit from where, what his sword meets, and who is
 * drawn in front. And the case it was made for: coming into a dungeon room from the north with a
 * ball bouncing in the middle.
 *
 * usage: depth_check ROM */
#include "game/game.h"
#include "game/depth.h"
#include "game/render.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

enum { BALL = 0x00, WALKER = 0x05, CHAIN = 0x1C, GATE = 0x29, SWINGER = 7, X = 0x78, Y = 0x90 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Color with[VIEW_H][VIEW_W], without[VIEW_H][VIEW_W];
static WidePicture wide;
static Rom rom;
static Game g;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

/* The first hall with nobody in it, and him in the middle. */
static void ready(bool depth) {
    memset(&g, 0, sizeof g);
    game_start(&g, &rom);
    change_defaults(&g);
    change_set(&g, CHANGE_DEPTH, depth);
    for (int i = 0; i < 3; i++) game_step(&g, &rom, 0);
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].built = false;
    g.x = X;
    g.y = Y;
}

static Enemy *put(int i, int type, int x, int y) {
    g.enemy[i] = (Enemy){ .type = (uint8_t)type, .built = true, .damage = 5, .hp = 200, .twin = -1, .body = -1, .frame = 0x17,
                          .x = (uint8_t)x, .y = (uint8_t)y, .view_x = (int16_t)x, .view_y = (uint8_t)y };
    return &g.enemy[i];
}

static void put_tall(int x, int y) {
    put(0, 0x0C, x, y)->twin = 11;
    put(11, KIND_NONE, x, y - 16)->twin = 0;
}

static bool hits(void) {
    g.hurt = g.hit_safe = 0;
    enemies_touch(&g);
    return g.hurt != 0;
}

/* Whether a sword that is y down the view strikes anyone. */
static bool meets(int y) {
    g.sword = (Sword){ .active = true, .x = X, .y = (uint8_t)y };
    enemies_struck(&g, &rom);
    const bool struck = !g.sword.active;
    g.sword.active = false;
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].stun = 0;
    return struck;
}

/* Which lines he can stand on, from the enemy's own, and be hit. */
static void range(bool (*touched)(int), int *from, int *to) {
    *from = 99, *to = -99;
    for (int d = -48; d <= 48; d++)
        if (touched(Y + d)) {
            if (d < *from) *from = d;
            if (d > *to) *to = d;
        }
}

static bool hits_at(int y) {
    g.y = (uint8_t)y;
    return hits();
}

static void footprints(void) {
    static const struct { const char *name; bool tall, depth; int from, to; } cases[] = {
        { "small, as in the original", false, false, -7, 8 }, { "small", false, true, -7, 8 },
        { "tall, as in the original", true, false, -23, 8 }, { "tall", true, true, -7, 8 },
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        ready(cases[i].depth);
        if (cases[i].tall) put_tall(X, Y);
        else put(0, WALKER, X, Y);
        int from, to, sword_from, sword_to;
        range(hits_at, &from, &to);
        range(meets, &sword_from, &sword_to);
        printf("%-26s hits him from %d to %d, his sword meets it from %d to %d\n", cases[i].name, from, to, sword_from, sword_to);
        check(from == cases[i].from && to == cases[i].to, "he is hit from elsewhere");
        check(sword_from == from && sword_to == to, "the sword doesn't reach as far as the enemy does");
    }
    /* There is no way around behind a gate. */
    ready(true);
    put(14, GATE, X, Y)->body = 14;
    put(15, KIND_NONE, X, Y - 16)->body = 14;
    check(hits_at(Y - 16), "he can slip past a gate post");
}

/* A ball all through its bounce. */
static void bounce(void) {
    ready(true);
    Enemy *e = put(0, BALL, X, Y);
    int top = 0, under = 0, hit = 0, behind = 0, seen = 0;
    for (int i = 0; i < 54 * 4 * 3; i++) {
        g.clock++;
        enemies_move(&g, &rom);
        enemies_settle(&g, &rom);
        check(e->view_y + depth_height(&g, e) == Y, "the ball's footprint leaves its spot");
        check(depth_foot(&g, e) == Y + 16, "the ball's depth changes as it bounces");
        if (e->height > top) top = e->height;
        if (hits_at(Y)) hit++;
        else under++;
        behind += hits_at(Y - 12);
        change_set(&g, CHANGE_DEPTH, false);
        seen += hits_at(Y - 12);
        change_set(&g, CHANGE_DEPTH, true);
    }
    printf("the ball rises %d; on its spot it hits him in %d steps and is over his head in %d; 12 behind it in %d (%d without depth)\n", top, hit, under, behind, seen);
    check(top == 44 && hit && under && !behind && seen, "the ball's bounce");

    /* What a ball leaves that was struck in the air falls to the floor. */
    while (e->height < 30) g.clock++, enemies_move(&g, &rom), enemies_settle(&g, &rom);
    e->slain = true;
    g.x = X - 32;
    g.y = Y;
    for (int i = 0; i < 40; i++) enemies_settle(&g, &rom);
    check(e->drop && e->view_y > Y - 8 && e->view_y < Y + 8, "its coin hangs in the air");
}

/* Into every cell with a ball, by the door in the north, as far as he walks before he stops. */
static void from_the_north(bool depth, int *hit, int *walks) {
    *hit = *walks = 0;
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        uint8_t reach[MAZE_CELLS / 8];
        dungeon_load(&dungeon, &rom, d, true);
        maze_reach(dungeon.maze, dungeon.start, reach);
        for (int cell = 0; cell < MAZE_CELLS; cell++) {
            const MazeEnemies all = maze_enemies(&rom, dungeon.maze, (uint8_t)cell);
            if (!(reach[cell / 8] >> cell % 8 & 1) || all.type != BALL || all.count != 1 || !maze_cell(dungeon.maze, (uint8_t)cell).open[SIDE_UP]) continue;
            for (int far = 0; far <= 60; far += 4) {
                memset(&g, 0, sizeof g);
                g.seed = (uint32_t)(cell * 64 + far + 1);
                game_start(&g, &rom);
                change_defaults(&g);
                change_set(&g, CHANGE_DEPTH, depth);
                change_set(&g, CHANGE_CLEAR_DOORS, false); /* which would put the ball elsewhere, */
                change_set(&g, CHANGE_ASLEEP, false);      /* or keep it from hitting him */
                game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = maze_neighbor((uint8_t)cell, SIDE_UP), .x = X, .y = 0xA0, .face_out = true });
                for (int i = 0; i < 300 && g.map.cell != cell; i++) {
                    enemies_clear(&g);
                    game_step(&g, &rom, BTN_DOWN);
                }
                if (g.map.cell != cell) continue;
                ++*walks;
                bool was = false;
                for (int i = 0; i < 60 && g.map.cell == cell; i++) {
                    game_step(&g, &rom, i < far ? BTN_DOWN : 0);
                    was |= g.hurt != 0;
                }
                *hit += was;
            }
        }
    }
}

/* The chain: its foot is where it stands, and the ball that swings around it goes over his head. */
static void chain(void) {
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, d, true);
        for (int cell = 0; cell < MAZE_CELLS; cell++) {
            if (maze_enemies(&rom, dungeon.maze, (uint8_t)cell).type != CHAIN) continue;
            ready(true);
            game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = (uint8_t)cell, .x = 0x40, .y = Y });
            if (g.enemy[0].type != CHAIN) continue;
            g.enemy[0].stage = 1; /* it rises */
            bool behind = false, foot = false, front = false, back = false;
            for (int i = 0; i < 300; i++) {
                g.clock++;
                enemies_move(&g, &rom);
                enemies_settle(&g, &rom);
                for (int k = 0; k < 9; k++) if (k != SWINGER) check(depth_foot(&g, &g.enemy[k]) == Y + 16, "a link of the chain has left its foot");
                g.x = X;
                foot |= hits_at(Y);
                behind |= hits_at(Y - 12);
                front |= depth_foot(&g, &g.enemy[SWINGER]) > Y + 20;
                back |= depth_foot(&g, &g.enemy[SWINGER]) < Y + 12;
            }
            check(foot && !behind, "the chain hits him elsewhere than at its foot");
            check(front && back, "the swinging ball doesn't go around the chain");
            return;
        }
    }
    check(false, "no chain anywhere");
}

/* How many dots of him show with the enemy there. */
static int shows(int below, bool in_wide) {
    static Color him[VIEW_H][VIEW_W];
    put_tall(X, Y + below);
    g.enemy[0].frame = g.enemy[11].frame = g.frame_bottom;
    for (int y = 0; y < VIEW_H; y++) for (int x = 0; x < VIEW_W; x++) him[y][x] = COLOR_BLACK;
    render_prince(&g, &rom, him);
    int count = 0, left = 0;
    if (in_wide) {
        wide.w = VIEW_W + g.extra;
        render_wide(&g, &rom, &wide);
        left = -sight_left(&g);
        wide_take(&wide, left, with);
    } else {
        render_game(&g, &rom, with);
    }
    for (int y = g.y - 16; y < g.y + 16; y++) for (int x = g.x; x < g.x + 16; x++) count += him[y][x] != COLOR_BLACK && him[y][x] == with[y][x];
    return count;
}

static void drawing(void) {
    for (int look = 0; look < 6; look++) {
        ready(true);
        graphics_set(&g, (GraphicsLook)(look % 3));
        g.sixteen = look % 3 == 2;
        const bool in_wide = look >= 3;
        g.extra = in_wide ? 170 : 0;
        const int alone = shows(-40, in_wide), before = shows(-12, in_wide), behind = shows(12, in_wide);
        change_set(&g, CHANGE_DEPTH, false);
        const int original = shows(12, in_wide);
        printf("graphics %d%s: %d dots of him show alone, %d before a tall enemy, %d behind it, %d without depth\n", look % 3, in_wide ? " wide" : "", alone, before, behind, original);
        check(before == alone && original == alone && behind < alone * 3 / 4, "who is in front");
    }
    /* Off, the picture is what it was: he is over everything, and nothing has a shadow. */
    ready(false);
    put(0, BALL, X, Y - 30)->height = 30;
    render_game(&g, &rom, with);
    g.enemy[0].height = 0;
    render_game(&g, &rom, without);
    check(!memcmp(with, without, sizeof with), "a shadow with the switch off");
    change_set(&g, CHANGE_DEPTH, true);
    g.y = 0x40;
    g.enemy[0].height = 30;
    render_game(&g, &rom, with);
    check(memcmp(with, without, sizeof with) != 0, "no shadow");
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: depth_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    footprints();
    bounce();
    chain();
    drawing();
    int before, after, walks;
    from_the_north(false, &before, &walks);
    from_the_north(true, &after, &walks);
    printf("from the north into rooms with a ball in the middle, %d walks: hit in %d without depth, in %d with it\n", walks, before, after);
    check(walks && before && !after, "the ball hits him as he comes in from the north");
    puts(problems ? "FAIL" : "ok");
    return problems > 0;
}
