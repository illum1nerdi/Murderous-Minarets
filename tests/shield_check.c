/* Checks the raised shield: his pace, throwing, shots, and what a hit costs from each side.
 *
 * usage: shield_check ROM [PICTURES [POSES]] */
#include "game/art.h"
#include "game/bosses.h"
#include "game/game.h"
#include "game/render.h"
#include "view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Color view[VIEW_H][VIEW_W];
static Rom rom;
static Game g;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

static const uint8_t WAYS[8] = { BTN_RIGHT, BTN_LEFT, BTN_UP, BTN_DOWN, BTN_UP | BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_DOWN | BTN_RIGHT, BTN_DOWN | BTN_LEFT };
static const int8_t DX[8] = { 1, -1, 0, 0, 1, -1, 1, -1 }, DY[8] = { 0, 0, -1, 1, -1, -1, 1, 1 };

/* An empty hall, with him in the middle, facing a way. */
static void ready(int item, int way) {
    game_start(&g, &rom);
    for (int i = 0; i < 3; i++) game_step(&g, &rom, 0);
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].built = false;
    g.inv.worn[WORN_SHIELD] = (uint8_t)item;
    g.x = 0x78;
    g.y = 0x80;
    for (int i = 0; i < 9; i++) game_step(&g, &rom, WAYS[way]);
}

static void put(int type, int dx, int dy, int damage) {
    const int i = type == KIND_SHOT ? SHOT_SLOT : 0;
    g.enemy[i] = (Enemy){ .type = (uint8_t)type, .built = true, .damage = (uint8_t)damage, .hp = 100, .twin = -1, .body = -1, .heading = 5,
                          .view_x = (uint8_t)(g.x + dx), .view_y = (uint8_t)(g.y + dy), .x = (uint8_t)(g.x + dx), .y = (uint8_t)(g.y + dy) };
    if (type == KIND_SHOT) g.shot.straight = true;
}

static int loss(int item, int way, int type, int from, int damage, uint8_t held) {
    ready(item, way);
    g.inv.defense = 0;
    put(type, DX[from] * 7, DY[from] * 7, damage);
    const int before = g.hp;
    game_step(&g, &rom, held);
    return before - g.hp;
}

