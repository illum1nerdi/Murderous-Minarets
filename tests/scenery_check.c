/* Checks the repainted rooms: each 8x8 tile may use black and three more colors, all
 * from one of four palettes, as on the NES. Prints which rooms are repainted. With a
 * file name, writes every picture as raw NES colors: the room, the mode and the first
 * screen in a byte each, then 4 moments of 8 screens of 256 by 240.
 * Usage: scenery_check ROM [FILE] */
#include "game/links.h"
#include "game/scenery.h"
#include "game/world.h"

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
            const SceneryScreen *view = scenery_screen(&room, s, (uint8_t)(frame * 8));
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

int main(int argc, char **argv) {
    FILE *f = argc >= 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: scenery_check ROM [FILE]\n"), 1;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    f = argc >= 3 ? fopen(argv[2], "wb") : NULL;
    static bool seen[ROOM_COUNT];
    int bad = 0, done = 0;
    printf("Still in the original's graphics:");
    for (int link = 0; link < LINKS; link++) {
        const Warp warp = link_record(&rom, link);
        if (warp.room >= ROOM_COUNT || seen[warp.room]) continue;
        seen[warp.room] = true;
        room_load(&room, &rom, warp.room, warp.mode, warp.fixed_screen);
        if (!scenery_screen(&room, 0, 0)) {
            printf(" %02X", warp.room);
            continue;
        }
        const int screens = warp.mode == MODE_SINGLE ? 1 : world_screens(warp.room);
        done++;
        for (int frame = 0; frame < FRAMES; frame++) {
            const int wrong = bad_tiles(screens, frame);
            if (wrong) printf("\nRoom %02X, frame %d: %d tiles have too many colors\n", warp.room, frame, wrong);
            bad += wrong;
            if (!f) continue;
            if (!frame) fputc(warp.room, f), fputc(warp.mode, f), fputc(warp.fixed_screen, f);
            for (int s = 0; s < ROOM_SCREENS; s++) fwrite(scenery_screen(&room, s, (uint8_t)(frame * 8)), 1, sizeof(SceneryScreen), f);
        }
    }
    if (f) fclose(f);
    printf("\n%d rooms repainted, %d tiles with too many colors: %s\n", done, bad, bad ? "FAIL" : "ok");
    return bad != 0;
}
