#include "enemy_swap.h"

#include "colors.h"
#include "scenery.h"
#include "world.h"

#include <math.h>
#include <string.h>

/* How much of each creature has each of the painted picture's colors, in percent, over
 * all its pictures: as it is, and as the dungeons color it. tests/swap_check.c counts them. */
static const struct { uint8_t kind, share[2][SWAP_CODES]; } shares[] = {
/* shares */
    { 0x00, { { 41, 33, 24, 0, 0, 3, 0, 0, 0 }, { 40, 33, 23, 0, 0, 3, 0, 0, 0 } } },
    { 0x01, { { 0, 0, 72, 0, 7, 22, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x02, { { 0, 0, 0, 52, 32, 15, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x03, { { 17, 27, 20, 3, 19, 14, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x04, { { 0, 0, 0, 2, 9, 30, 32, 27, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x05, { { 46, 28, 27, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x07, { { 0, 0, 0, 65, 20, 15, 0, 0, 0 }, { 0, 0, 0, 65, 21, 15, 0, 0, 0 } } },
    { 0x08, { { 0, 0, 0, 8, 24, 12, 0, 0, 56 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x09, { { 44, 23, 17, 2, 8, 7, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x0A, { { 0, 0, 0, 0, 0, 5, 48, 47, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x0B, { { 0, 0, 0, 0, 45, 14, 0, 0, 41 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x0C, { { 0, 0, 0, 0, 11, 8, 46, 16, 20 }, { 21, 31, 10, 0, 0, 9, 4, 4, 21 } } },
    { 0x0D, { { 0, 0, 0, 0, 7, 19, 46, 28, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x0E, { { 0, 0, 0, 0, 0, 5, 50, 45, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x0F, { { 40, 22, 10, 6, 22, 1, 0, 0, 0 }, { 40, 22, 9, 6, 22, 1, 0, 0, 0 } } },
    { 0x10, { { 44, 28, 26, 0, 0, 3, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x11, { { 46, 27, 24, 0, 0, 3, 0, 0, 0 }, { 47, 27, 24, 0, 0, 2, 0, 0, 0 } } },
    { 0x12, { { 0, 0, 0, 4, 31, 65, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x14, { { 16, 22, 27, 3, 18, 14, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x15, { { 0, 0, 0, 52, 32, 15, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x1C, { { 40, 33, 22, 0, 0, 5, 0, 0, 0 }, { 40, 33, 22, 0, 0, 5, 0, 0, 0 } } },
    { 0x1D, { { 0, 0, 0, 5, 31, 0, 46, 18, 0 }, { 21, 34, 9, 0, 0, 0, 0, 2, 34 } } },
    { 0x1E, { { 0, 0, 0, 0, 0, 0, 61, 39, 0 }, { 32, 42, 26, 0, 0, 0, 0, 0, 0 } } },
    { 0x1F, { { 0, 0, 0, 0, 0, 5, 48, 47, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x20, { { 0, 0, 0, 52, 32, 15, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x21, { { 0, 0, 0, 65, 20, 16, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x23, { { 0, 0, 0, 0, 0, 5, 48, 47, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x24, { { 0, 0, 0, 0, 10, 19, 46, 21, 3 }, { 16, 37, 14, 0, 6, 20, 0, 1, 7 } } },
    { 0x25, { { 0, 0, 0, 5, 31, 0, 46, 18, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x26, { { 0, 0, 0, 0, 11, 6, 40, 13, 30 }, { 15, 23, 11, 0, 0, 7, 9, 9, 27 } } },
    { 0x27, { { 0, 0, 0, 0, 5, 16, 48, 18, 13 }, { 23, 31, 13, 0, 0, 17, 0, 3, 13 } } },
    { 0x28, { { 0, 0, 0, 0, 13, 6, 37, 6, 39 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x29, { { 13, 15, 6, 0, 29, 12, 0, 0, 26 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x2B, { { 0, 0, 0, 1, 1, 5, 50, 23, 21 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x2E, { { 38, 17, 10, 7, 29, 0, 0, 0, 0 }, { 36, 16, 8, 8, 32, 0, 0, 0, 0 } } },
    { 0x2F, { { 0, 0, 0, 3, 9, 29, 30, 29, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x3D, { { 0, 0, 0, 0, 5, 6, 49, 40, 0 }, { 17, 54, 18, 0, 4, 6, 0, 0, 1 } } },
    { 0x3F, { { 46, 29, 24, 0, 0, 0, 0, 0, 0 }, { 47, 29, 24, 0, 0, 0, 0, 0, 0 } } },
    { 0x42, { { 0, 12, 19, 0, 0, 23, 27, 19, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x46, { { 0, 0, 0, 0, 49, 4, 0, 0, 47 }, { 0, 0, 0, 0, 48, 4, 0, 0, 48 } } },
    { 0x47, { { 0, 0, 0, 0, 8, 4, 47, 17, 24 }, { 21, 27, 10, 0, 0, 5, 6, 6, 25 } } },
    { 0x48, { { 0, 0, 0, 0, 6, 5, 49, 19, 21 }, { 23, 27, 14, 0, 0, 5, 5, 6, 20 } } },
    { 0x49, { { 0, 0, 0, 0, 13, 23, 31, 19, 13 }, { 13, 21, 15, 0, 11, 24, 0, 4, 12 } } },
    { 0x4A, { { 0, 0, 0, 0, 7, 8, 45, 15, 25 }, { 18, 26, 10, 0, 0, 8, 6, 6, 25 } } },
    { 0x4C, { { 26, 30, 22, 0, 0, 21, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x4E, { { 18, 35, 18, 0, 8, 20, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x51, { { 0, 0, 0, 0, 8, 3, 49, 17, 24 }, { 21, 28, 12, 0, 0, 3, 5, 7, 25 } } },
    { 0x52, { { 0, 0, 0, 12, 52, 36, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
    { 0x53, { { 46, 27, 24, 0, 0, 3, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0 } } },
/* end of shares */
};

const uint8_t *enemy_share(int kind, bool dungeon) {
    for (size_t i = 0; i < sizeof shares / sizeof *shares; i++)
        if (shares[i].kind == kind) {
            const uint8_t *share = shares[i].share[dungeon];
            for (int c = 0; c < SWAP_CODES; c++) if (share[c]) return share;
        }
    return NULL; /* also for one that is never met that way */
}

static double curve(double v) { return v > .008856 ? cbrt(v) : 7.787 * v + 16 / 116.0; }

/* How different two colors look, up to FAR: brightness counts most, as the television blurs hues. */
static double difference(int a, int b) {
    enum { FAR = 60 };
    static double lab[64][3];
    if (lab[0x30][0] == 0)
        for (int i = 0; i < 64; i++) {
            double c[3];
            for (int k = 0; k < 3; k++) c[k] = pow((nes_color[i] >> (16 - k * 8) & 0xFF) / 255.0, 2.2);
            const double x = curve((.4124 * c[0] + .3576 * c[1] + .1805 * c[2]) / .9505), y = curve(.2126 * c[0] + .7152 * c[1] + .0722 * c[2]);
            const double z = curve((.0193 * c[0] + .1192 * c[1] + .9505 * c[2]) / 1.089);
            lab[i][0] = 116 * y - 16;
            lab[i][1] = 500 * (x - y) * .7;
            lab[i][2] = 200 * (y - z) * .7;
        }
    double sum = 0;
    for (int k = 0; k < 3; k++) sum += (lab[a & 63][k] - lab[b & 63][k]) * (lab[a & 63][k] - lab[b & 63][k]);
    return sum > FAR * FAR ? FAR : sqrt(sum);
}

int enemy_stands_out(int kind, bool dungeon, const uint8_t layers[3][3], const uint8_t *floors, int floor_count) {
    const uint8_t *share = enemy_share(kind, dungeon);
    double worst = 60;
    for (int f = 0; f < floor_count && share; f++) {
        double sum = 0;
        for (int c = 0; c < SWAP_CODES; c++) sum += share[c] * difference(layers[c / 3][c % 3], floors[f]);
        if (sum / 100 < worst) worst = sum / 100;
    }
    return (int)worst;
}

/* The color that most of a tile has. */
static int tile_color(const Room *room, const SceneryScreen *picture, int screen, int row, int col) {
    uint8_t count[64] = { 0 };
    int most = 0;
    const uint8_t *planes = room->chr + 0x1000 + room->tile[row][screen * SCREEN_COLS + col] * 16;
    for (int i = 0; i < 64; i++) {
        const int c = (planes[i / 8] >> (7 - i % 8) & 1) | (planes[i / 8 + 8] >> (7 - i % 8) & 1) << 1;
        const int color = 63 & (picture ? (*picture)[row * 8 + i / 8][col * 8 + i % 8]
                                        : room->palette[c ? room->palette_of[row / 2][(screen * SCREEN_COLS + col) / 2] * 4 + c : 0]);
        if (++count[color] > count[most]) most = color;
    }
    return most;
}

int enemy_floors(const Game *g, uint8_t out[FLOOR_COLORS]) {
    enum { LEAST = 12 /* percent of the floor */ };
    const Room *room = &g->room;
    const bool drawn = g->new_art && change_on(g, CHANGE_ROOMS);
    const int screens = room->mode == MODE_SINGLE ? 1 : world_screens(room->id);
    const int most_colors = room->id == ROOM_MAZE ? 1 : FLOOR_COLORS;
    int count[64] = { 0 }, all = 0, found = 0;
    for (int s = 0; s < screens; s++) {
        const SceneryScreen *picture = drawn ? scenery_screen(room, s, 0, false) : NULL;
        for (int i = 0; i < SCREEN_ROWS * SCREEN_COLS; i++) {
            const int row = i / SCREEN_COLS, col = i % SCREEN_COLS;
            if (room->terrain[room->tile[row][s * SCREEN_COLS + col]] != TERRAIN_FLOOR) continue;
            count[tile_color(room, picture, s, row, col)]++;
            all++;
        }
    }
    while (found < most_colors) {
        int most = 0;
        for (int i = 1; i < 64; i++) if (count[i] > count[most]) most = i;
        if (!count[most] || count[most] * 100 < all * LEAST) break;
        out[found++] = (uint8_t)most;
        count[most] = 0;
    }
    return found;
}

/* What to try, best looking first. The first only takes a dungeon's dye away. */
static const Swap swaps[] = {
    { true, { 0, 1, 2 } }, { true, { 1, 0, 2 } }, { true, { 2, 0, 1 } }, { true, { 0, 2, 1 } }, { true, { 2, 1, 0 } }, { true, { 1, 2, 0 } },
};

/* The first that stands out well, or else the one that does most. */
static Swap choose(const Game *g, int kind, const uint8_t *floors, int floor_count) {
    enum { WELL = 44 };
    const bool dyed = art_dyed(g);
    Swap best = { false, { 0, 1, 2 } };
    uint8_t own[3][3], worn[3][3];
    if (!enemy_share(kind, dyed)) return best;
    art_creature_layers(g, kind, false, own);
    int best_score = enemy_stands_out(kind, dyed, own, floors, floor_count);
    if (best_score >= SWAP_BELOW) return best;
    art_creature_layers(g, kind, true, own);
    for (size_t i = dyed ? 0 : 1; i < sizeof swaps / sizeof *swaps && best_score < WELL; i++) {
        for (int k = 0; k < 3; k++) memcpy(worn[k], own[swaps[i].layer[k]], 3);
        const int score = enemy_stands_out(kind, dyed, worn, floors, floor_count);
        if (score > best_score) best = swaps[i], best_score = score;
    }
    return best;
}

/* Everything the choice hangs on, but for the kind. */
typedef struct { int room, mode, screen, dungeon, cell, drawn; uint8_t palette[32]; } Place;

Swap enemy_swap(const Game *g, int kind) {
    static Place kept = { .room = -1 };
    static uint8_t floors[FLOOR_COLORS];
    static int floor_count;
    static struct { bool known; Swap swap; } chosen[256];
    const bool maze = g->room.id == ROOM_MAZE;
    if (!change_on(g, CHANGE_SWAP)) return (Swap){ false, { 0, 1, 2 } };
    Place now;
    memset(&now, 0, sizeof now);
    now.room = g->room.id, now.mode = g->room.mode;
    now.screen = g->room.mode == MODE_SINGLE ? g->entered.fixed_screen : 0;
    now.dungeon = maze ? g->map.dungeon : 0, now.cell = maze ? g->map.cell : 0;
    now.drawn = g->new_art && change_on(g, CHANGE_ROOMS);
    memcpy(now.palette, g->room.palette, sizeof now.palette);
    if (memcmp(&now, &kept, sizeof now)) {
        kept = now;
        memset(chosen, 0, sizeof chosen);
        floor_count = enemy_floors(g, floors);
    }
    if (!chosen[kind].known) chosen[kind].swap = choose(g, kind, floors, floor_count), chosen[kind].known = true;
    return chosen[kind].swap;
}
