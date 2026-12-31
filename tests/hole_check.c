/* The holes that mark the dungeon entrances: that all ten show from the start and are where
 * he falls, and that he can go everywhere without falling into one,
 * also when he is hit beside it.
 *
 * usage: hole_check ROM [FOLDER]   FOLDER gets a picture of each, as he sees it from close by */
#include "game/colors.h"
#include "game/game.h"
#include "game/maze.h"
#include "game/render.h"
#include "game/world.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STRIDE = 10, SPOT = 4, DOWN = ROOM_SCREENS * SCREEN_ROWS * 8 / SPOT, ACROSS = ROOM_WIDTH / SPOT, WARPS_MAX = 256 };
enum { AFTER = offsetof(Game, room) + sizeof(Room), STATE = sizeof(Game) - AFTER };
typedef struct { uint8_t bytes[STATE]; } State;

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Color view[VIEW_H][VIEW_W];
static Rom rom;
static Game g;
static bool stood[ROOM_COUNT][DOWN][ACROSS];
static uint8_t reached[2][ROOM_COUNT];
static bool went[2][ROOM_COUNT][ROOM_COUNT];
static Warp warps[WARPS_MAX];
static State queue[DOWN * ACROSS];
static int warp_count, problems;

static void fail(int dungeon, const char *what) { problems++, printf("FAIL dungeon %d: %s\n", dungeon + 1, what); }

static void step(uint8_t buttons) {
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].built = false;
    if (g.room.id >= ROOM_LAST_BOSSES && g.room.id < ROOM_LAST) g.enemy[0].gone = true;
    game_step(&g, &rom, buttons);
}

static void add_warp(Warp warp) {
    for (int i = 0; i < warp_count; i++)
        if (memcmp(&warps[i], &warp, sizeof warp) == 0) return;
    if (warp_count == WARPS_MAX) abort();
    warps[warp_count++] = warp;
}

static State save(void) {
    State state;
    memcpy(state.bytes, (uint8_t *)&g + AFTER, STATE);
    return state;
}

static void restore(const State *state) { memcpy((uint8_t *)&g + AFTER, state->bytes, STATE); }

static bool new_spot(void) {
    const bool tall = g.room.mode == MODE_TALL;
    const int x = g.x + (tall ? 0 : g.screen * 256 + g.scroll);
    const int y = tall ? (g.screen + 1) * SCREEN_ROWS * 8 + 239 - g.y - g.scroll : g.y;
    bool *spot = &stood[g.room.id][y / SPOT % DOWN][x / SPOT % ACROSS];
    const bool first = !*spot;
    *spot = true;
    return first;
}

/* Walks everywhere from where this puts him, as tests/reach.c does. */
static void explore(Warp warp, int falls) {
    static const uint8_t held[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_UP | BTN_RIGHT, BTN_DOWN | BTN_LEFT, BTN_DOWN | BTN_RIGHT };
    int head = 0, tail = 0;
    game_start(&g, &rom);
    game_enter(&g, &rom, warp);
    step(0);
    reached[falls][warp.room] |= (uint8_t)(1 << g.map.screen);
    if (new_spot()) queue[tail++] = save();
    while (head < tail) {
        const State from = queue[head++];
        for (size_t way = 0; way < sizeof held; way++) {
            restore(&from);
            for (int i = 0; i < STRIDE && g.leaving == LEAVE_NO; i++) {
                step(held[way]);
                reached[falls][warp.room] |= (uint8_t)(1 << g.map.screen);
            }
            if (g.leaving == LEAVE_PLUNGE) continue;
            if (g.leaving != LEAVE_NO) {
                if (g.warp.room == ROOM_MAZE && warp.room != ROOM_MAZE && !falls) continue;
                went[falls][warp.room][g.warp.room] = true;
                add_warp(g.warp);
            } else if (new_spot()) queue[tail++] = save();
        }
    }
}

