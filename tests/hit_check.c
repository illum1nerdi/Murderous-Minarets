/* Checks what a hit does to the prince: how far he is thrown, how long he is safe, and that
 * he blinks meanwhile, each with its switch on and off.
 *
 * usage: hit_check ROM */
#include "game/game.h"
#include "game/render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Color with[VIEW_H][VIEW_W], without[VIEW_H][VIEW_W];
static Rom rom;
static Game g;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

static const uint8_t WAYS[8] = { BTN_RIGHT, BTN_LEFT, BTN_UP, BTN_DOWN, BTN_UP | BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_DOWN | BTN_RIGHT, BTN_DOWN | BTN_LEFT };

static uint8_t from_x = 0x78, from_y = 0x80;

/* An empty hall, with him on that spot, facing a way. */
static void ready(int way, bool knockback, bool safe_time) {
    game_start(&g, &rom);
    change_defaults(&g);
    change_set(&g, CHANGE_KNOCKBACK, knockback);
    change_set(&g, CHANGE_SAFE_TIME, safe_time);
    for (int i = 0; i < 3; i++) game_step(&g, &rom, 0);
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].built = false;
    g.x = from_x;
    g.y = from_y;
    for (int i = 0; i < 9; i++) game_step(&g, &rom, WAYS[way]);
}

/* An enemy (or its shot) right on him, for one step. */
static void touch(int type, uint8_t held) {
    const int i = type == KIND_SHOT ? SHOT_SLOT : 0;
    g.enemy[i] = (Enemy){ .type = (uint8_t)type, .built = true, .damage = 5, .hp = 100, .twin = -1, .body = -1, .heading = 5,
                          .view_x = g.x, .view_y = g.y, .x = g.x, .y = g.y };
    game_step(&g, &rom, held);
    g.enemy[i].built = false;
}

static int across(void) { return g.x + g.scroll + g.screen * 256; }

/* How far he is from where he was hit once he is on his feet again. */
static int thrown(int way, bool knockback, int *steps) {
    ready(way, knockback, true);
    const int x = across(), y = g.y;
    touch(0x05, WAYS[way]);
    for (*steps = 1; g.hurt && *steps < 200; ++*steps) game_step(&g, &rom, 0);
    const int dx = abs(across() - x), dy = abs(g.y - y);
    return dx > dy ? dx : dy;
}

/* A spot in the hall with nothing in the way of the original's throw. */
static bool find_room_to_fly(int way) {
    int steps;
    for (int y = 0x60; y <= 0xB0; y += 8)
        for (int x = 0x30; x <= 0xC0; x += 8) {
            from_x = (uint8_t)x;
            from_y = (uint8_t)y;
            if (thrown(way, false, &steps) == (way < 4 ? HURT_LENGTH - 3 : 21) && g.leaving == LEAVE_NO) return true;
        }
    return false;
}

/* Steps from one hit to the next with an enemy on him all the time. */
static int between_hits(int type, bool knockback, bool safe_time) {
    ready(0, knockback, safe_time);
    touch(type, 0);
    const int hp = g.hp;
    int steps = 0;
    while (g.hp == hp && steps < 200) touch(type, 0), steps++;
    return steps;
}

static bool drawn(void) {
    render_game(&g, &rom, with);
    Game away = g;
    away.y = 0xF8; /* out of the picture */
    render_game(&away, &rom, without);
    return memcmp(with, without, sizeof with) != 0;
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: hit_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    for (int way = 0; way < 8; way++) {
        int long_steps, short_steps;
        check(find_room_to_fly(way), "room to fly");
        const int far = thrown(way, false, &long_steps), half = thrown(way, true, &short_steps);
        printf("way %d: thrown %d pixels in %d steps, now %d in %d\n", way, far, long_steps, half, short_steps);
        check(abs(half * 2 - far) <= 2, "half as far");
        check(abs(short_steps * 2 - long_steps) <= 3, "in half the time");
    }
    check(find_room_to_fly(0), "room to fly");
    for (int i = 0; i < 2; i++) {
        const int type = i ? KIND_SHOT : 0x05;
        const int original = between_hits(type, false, false), safe = between_hits(type, true, true);
        printf("hit again after %d steps, now %d\n", original, safe);
        check(original == HURT_LENGTH - 1, "the original's time between hits");
        check(safe == HIT_SAFE, "a second and a half");
        check(between_hits(type, false, true) == HIT_SAFE, "with the original's knockback too");
        check(between_hits(type, true, false) == HURT_LENGTH_HALF - 1, "knockback alone");
    }
    /* A sword meanwhile, and a heart: only harm is kept from him. */
    ready(0, true, true);
    touch(0x05, 0);
    while (g.hurt) game_step(&g, &rom, 0);
    check(g.hit_safe > 30, "safe on his feet");
    const int x = across();
    for (int i = 0; i < 8; i++) game_step(&g, &rom, BTN_RIGHT);
    check(across() > x, "he walks");
    game_step(&g, &rom, BTN_A);
    check(g.sword.active, "and throws");
    const uint16_t most = g.hp_max;
    touch(KIND_HEART, 0);
    check(g.hp_max > most, "and takes a heart");
    /* All waits while he holds it up; he must not blink meanwhile. */
    for (int i = 0; g.found_clock && i < 600; i++) {
        check(!game_blinks(&g), "no blinking while all else waits");
        game_step(&g, &rom, 0);
    }

    for (int art = 0; art < 2; art++) {
        ready(0, true, true);
        g.new_art = art;
        check(drawn(), "seen before the hit");
        touch(0x05, 0);
        int seen = 0, unseen = 0;
        while (g.hit_safe) {
            const bool there = drawn();
            if (g.hurt) check(there, "seen while he is thrown back");
            else if (there) seen++;
            else unseen++;
            game_step(&g, &rom, 0);
        }
        printf("blinks: %d steps seen, %d not\n", seen, unseen);
        check(seen > 15 && abs(seen - unseen) <= 3, "blinks");
        for (int i = 0; i < 8; i++) { check(drawn(), "seen after it"); game_step(&g, &rom, 0); }
    }
    /* A switch flipped while he flies back must not leave him flying. */
    ready(0, false, true);
    touch(0x05, 0);
    for (int i = 0; i < 25; i++) game_step(&g, &rom, 0);
    change_set(&g, CHANGE_KNOCKBACK, true);
    game_step(&g, &rom, 0);
    check(!g.hurt, "flipped in the air");
    /* It goes with him into the next room. */
    ready(0, true, true);
    touch(0x05, 0);
    game_enter(&g, &rom, g.entered);
    check(!g.hurt && g.hit_safe == HIT_SAFE, "through a door");
    /* Death ends it. */
    ready(0, true, true);
    g.hp = 1;
    touch(0x05, 0);
    check(g.leaving == LEAVE_DEAD && !g.hit_safe, "death");
    printf("%d problems\n", problems);
    return problems > 0;
}
