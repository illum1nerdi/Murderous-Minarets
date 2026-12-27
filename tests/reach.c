/* Walks the prince everywhere he can go and checks the map against it: he must be
 * able to stand on every screen it shows and use every opening it draws.
 *
 * usage: reach ROM */
#include "game/game.h"
#include "game/world.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STRIDE = 10, SPOT = 4, DOWN = ROOM_SCREENS * SCREEN_ROWS * 8 / SPOT, ACROSS = ROOM_WIDTH / SPOT };
enum { WARPS_MAX = 256, GATE_SPAWN = 0x6B };

/* A Game without its room, which stays loaded. */
enum { AFTER = offsetof(Game, room) + sizeof(Room), STATE = sizeof(Game) - AFTER };
typedef struct { uint8_t bytes[STATE]; } State;

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game game;
static bool stood[ROOM_COUNT][DOWN][ACROSS];
static bool crossed[ROOM_COUNT][ROOM_SCREENS][ROOM_SCREENS], left[ROOM_COUNT][ROOM_SCREENS][ROOM_COUNT];
static uint8_t reached[ROOM_COUNT];
static Warp warps[WARPS_MAX];
static State queue[DOWN * ACROSS];
static int warp_count, failures;

static void add_warp(Warp warp) {
    for (int i = 0; i < warp_count; i++)
        if (memcmp(&warps[i], &warp, sizeof warp) == 0) return;
    if (warp_count == WARPS_MAX) abort();
    warps[warp_count++] = warp;
}

static State save(void) {
    State state;
    memcpy(state.bytes, (uint8_t *)&game + AFTER, STATE);
    return state;
}

static void restore(const State *state) {
    memcpy((uint8_t *)&game + AFTER, state->bytes, STATE);
}

/* Whether this is the first time the prince is here, to within a few pixels. */
static bool new_spot(void) {
    const bool tall = game.room.mode == MODE_TALL;
    const int x = game.x + (tall ? 0 : game.screen * 256 + game.scroll);
    const int y = tall ? (game.screen + 1) * SCREEN_ROWS * 8 + 239 - game.y - game.scroll : game.y;
    bool *spot = &stood[game.room.id][y / SPOT % DOWN][x / SPOT % ACROSS];
    const bool first = !*spot;
    *spot = true;
    return first;
}

/* A step in peace: with enemies about he would be pushed back or killed, and a treasure
 * would make him stop. The last bosses count as beaten, which opens the way on. */
static void step(uint8_t buttons) {
    for (int i = 0; i < ENEMY_MAX; i++) game.enemy[i].built = false;
    if (game.room.id >= ROOM_LAST_BOSSES && game.room.id < ROOM_LAST) game.enemy[0].gone = true;
    game_step(&game, &rom, buttons);
}

static void explore(Warp warp) {
    static const uint8_t held[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_UP | BTN_RIGHT, BTN_DOWN | BTN_LEFT, BTN_DOWN | BTN_RIGHT };
    const int room = warp.room;
    int head = 0, tail = 0;
    game_start(&game, &rom);
    game_enter(&game, &rom, warp);
    step(0); /* the first step in a room goes unused */
    reached[room] |= (uint8_t)(1 << game.map.screen);
    if (new_spot()) queue[tail++] = save();
    while (head < tail) {
        const State from = queue[head++];
        for (size_t way = 0; way < sizeof held; way++) {
            restore(&from);
            for (int i = 0; i < STRIDE && game.leaving == LEAVE_NO; i++) {
                const int screen = game.map.screen;
                step(held[way]);
                reached[room] |= (uint8_t)(1 << game.map.screen);
                crossed[room][screen][game.map.screen] = true;
            }
            if (game.leaving == LEAVE_PLUNGE) continue; /* off a deadly edge: no way to anywhere */
            if (game.leaving != LEAVE_NO) {
                left[room][game.map.screen][game.warp.room] = true;
                add_warp(game.warp);
            } else if (new_spot()) {
                queue[tail++] = save();
            }
        }
    }
}

static bool walked_out(int room, int screen, int side) {
    for (int i = 0; i < world_way_count; i++) {
        const Way *way = &world_ways[i];
        if (way->room == room && way->screen == screen && way->side == side && left[room][screen][way->to]) return true;
        /* A one-way door is drawn on its far side too. */
        if (way->to == room && way->to_screen == screen && (way->side + 2) % SIDES == side && left[way->room][way->screen][room]) return true;
    }
    return false;
}

static void fail(int room, int screen, int side, const char *what) {
    static const char *const names[SIDES] = { "up", "right", "down", "left" };
    printf("FAIL room %02X screen %d, %s: %s\n", room, screen, names[side], what);
    failures++;
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: reach ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    add_warp((Warp){ .mode = MODE_WIDE, .room = ROOM_START });
    add_warp((Warp){ .mode = MODE_TALL, .room = 0x39, .spawn = GATE_SPAWN }); /* its gate opens when the bells are burned */
    for (int i = 0; i < warp_count; i++) explore(warps[i]);

    int squares = 0, openings = 0;
    for (int room = 0; room < ROOM_COUNT; room++) {
        for (int sheet = 0; sheet <= SHEET_LAST_TOWER; sheet++) {
            const Map map = { .room = (uint8_t)room, .sheet = (uint8_t)sheet };
            for (int screen = 0; screen < ROOM_SCREENS; screen++) {
                const MapPlace at = map_place(&map, room, screen);
                const MapSquare here = map_square(at);
                if (at.sheet != sheet || here.room != map_original(room) || here.screen != screen) continue;
                squares++;
                if (!(reached[room] >> screen & 1)) printf("FAIL room %02X screen %d is out of reach\n", room, screen), failures++;
                for (int side = 0; side < SIDES; side++) {
                    const MapSquare next = map_square(map_beside(at, side));
                    if (next.room == here.room) {
                        const bool open = !map_wall(at, side), walked = crossed[room][screen][next.screen];
                        openings += open;
                        if (open != walked) fail(room, screen, side, walked ? "drawn shut but he can walk through" : "drawn open but he cannot walk through");
                    }
                    if (!map_door(&map, at, side)) continue;
                    openings++;
                    if (!walked_out(room, screen, side)) fail(room, screen, side, "a door he cannot use");
                }
            }
        }
    }
    printf("%d screens, %d openings, %d problems\n", squares, openings, failures);
    return failures > 0;
}