/* How far his feet are from the hole, in dots, or -1 on another screen's far side. */
static int distance(const Way *way) {
    const int x = g.screen * 256 + g.scroll + g.x + 4, y = g.y + 8;
    const int left = way->screen * 256 + way->col * 8, top = way->row * 8;
    const int dx = x + 8 < left ? left - x - 8 : x > left + 15 ? x - left - 15 : 0;
    const int dy = y + 8 < top ? top - y - 8 : y > top + 15 ? y - top - 15 : 0;
    return dx > dy ? dx : dy;
}

/* Where he arrives in the rooms with a hole, and whether walking straight on from there drops him in. */
static void arrivals(void) {
    static const struct { uint8_t held; const char *name; } ways[4] = { { BTN_UP, "up" }, { BTN_DOWN, "down" }, { BTN_LEFT, "left" }, { BTN_RIGHT, "right" } };
    for (int i = 0; i < DUNGEON_COUNT; i++) {
        const Way *way = dungeon_entrance(i);
        int nearest = 9999;
        for (int w = 0; w < warp_count; w++) {
            if (warps[w].room != way->room) continue;
            for (int k = 0; k < 4; k++) {
                game_start(&g, &rom);
                game_enter(&g, &rom, warps[w]);
                step(0);
                for (int n = 0; n < 600 && g.arriving; n++) step(0);
                const int far = distance(way);
                if (far < nearest) nearest = far;
                int steps = 0;
                while (steps < 600 && g.leaving == LEAVE_NO) step(ways[k].held), steps++;
                if (g.leaving != LEAVE_NO && g.leaving != LEAVE_PLUNGE && g.warp.room == ROOM_MAZE)
                    printf("dungeon %d: arriving %d dots away on screen %d, he falls in after %d steps %s\n", i + 1, far, warps[w].screen, steps, ways[k].name);
            }
        }
        printf("dungeon %d: room %02X screen %d, nearest arrival %d dots away\n", i + 1, way->room, way->screen, nearest);
        if (nearest < 8) fail(i, "he arrives beside the hole");
    }
}

static int black(const Way *way) {
    const int left = way->screen * 256 + way->col * 8 - g.screen * 256 - g.scroll;
    int n = 0;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) n += left + x >= 0 && left + x < VIEW_W && view[way->row * 8 + y][left + x] == 0x0F;
    return n;
}

static void picture(const char *folder, int dungeon) {
    char name[600];
    snprintf(name, sizeof name, "%s/hole%02d.ppm", folder, dungeon + 1);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P6 %d %d 255\n", VIEW_W, VIEW_H);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            const uint32_t c = nes_color[view[y][x] & 63];
            fputc(c >> 16 & 255, f), fputc(c >> 8 & 255, f), fputc(c & 255, f);
        }
    fclose(f);
}

/* The hole is drawn in a new game, only with both switches, and touches exactly what drops him. */
static void drawn(const char *folder) {
    enum { CIRCLE = 208 }; /* dots in the drawn circle */
    for (int i = 0; i < DUNGEON_COUNT; i++) {
        const Way *way = dungeon_entrance(i);
        for (int art = 0; art < 2; art++) {
            for (int state = 0; state < 4; state++) { /* new game, only found ones and not found, only found ones and found, no holes */
                game_start(&g, &rom);
                g.new_art = art;
                game_enter(&g, &rom, (Warp){ .mode = MODE_WIDE, .room = way->room, .screen = way->screen });
                change_set(&g, CHANGE_ALL_HOLES, state == 0 || state == 3);
                change_set(&g, CHANGE_HOLES, state != 3);
                if (state == 2) g.map.entrances |= (uint16_t)(1 << i);
                g.arriving = 0;
                g.fade = 0;
                g.x = 8;
                g.y = 0xB8;
                memset(view, 0, sizeof view);
                render_entrances(&g, view);
                const bool shown = black(way) == CIRCLE;
                if (shown != (state == 0 || state == 2)) fail(i, shown ? "a hole that should not show" : "no hole");
                if (state == 0 && art && folder) {
                    render_game(&g, &rom, view);
                    picture(folder, i);
                }
                if (state == 0 && map_entrance(&g.map, (MapSquare){ way->room, way->screen }) >= 0) fail(i, "the map marks it before he has found it");
            }
        }
        const Room *room = &g.room;
        for (int row = 0; row < SCREEN_ROWS; row++)
            for (int col = 0; col < 32 * world_screens(way->room); col++) {
                const bool drops = room->terrain[room->tile[row][col]] == way->exit;
                const bool in = row >= way->row && row < way->row + 2 && col >= way->screen * 32 + way->col && col < way->screen * 32 + way->col + 2;
                if (in && !drops) fail(i, "a part of the hole does not drop him");
            }
    }
}

