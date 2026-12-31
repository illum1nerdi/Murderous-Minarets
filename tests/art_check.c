/* Checks the new graphics: the same game played with and without them must stay the
 * same in every way, and the repainted prince and enemies must cover the original's pixels
 * exactly, except between two of his steps, where the original has no picture.
 * With a file name, writes his 36 walking pictures as letters.
 * Usage: art_check ROM [FILE] */
#include "game/art.h"
#include "game/links.h"
#include "game/world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RUNS = 2, STEPS = 1200, LINKS = 0x55, TOPS_FROM = 0x0F, TOWERS = 7, DUNGEONS = 10, CELLS = 16, PLACES = LINKS + TOWERS + DUNGEONS * CELLS, NONE = 0x7FFF, PICTURES = 18, BOTTOMS = 0x9363, TOPS = 0x9375 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game plain, fancy;
static Color view_plain[VIEW_H][VIEW_W], view_fancy[VIEW_H][VIEW_W], him[VIEW_H][VIEW_W];

static int prince_differs(const Game *g) {
    int bad = 0;
    color_fill(him[0], NONE, VIEW_H * VIEW_W);
    art_prince(g, &rom, 0, him);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            const int px = x - g->x, py = y - (g->y - 16);
            const bool there = px >= 0 && px < 16 && py >= 0 && py < 32 &&
                               sprite_pixel(&g->room, &rom, py < 16 ? g->frame_top : g->frame_bottom, px, py & 15);
            bad += there != (him[y][x] != NONE);
        }
    return bad;
}

static long plain_kind[256]; /* enemies without a new picture */

/* A repainted enemy covers the original's dots and no others. */
static int enemies_differ(const Game *g, long *painted) {
    int bad = 0;
    for (int i = 0; i < ENEMY_MAX; i++) {
        const Enemy *e = &g->enemy[i];
        if (!e->built || e->hidden) continue;
        color_fill(him[0], NONE, VIEW_H * VIEW_W);
        if (!art_creature(g, &rom, e, him)) {
            if (e->type < KIND_BELL) plain_kind[e->type]++;
            continue;
        }
        ++*painted;
        for (int y = 0; y < VIEW_H; y++)
            for (int x = 0; x < VIEW_W; x++) {
                const int px = x - e->view_x, py = y - e->view_y;
                const bool there = px >= 0 && px < 16 && py >= 0 && py < 16 && sprite_pixel(&g->room, &rom, e->frame, px, py);
                bad += there != (him[y][x] != NONE);
            }
    }
    return bad;
}

/* Behind every link, the tops of the towers, and some cells of each dungeon. */
static Warp place(int i) {
    if (i < LINKS) return link_record(&rom, i);
    i -= LINKS;
    if (i < TOWERS) return (Warp){ .mode = MODE_TALL, .room = (uint8_t)(TOPS_FROM + i) };
    i -= TOWERS;
    return (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)(i / CELLS), .cell = (uint8_t)(i % CELLS * 17), .face_out = true };
}

static void write_prince(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fancy.sixteen = false;
    game_start(&fancy, &rom);
    for (int n = 0; n < PICTURES * 2; n++) {
        const int i = n / 2;
        const bool half = n & 1;
        fancy.frame_top = rom_byte(&rom, 0, TOPS + i);
        fancy.frame_bottom = rom_byte(&rom, 0, BOTTOMS + i);
        fancy.frame_between = half;
        prince_differs(&fancy);
        for (int y = 0; y < 32; y++) {
            for (int x = 0; x < 16; x++) {
                const int c = him[fancy.y - 16 + y][fancy.x + x];
                fputc(c == NONE ? '.' : c == 0x0F ? 'k' : c == 0x2C ? 'l' : c == 0x1C ? 'b' : c == 0x16 ? 'r' : c == 0x27 ? 'g' : 'c', f);
            }
            fputc('\n', f);
        }
    }
    fclose(f);
}

int main(int argc, char **argv) {
    FILE *f = argc >= 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: art_check ROM [FILE]\n"), 1;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    static const uint8_t ways[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_DOWN | BTN_RIGHT, BTN_DOWN | BTN_LEFT };
    long steps = 0, outline = 0, rules = 0, differ = 0, between = 0, off = 0, painted = 0;
    srand(1);
    for (int from = 0; from < PLACES; from++) {
        const Warp warp = place(from);
        if (warp.room >= ROOM_COUNT) continue;
        for (int run = 0; run < RUNS; run++) {
            memset(&plain, 0, sizeof plain);
            plain.seed = (uint32_t)(from * RUNS + run + 1);
            fancy = plain;
            fancy.new_art = true;
            fancy.sixteen = run & 1; /* also in 16-bit colors */
            game_start(&plain, &rom);
            game_start(&fancy, &rom);
            game_enter(&plain, &rom, warp);
            game_enter(&fancy, &rom, warp);
            uint8_t buttons = 0;
            for (int i = 0; i < STEPS; i++, steps++) {
                if (i % 32 == 0) buttons = ways[rand() % 8];
                const uint8_t now = buttons | (i % 20 < 4 ? BTN_A : 0);
                game_step(&plain, &rom, now);
                game_step(&fancy, &rom, now);
                if (!fancy.frame_between) outline += prince_differs(&fancy);
                else between++;
                if (i % 8 == 0) {
                    off += enemies_differ(&fancy, &painted);
                    render_game(&plain, &rom, view_plain);
                    render_game(&fancy, &rom, view_fancy);
                    differ += memcmp(view_plain, view_fancy, sizeof view_plain) != 0;
                }
                if (!fancy.new_art) rules++;
                plain.new_art = true, plain.sixteen = fancy.sixteen; /* the switch itself is the only thing that may differ */
                rules += memcmp(&plain, &fancy, sizeof plain) != 0;
                plain.new_art = plain.sixteen = false;
            }
        }
    }
    for (int i = 0; i < 256; i++) if (plain_kind[i]) printf("kind %02X looks as it did %ld times\n", (unsigned)i, plain_kind[i]);
    if (argc == 3) write_prince(argv[2]);
    printf("%ld steps, %ld of them between his: %ld with different rules, %ld dots off the prince's outline, %ld pictures changed\n", steps, between, rules, outline, differ);
    printf("%ld enemies painted, %ld dots off their outlines\n", painted, off);
    return rules || outline || off || !between || !painted || !differ;
}
