/* Checks the repainted rooms: each 8x8 tile may use black and three more colors, all
 * from one of four palettes, as on the NES. Prints which rooms are repainted. With a
 * file name, writes every picture as raw NES colors: the room, the mode and the first
 * screen in a byte each, then 4 moments of 8 screens of 256 by 240.
 * Usage: scenery_check ROM [FILE] */
#include "game/links.h"
#include "game/maze.h"
#include "game/scenery.h"
#include "game/shopdoors.h"
#include "game/world.h"
#include "view.h"

#include <stdio.h>
#include <string.h>

enum { LINKS = 0x55, FRAMES = 4, BLACK = 0x0F, FREE = 0xFF, TILES = SCREEN_ROWS * SCREEN_COLS };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Room room;

/* Adds a tile's colors to the palettes seen so far, if one has space for them. */
static bool fits(uint8_t palettes[4][3], const uint8_t *colors, int count) {
    int best = -1, best_new = 4;
    for (int p = 0; p < 4; p++) {
        int missing = 0, space = 0;
        for (int i = 0; i < 3; i++) space += palettes[p][i] == FREE;
        for (int i = 0; i < count; i++) missing += !memchr(palettes[p], colors[i], 3);
        if (missing <= space && missing < best_new) best = p, best_new = missing;
    }
    if (best < 0) return false;
    for (int i = 0; i < count; i++)
        if (!memchr(palettes[best], colors[i], 3)) *(uint8_t *)memchr(palettes[best], FREE, 3) = colors[i];
    return true;
}

/* How many tiles break the rule. Full tiles go first, so they settle the palettes. */
static int bad_tiles(int screens, int frame) {
    uint8_t palettes[4][3];
    int bad = 0;
    memset(palettes, FREE, sizeof palettes);
    for (int want = 3; want >= 0; want--)
        for (int s = 0; s < screens; s++) {
            const SceneryScreen *view = scenery_screen(&room, s, (uint8_t)(frame * 8), false);
            for (int t = 0; t < TILES; t++) {
                uint8_t colors[64];
                int count = 0;
                for (int i = 0; i < 64; i++) {
                    const uint8_t c = (*view)[t / SCREEN_COLS * 8 + i / 8][t % SCREEN_COLS * 8 + i % 8];
                    if (c != BLACK && !memchr(colors, c, (size_t)count)) colors[count++] = c;
                }
                if (count > 3) bad += want == 3;
                else if (count == want && !fits(palettes, colors, count)) bad++;
            }
        }
    return bad;
}

/* How many dots of the 16-bit picture have no color of their own. */
static int plain_dots(int screens, int frame) {
    int bad = 0;
    for (int s = 0; s < screens; s++) {
        const SceneryScreen *view = scenery_screen(&room, s, (uint8_t)(frame * 8), true);
        for (int i = 0; i < SCREEN_ROWS * 8 * VIEW_W; i++) bad += !((*view)[i / VIEW_W][i % VIEW_W] & COLOR_RICH);
    }
    return bad;
}

static FILE *out;

/* Looks at every moment of the room that is loaded. */
static int check(Warp warp, int screens) {
    static const SceneryScreen none;
    int bad = 0;
    for (int frame = 0; frame < FRAMES; frame++) {
        const int wrong = bad_tiles(screens, frame), plain = plain_dots(screens, frame);
        if (plain) printf("\nRoom %02X, screen %02X, frame %d: %d dots have no 16-bit color\n", warp.room, warp.fixed_screen, frame, plain);
        if (wrong) printf("\nRoom %02X, screen %02X, frame %d: %d tiles have too many colors\n", warp.room, warp.fixed_screen, frame, wrong);
        bad += wrong + plain;
        if (!out) continue;
        if (!frame) fputc(warp.room, out), fputc(warp.mode, out), fputc(warp.fixed_screen, out);
        for (int s = 0; s < ROOM_SCREENS; s++) write_view((s < screens ? *scenery_screen(&room, s, (uint8_t)(frame * 8), false) : none)[0], SCREEN_ROWS * 8 * VIEW_W, out);
    }
    return bad;
}

int main(int argc, char **argv) {
    enum { DUNGEONS = 10, EVERY = 7, FIRST_BELLS = 0x0F, BELL_ROOMS = 7, FIRST_BELL_SCREEN = 0x38 };
    FILE *f = argc >= 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: scenery_check ROM [FILE]\n"), 1;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    out = argc >= 3 ? fopen(argv[2], "wb") : NULL;
    static bool seen[ROOM_COUNT];
    int bad = 0, done = 0;
    printf("Still in the original's graphics:");
    for (int link = 0; link < LINKS + BELL_ROOMS; link++) {
        const int bell = link - LINKS;
        const Warp warp = bell < 0 ? link_record(&rom, link)
                                   : (Warp){ .mode = MODE_SINGLE, .room = (uint8_t)(FIRST_BELLS + bell), .fixed_screen = (uint8_t)(FIRST_BELL_SCREEN + bell) };
        if (warp.room >= ROOM_COUNT || seen[warp.room] || warp.room == ROOM_MAZE) continue;
        seen[warp.room] = true;
        room_load(&room, &rom, warp.room, warp.mode, warp.fixed_screen);
        if (!scenery_screen(&room, 0, 0, false)) {
            printf(" %02X", warp.room);
            continue;
        }
        done++;
        bad += check(warp, warp.mode == MODE_SINGLE ? 1 : world_screens(warp.room));
    }
    const Warp throne = { .mode = MODE_SINGLE, .room = ROOM_THRONE, .fixed_screen = 0xA8 };
    room_load(&room, &rom, throne.room, throne.mode, throne.fixed_screen);
    bad += check(throne, 1);
    done++;
    /* the dungeons' cells, some of them */
    static Game game;
    int cells = 0;
    game_start(&game, &rom);
    for (int i = 0; i < SHOP_DOORS; i++) { /* the castle's rooms again, with the shops' doorways */
        const Warp warp = { .mode = MODE_WIDE, .room = shop_doors[i].room, .screen = shop_doors[i].screen };
        game_enter(&game, &rom, warp);
        room = game.room;
        bad += check(warp, world_screens(warp.room));
    }
    for (int i = 0; i < DUNGEONS * MAZE_CELLS; i += EVERY, cells++) {
        const Warp warp = { .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)(i / MAZE_CELLS), .cell = (uint8_t)(i % MAZE_CELLS) };
        maze_enter(&game, &rom, warp);
        room = game.room;
        bad += check(warp, 1);
    }
    if (out) fclose(out);
    printf("\n%d rooms and %d dungeon cells repainted, %d tiles with too many colors: %s\n", done, cells, bad, bad ? "FAIL" : "ok");
    return bad != 0;
}