/* Hits near each hole, from every side and with every button held: how many throw him in. */
static int knocked_in(bool stop, bool half) {
    static const uint8_t held[] = { 0, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_UP | BTN_RIGHT, BTN_DOWN | BTN_LEFT, BTN_DOWN | BTN_RIGHT };
    int in = 0;
    for (int i = 0; i < DUNGEON_COUNT; i++) {
        const Way *way = dungeon_entrance(i);
        const int left = way->screen * 256 + way->col * 8, view_at = left > 120 ? left - 120 : 0;
        game_start(&g, &rom);
        change_set(&g, CHANGE_HOLE_STOP, stop);
        change_set(&g, CHANGE_KNOCKBACK, half);
        game_enter(&g, &rom, (Warp){ .mode = MODE_WIDE, .room = way->room, .screen = way->screen });
        for (int n = 0; n < 600 && g.arriving; n++) step(0);
        g.screen = (uint8_t)(view_at >> 8); /* the hole well inside the picture */
        g.scroll = (uint8_t)view_at;
        g.leaving = LEAVE_NO;
        const State from = save();
        for (int dy = -40; dy <= 40; dy++)
            for (int dx = -40; dx <= 40; dx++)
                for (size_t k = 0; k < sizeof held; k++) {
                    restore(&from);
                    g.x = (uint8_t)(left - view_at + dx);
                    g.y = (uint8_t)(way->row * 8 - 8 + dy);
                    bool clear = true;
                    for (int corner = 0; corner < 4; corner++) {
                        const int tile = game_tile_under(&g, corner);
                        clear = clear && tile >= 0 && (g.room.terrain[tile] == TERRAIN_FLOOR || g.room.terrain[tile] == TERRAIN_SLOW);
                    }
                    if (!clear) continue;
                    g.hurt = 1;
                    g.hurt_buttons = held[k];
                    for (int n = 0; n < 60 && g.leaving == LEAVE_NO; n++) step(0);
                    in += g.leaving != LEAVE_NO && g.leaving != LEAVE_PLUNGE && g.warp.room == ROOM_MAZE;
                }
    }
    return in;
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: hole_check ROM [FOLDER]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    drawn(argc > 2 ? argv[2] : NULL);
    for (int falls = 1; falls >= 0; falls--) {
        memset(stood, 0, sizeof stood);
        warp_count = 0;
        add_warp((Warp){ .mode = MODE_WIDE, .room = ROOM_START });
        for (int i = 0; i < warp_count; i++) explore(warps[i], falls);
    }
    for (int room = 0; room < ROOM_COUNT; room++) {
        const int missed = reached[1][room] & ~reached[0][room];
        if (missed && room != ROOM_MAZE && room != ROOM_MAZE_SHOP) printf("FAIL room %02X, screens %02X: only through a dungeon\n", room, missed), problems++;
        for (int to = 0; to < ROOM_COUNT; to++)
            if (went[1][room][to] && !went[0][room][to] && room != ROOM_MAZE && room != ROOM_MAZE_SHOP && to != ROOM_MAZE)
                printf("FAIL from room %02X to %02X: only through a dungeon\n", room, to), problems++;
    }
    arrivals();
    for (int half = 0; half < 2; half++) {
        const int without = knocked_in(false, half), with = knocked_in(true, half);
        printf("%s knockback: %d hits throw him in, %d with holestop\n", half ? "half" : "full", without, with);
        if (with || !without) problems++, printf("FAIL hits and holes\n");
    }
    printf("%d problems\n", problems);
    return problems > 0;
}
