/* Checks the camera that looks ahead: where it settles, how it turns, that taps, blows and
 * walls don't sway it, that it stays in the room, and that it never outruns the NES.
 *
 * usage: camera_check ROM */
#include "game/links.h"
#include "game/world.h"

#include <stdio.h>
#include <stdlib.h>

enum { HALL = 0x28, TOWER = 0x01, LINKS = 0x55, TURN_LEAST = 60, TURN_MOST = 100 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s (x %d y %d, screen %d scroll %d)\n", what, g.x, g.y, g.screen, g.scroll);
    problems++;
}

/* Where the picture starts, to the right or upward. */
static int camera(void) {
    return g.room.mode == MODE_TALL ? g.screen * SCREEN_ROWS * 8 - g.scroll : g.screen * SCREEN_COLS * 8 + g.scroll;
}

/* Where he is in the room, the same way. */
static int place(void) { return g.room.mode == MODE_TALL ? camera() - g.y : camera() + g.x; }

/* A step without enemies. Every tile is made floor, so that nothing stops him. */
static void step(uint8_t buttons) {
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].built = false;
    for (int i = 0; i < 256; i++) g.room.terrain[i] = TERRAIN_FLOOR;
    game_step(&g, &rom, buttons);
}

static void steps(uint8_t buttons, int count) {
    while (count-- > 0) step(buttons);
}

static void enter(RoomMode mode, int room, int screen) {
    game_start(&g, &rom);
    game_enter(&g, &rom, (Warp){ .mode = (uint8_t)mode, .room = (uint8_t)room, .screen = (uint8_t)screen, .spawn = 1 });
    g.x = 120;
    g.y = mode == MODE_TALL ? 110 : 150;
    steps(0, 2);
}

/* How many steps it takes to settle after he turns. */
static int turn(uint8_t buttons, const uint8_t *at, int settled) {
    int count = 0;
    while (*at != settled && count < 200) step(buttons), count++;
    return count;
}

static void check_turns(void) {
    enter(MODE_WIDE, HALL, 1);
    steps(BTN_RIGHT, 100);
    check(g.x == AHEAD_RIGHT, "a third in, facing right");
    const int left = turn(BTN_LEFT, &g.x, AHEAD_LEFT), right = turn(BTN_RIGHT, &g.x, AHEAD_RIGHT);
    check(left > TURN_LEAST && left < TURN_MOST && right > TURN_LEAST && right < TURN_MOST, "turns in time");
    enter(MODE_TALL, TOWER, 2);
    steps(BTN_DOWN, 120);
    check(g.y == AHEAD_DOWN, "a third in, facing down");
    const int up = turn(BTN_UP, &g.y, AHEAD_UP), down = turn(BTN_DOWN, &g.y, AHEAD_DOWN);
    check(up > TURN_LEAST && up < TURN_MOST && down > TURN_LEAST && down < TURN_MOST, "turns in time, up and down");
    printf("turning around takes %d and %d steps sideways, %d and %d up and down\n", left, right, up, down);
}

static void check_still(void) {
    enter(MODE_WIDE, HALL, 1);
    steps(BTN_RIGHT, 100);
    int at = camera();
    for (int i = 0; i < 20; i++) {
        steps(BTN_LEFT, 5);
        steps(BTN_RIGHT, 5);
        check(camera() == at || camera() == at + 1, "taps to and fro don't sway it");
        at = camera();
    }
    steps(BTN_RIGHT, 20);
    at = camera();
    steps(0, 100);
    check(camera() == at, "it rests when he does");
    steps(BTN_LEFT | BTN_A, 1); /* turns for a throw, and back */
    steps(0, 10);
    steps(BTN_RIGHT, 2);
    check(abs(camera() - at) <= 2, "a quick throw behind him doesn't turn it");
    steps(BTN_LEFT, 1);
    steps(0, 120);
    check(g.x == AHEAD_LEFT, "it turns when he goes on facing the other way");

    /* Thrown back by a hit, he looks the other way for a while. */
    steps(BTN_RIGHT, 120);
    g.hurt = 1;
    g.hurt_buttons = BTN_RIGHT;
    at = camera();
    int x = g.x;
    while (g.hurt) step(0), x = g.x < x ? g.x : x;
    check(camera() == at && x < AHEAD_RIGHT, "a hit doesn't turn it");

    /* Straight up and down, sideways stays as it was. */
    g.y = 120;
    steps(BTN_RIGHT, 100);
    steps(BTN_UP, 20);
    check(abs(g.x - AHEAD_RIGHT) <= 1, "going up leaves it to the right");
    steps(BTN_DOWN | BTN_LEFT, 100);
    check(abs(g.x - AHEAD_LEFT) <= 1, "a slant turns it too");
}

static void check_sword(void) {
    enter(MODE_WIDE, HALL, 1);
    steps(BTN_RIGHT, 100);
    step(BTN_RIGHT | BTN_A);
    int at = camera() + g.sword.x;
    check(g.sword.active, "a throw");
    for (int i = 0; i < 40 && g.sword.active; i++) {
        step(BTN_LEFT);
        if (!g.sword.active) break;
        check(camera() + g.sword.x == at + 2, "a sword keeps its pace while the camera turns");
        at = camera() + g.sword.x;
    }
}

/* Random play in every room: the camera moves no farther than it may, and never out of the room. */
static void check_bounds(void) {
    int fastest = 0, room_count = 0;
    for (int link = 0; link < LINKS; link++) {
        const Warp warp = link_record(&rom, link);
        if (warp.room >= ROOM_COUNT || warp.mode == MODE_SINGLE) continue;
        room_count++;
        for (int run = 0; run < 20; run++) {
            game_start(&g, &rom);
            game_enter(&g, &rom, warp);
            uint8_t buttons = 0;
            for (int i = 0; i < 1500 && g.leaving == LEAVE_NO; i++) {
                if (i % 24 == 0) buttons = (uint8_t)(BTN_UP << rand() % 4 | BTN_UP << rand() % 4 | (rand() & 1));
                const int from = camera(), stood = place();
                g.hp = g.hp_max;
                game_step(&g, &rom, buttons);
                const int size = g.room.mode == MODE_TALL ? SCREEN_ROWS * 8 : SCREEN_COLS * 8, screens = world_screens(g.room.id);
                int moved = abs(camera() - from), walked = abs(place() - stood);
                if (screens == ROOM_SCREENS) { /* a ring */
                    if (moved > ROOM_WIDTH / 2) moved = ROOM_WIDTH - moved;
                    if (walked > ROOM_WIDTH / 2) walked = ROOM_WIDTH - walked;
                } else {
                    check(camera() >= 0 && camera() <= (screens - 1) * size, "the camera stays in the room");
                }
                if (moved > fastest) fastest = moved;
                check(walked <= 3, "the camera doesn't carry him along");
                if (problems > 9) return;
            }
        }
    }
    check(fastest <= MOVE_MOST && MOVE_MOST <= 8, "no more than one column of tiles a step");
    printf("%d ways in, at most %d pixels a step\n", room_count, fastest);
}

int main(int argc, char **argv) {
    FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: camera_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    check_turns();
    check_still();
    check_sword();
    check_bounds();
    printf("%d problems\n", problems);
    return problems != 0;
}
