/* Walks the prince off every deadly edge he can reach, and checks that the fall costs him
 * 15 health and puts him back on safe ground nearby; that it kills him if he has no more;
 * and what the Red Necklace and the switch do about it.
 *
 * usage: fall_check ROM */
#include "game/game.h"
#include "game/links.h"
#include "game/world.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STRIDE = 10, SPOT = 4, DOWN = SCREEN_ROWS * 8 / SPOT, ACROSS = ROOM_WIDTH / SPOT };
enum { AFTER = offsetof(Game, room) + sizeof(Room), STATE = sizeof(Game) - AFTER }; /* a Game without its room */

typedef struct { uint8_t bytes[STATE]; } State;

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static bool stood[DOWN][ACROSS];
static State queue[DOWN * ACROSS];
static bool look_ahead;
static int problems, falls, far_back;

static void check(bool ok, const char *what) {
    if (ok) return;
    if (problems < 20) printf("FAIL %s (room %02X at %d,%d screen %d)\n", what, g.room.id, g.x, g.y, g.screen);
    problems++;
}

static State save(void) {
    State state;
    memcpy(state.bytes, (uint8_t *)&g + AFTER, STATE);
    return state;
}

static void restore(const State *state) { memcpy((uint8_t *)&g + AFTER, state->bytes, STATE); }

static int across(void) { return (g.screen * 256 + g.scroll + g.x) % ROOM_WIDTH; }

static bool new_spot(void) {
    bool *spot = &stood[g.y / SPOT % DOWN][across() / SPOT % ACROSS];
    const bool first = !*spot;
    *spot = true;
    return first;
}

static void step(uint8_t buttons) {
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].built = false;
    game_step(&g, &rom, buttons);
}

static void plunge(void) {
    for (int i = 0; i < 300 && g.leaving == LEAVE_PLUNGE; i++) step(0);
}

/* The switches: the original's deadly fall, and no safe time after ours. */
static void check_switches(void) {
    const State edge = save();
    g.hp = g.hp_max = 100;
    change_set(&g, CHANGE_FALL, false);
    plunge();
    check(g.leaving == LEAVE_DEAD, "the original's fall kills him");
    restore(&edge);
    g.hp = g.hp_max = 100;
    g.inv.defense = 50;
    g.hurt = 1;
    change_set(&g, CHANGE_SAFE_TIME, false);
    plunge();
    check(g.leaving == LEAVE_NO && g.hp == 100 - FALL_HARM && !g.hit_safe && !g.hurt, "without safe time, thrown off in armor");
    restore(&edge);
}

/* He is going over the edge, last seen on his feet at x. */
static void fall_here(int x, int y, uint8_t held) {
    const State edge = save();
    const int room = g.room.id;
    if (falls++ == 0) check_switches();
    g.hp = g.hp_max = 100;
    plunge();
    check(g.leaving == LEAVE_NO && g.room.id == room, "back in the same room");
    check(g.hp == 100 - FALL_HARM, "15 health");
    check(g.hit_safe == HIT_SAFE && !g.hurt, "safe for a second and a half");
    int far = abs(across() - x);
    if (far > ROOM_WIDTH / 2) far = ROOM_WIDTH - far;
    if (abs(g.y - y) > far) far = abs(g.y - y);
    if (far > 40) far_back++;
    /* He doesn't fall again by standing there, nor by a few steps the same way. */
    const int back = across(), row = g.y;
    for (int i = 0; i < 60; i++) step(0);
    check(g.leaving == LEAVE_NO && across() == back && g.y == row, "he stands there");
    for (int i = 0; i < FALL_CLEAR - 1; i++) step(held);
    check(g.leaving != LEAVE_PLUNGE, "clear of the edge");

    restore(&edge);
    g.hp = FALL_HARM;
    plunge();
    check(g.leaving == LEAVE_DEAD && g.hp == 0, "the last 15 kill him");
    restore(&edge);
    g.hp = FALL_HARM + 1;
    plunge();
    check(g.leaving == LEAVE_NO && g.hp == 1, "one more and he lives");
    restore(&edge);
    g.hp = FALL_HARM;
    item_take(&g, ITEM_RED_NECKLACE);
    plunge();
    check(g.leaving == LEAVE_NO && g.hp == 50 && across() == back && g.y == row, "the necklace saves him, on safe ground too");
    restore(&edge);
}

static void explore(Warp warp) {
    static const uint8_t ways[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_UP | BTN_RIGHT, BTN_DOWN | BTN_LEFT, BTN_DOWN | BTN_RIGHT };
    int head = 0, tail = 0;
    memset(stood, 0, sizeof stood);
    game_start(&g, &rom);
    change_defaults(&g);
    change_set(&g, CHANGE_LOOK_AHEAD, look_ahead);
    game_enter(&g, &rom, warp);
    step(0);
    if (new_spot()) queue[tail++] = save();
    while (head < tail) {
        const State from = queue[head++];
        for (size_t way = 0; way < sizeof ways; way++) {
            restore(&from);
            int x = across(), y = g.y;
            for (int i = 0; i < STRIDE && g.leaving == LEAVE_NO; i++) {
                x = across(), y = g.y;
                step(ways[way]);
            }
            if (g.leaving == LEAVE_PLUNGE) fall_here(x, y, ways[way]);
            else if (g.leaving == LEAVE_NO && new_spot()) queue[tail++] = save();
        }
    }
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: fall_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    for (int ahead = 0; ahead < 2; ahead++) {
        bool done[ROOM_COUNT][256] = { 0 };
        look_ahead = ahead;
        for (int link = 0; link < 0x55; link++) {
            const Warp warp = link_record(&rom, link);
            if (warp.room >= ROOM_COUNT || warp.mode == MODE_TALL || done[warp.room][warp.spawn]) continue;
            done[warp.room][warp.spawn] = true;
            explore(warp);
        }
    }
    check(falls > 0, "a deadly edge");
    check(far_back * 100 < falls, "nearly always back close by");
    printf("%d falls, %d of them back more than 40 pixels away\n%d problems\n", falls, far_back, problems);
    return problems > 0;
}