static int distance(int item, int way, uint8_t held, int steps) {
    ready(item, way);
    if (way == 1) g.x = 0xD0;
    if (way == 2) g.y = 0xA8;
    const int x = g.x + g.scroll + g.screen * 256, y = g.y;
    for (int i = 0; i < steps; i++) game_step(&g, &rom, WAYS[way] | held);
    const int dx = abs(g.x + g.scroll + g.screen * 256 - x), dy = abs(g.y - y);
    return dx > dy ? dx : dy;
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: shield_check ROM [PICTURES]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    static const int opposite[8] = { 1, 0, 3, 2, 7, 6, 5, 4 }, shots[5] = { KIND_SHOT, 0x32, 0x34, 0x36, 0x39 };
    for (int way = 0; way < 4; way++) {
        check(distance(ITEM_SHIELD, way, 0, 32) == 32 && distance(ITEM_SHIELD, way, BTN_B, 32) == 24, "three quarters of his pace");
        check(distance(ITEM_NONE, way, BTN_B, 32) == 32 && !g.shield, "nothing to raise");
    }
    for (int way = 4; way < 8; way++) {
        const int plain = distance(ITEM_LION_SHIELD, way, 0, 32), slow = distance(ITEM_LION_SHIELD, way, BTN_B, 32);
        check(abs(slow * 4 - plain * 3) <= 6, "and on a diagonal");
    }
    for (int way = 0; way < 8; way++) {
        for (int kind = 0; kind < 3; kind++) {
            const int item = ITEM_SHIELD + kind, rest = 50 - 10 * (kind + 1);
            check(loss(item, way, 0x05, way, 50, BTN_B) == rest, "a hit from the front");
            check(g.hurt == 1, "still throws him back");
            for (int i = 0; i < HURT_LENGTH + 2; i++) { g.enemy[0].built = false; game_step(&g, &rom, BTN_B); }
            check(!g.hurt && g.shield && g.shown_dir == way + 1, "and he faces the same way after it");
            check(loss(item, way, 0x05, way, 1, BTN_B) == 1, "never nothing");
            check(loss(item, way, 0x05, way, 50, 0) == 50, "not while it is down");
            check(loss(item, way, 0x05, opposite[way], 50, BTN_B) == 50, "from behind");
            if (way < 4) check(loss(item, way, 0x05, way ^ 2, 50, BTN_B) == 50, "from the side");
            for (int i = 0; i < 5; i++) {
                check(loss(item, way, shots[i], way, 50, BTN_B) == 0 && !g.hurt && g.shield_rings, "a shot from the front");
                for (int n = 0; n < 5; n++) { game_step(&g, &rom, BTN_B); check(!g.hurt, "a stopped shot is gone"); }
                check(loss(item, way, shots[i], opposite[way], 50, BTN_B) == 50, "a shot from behind");
                check(loss(item, way, shots[i], way, 50, 0) == 50, "a shot while it is down");
            }
        }
        change_set(&g, CHANGE_CURSE, false);
        check(loss(ITEM_CURSED_SHIELD, way, KIND_SHOT, way, 50, BTN_B) == 50 && g.shield == SHIELD_CURSED, "the cursed shield stops nothing");
        change_set(&g, CHANGE_CURSE, true);
        ready(ITEM_KINGS_SHIELD, way);
        item_take(&g, ITEM_CURSED_SHIELD);
        g.inv.defense = g.inv.unshielded = 0;
        put(KIND_SHOT, DX[way] * 7, DY[way] * 7, 50);
        const int health = g.hp;
        game_step(&g, &rom, BTN_B);
        check(health - g.hp == 50 && !g.shield, "a cursed one can't raise his own");
    }
    /* No throwing, nor afterward by a button held all along. */
    ready(ITEM_SHIELD, 0);
    for (int i = 0; i < 20; i++) game_step(&g, &rom, BTN_B | (i > 3 ? BTN_A : 0));
    check(!g.sword.active, "no sword while it is up");
    for (int i = 0; i < 5; i++) game_step(&g, &rom, BTN_A);
    check(!g.sword.active && !g.shield, "nor by a button held since");
    game_step(&g, &rom, 0);
    game_step(&g, &rom, BTN_A);
    check(g.sword.active, "but by the next press");
    const int thrown = g.sword.x;
    game_step(&g, &rom, BTN_B);
    check(g.sword.active && g.sword.x != thrown, "a sword in the air flies on");
    ready(ITEM_SHIELD, 0);
    change_set(&g, CHANGE_RAISED_SHIELD, false);
    game_step(&g, &rom, BTN_B);
    check(!g.shield, "the switch");
    change_set(&g, CHANGE_RAISED_SHIELD, true);
    game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = 0x31 });
    for (int i = 0; i < 3; i++) game_step(&g, &rom, BTN_B);
    check(!g.shield, "not in a shop");
    /* With the shield up he is one picture, no larger than without it. */
    f = argc > 3 ? fopen(argv[3], "wb") : NULL;
    for (int n = 0; n < 2 * 3 * 8 * 4; n++) {
        const int way = n / 4 % 8, step = way * 2 + (n >> 1 & 1);
        game_start(&g, &rom);
        g.new_art = n < 3 * 8 * 4;
        g.shield = (uint8_t)(n / 32 % 3 + 1);
        g.frame_bottom = rom_byte(&rom, 0, 0x9363u + (unsigned)step);
        g.frame_top = rom_byte(&rom, 0, 0x9375u + (unsigned)step);
        g.frame_between = n & 1;
        memset(view, 0xFF, sizeof view);
        art_prince(&g, &rom, 0, view);
        int outside = 0;
        for (int y = 0; y < VIEW_H; y++)
            for (int x = 0; x < VIEW_W; x++) {
                const bool within = x >= g.x && x < g.x + 16 && y >= g.y - 16 && y < g.y + 16;
                outside += !within && view[y][x] != 0xFFFF;
                if (within && f && g.new_art) fputc(view[y][x] & 0xFF, f);
            }
        check(!outside, "the shield is within his own sprite");
    }
    if (f) fclose(f);
    if (argc > 2 && (f = fopen(argv[2], "wb"))) {
        for (int n = 0; n < 40; n++) {
            ready(ITEM_SHIELD + n / 8 % 3, n % 8);
            g.new_art = n < 32;
            if (n / 8 == 3) put(KIND_SHOT, DX[n % 8] * 7, DY[n % 8] * 7, 50);
            game_step(&g, &rom, BTN_B);
            render_game(&g, &rom, view);
            for (int y = 0; y < 48; y++) write_view(&view[g.y - 24 + y][g.x - 16], 48, f);
        }
        fclose(f);
    }
    printf("%d problems\n", problems);
    return problems > 0;
}
