/* Checks the wide picture: that it never shows what lies beyond a room, that Myer stays
 * about a third of the way in, that it is the NES's picture and more of the same room beside it,
 * that creatures cross all of it, and that swords and shots go as far as the NES's is wide.
 *
 * usage: wide_check ROM [FOLDER], a folder for pictures */
#include "game/bosses.h"
#include "game/colors.h"
#include "game/links.h"
#include "game/minimap.h"
#include "game/status.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

enum { HALL = 0x28, COURTYARD = 0x00, LINKS = 0x55, W = 372 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static uint8_t view[VIEW_H][VIEW_W];
static WidePicture wide;
static const char *folder;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s (room %02X, x %d, screen %d scroll %d, sight %d to %d)\n", what, g.room.id, g.x, g.screen, g.scroll, sight_left(&g), sight_right(&g));
    problems++;
}

static void start(int w) {
    memset(&g, 0, sizeof g);
    g.seed = 1;
    change_defaults(&g);
    g.extra = (uint16_t)(w - VIEW_W);
    wide.w = w;
    game_start(&g, &rom);
}

static void save(const char *name) {
    if (!folder) return;
    render_wide(&g, &rom, &wide);
    wide_take(&wide, wide.w - VIEW_W, view);
    render_minimap(&g, view);
    wide_put(&wide, wide.w - VIEW_W, view);
    render_status_wide(&g, &wide);
    char path[600];
    snprintf(path, sizeof path, "%s/%s.ppm", folder, name);
    FILE *f = fopen(path, "wb");
    check(f != NULL, path);
    if (!f) return;
    fprintf(f, "P6 %d %d 255\n", wide.w, VIEW_H);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < wide.w; x++)
            for (int c = 16; c >= 0; c -= 8) fputc((int)(nes_color[wide.dot[y][x] & 63] >> c & 255), f);
    fclose(f);
}

static void enter(int room, int screen) {
    game_enter(&g, &rom, (Warp){ .mode = MODE_WIDE, .room = (uint8_t)room, .screen = (uint8_t)screen, .spawn = 1 });
}

/* A step on open floor without enemies. */
static void step(uint8_t buttons) {
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i].built = false;
    for (int i = 0; i < 256; i++) g.room.terrain[i] = TERRAIN_FLOOR;
    g.leaving = LEAVE_NO;
    game_step(&g, &rom, buttons);
}

/* From one end of a room to the other and back. */
static void check_walk(int w, int room) {
    start(w);
    enter(room, 0);
    g.x = 120, g.y = 150;
    const bool ring = world_screens(room) == ROOM_SCREENS;
    int before = 0;
    for (int i = 0; i < 2000; i++) {
        step(i < 1000 ? BTN_RIGHT : BTN_LEFT);
        const int at = g.screen * VIEW_W + g.scroll, left = at + sight_left(&g), right = at + sight_right(&g);
        check(right - left == w && sight_left(&g) <= 0 && sight_right(&g) >= VIEW_W, "as wide as the picture, around the NES's");
        if (!ring) check(left >= 0 && right <= world_screens(room) * VIEW_W, "nothing beyond the room");
        if (i > 2) check(ring || (left - before <= MOVE_MOST && before - left <= MOVE_MOST), "it moves smoothly");
        before = left;
        if (i == 420 || i == 1420) {
            const int in = i == 420 ? g.x - sight_left(&g) : sight_right(&g) - 16 - g.x;
            const int most = w * (w > 800 ? 47 : 42) / 100; /* the NES's view, which he may not leave, keeps him nearer to the middle of the widest */
            if (in < w / 4 || in > most) printf("%d of %d\n", in, w);
            check(in >= w / 4 && in <= most, "he stays about a third of the way in");
        }
    }
}

/* The middle must be what the NES shows, the prince and all, and the rest the room as it looks from there. */
static void check_picture(int w) {
    static uint8_t beside[VIEW_H][VIEW_W];
    for (int link = 0; link < LINKS; link++) {
        start(w);
        const Warp warp = link_record(&rom, link);
        if (warp.mode != MODE_WIDE) continue;
        game_enter(&g, &rom, warp);
        for (int i = 0; i < 90 && g.leaving == LEAVE_NO; i++) game_step(&g, &rom, i & 32 ? BTN_RIGHT : BTN_LEFT | BTN_A);
        g.found = g.found_item = 0; /* its sign is in the middle of either */
        g.hands_full = false;
        render_wide(&g, &rom, &wide);
        render_game(&g, &rom, view);
        wide_take(&wide, -sight_left(&g), beside);
        check(memcmp(view, beside, sizeof view) == 0, "the middle is the NES's picture");
    }
}

/* The status bar stays in one piece, in the middle. */
static void check_status(int w) {
    static uint8_t beside[VIEW_H][VIEW_W];
    start(w);
    render_wide(&g, &rom, &wide);
    render_status_wide(&g, &wide);
    render_status(&g, view);
    wide_take(&wide, (w - VIEW_W) / 2, beside);
    check(memcmp(view[STATUS_TOP], beside[STATUS_TOP], (VIEW_H - STATUS_TOP) * VIEW_W) == 0, "the status bar is whole, in the middle");
    check(wide.dot[STATUS_TOP + 8][0] == 0x0F && wide.dot[STATUS_TOP + 8][w - 1] == 0x0F, "and black beside it");
}

/* Where a sword is in the room. */
static int flown_to(const Sword *s) { return g.screen * VIEW_W + g.scroll + s->x; }

/* Each sword goes two thirds as far as the NES's picture is wide, three quarters with Gloves worn or
 * carried, and all of it with better ones or with the switch off, or to the edge of this one. */
static void check_flight(int w, int gloves, int shot, uint8_t way, bool worn, bool on) {
    const int range = !on || gloves > ITEM_GLOVES ? VIEW_W : gloves ? 192 : 171;
    start(w);
    change_set(&g, CHANGE_THROW, on);
    enter(HALL, 1);
    g.x = 120, g.y = 120;
    for (int i = 0; i < 100; i++) step(way);
    if (worn) g.inv.worn[WORN_GLOVES] = (uint8_t)gloves;
    else if (gloves) item_take(&g, gloves);
    g.inv.worn[WORN_SHOT] = (uint8_t)shot;
    g.sword_button = g.second_button = 0;
    step(BTN_A);
    step(0);
    if (shot == ITEM_DOUBLE_SHOT) step(BTN_A);
    Sword *const sword[2] = { &g.sword, &g.second };
    const int from = g.screen * VIEW_W + g.scroll + g.x;
    int far[2] = { 0 }, left[2] = { VIEW_W, VIEW_W };
    check(g.sword.active && g.second.active == (shot != 0), "thrown");
    for (int i = 0; i < 260 && (g.sword.active || g.second.active); i++) {
        for (int n = 0; n < 2; n++) {
            if (!sword[n]->active) continue;
            far[n] = way == BTN_RIGHT ? flown_to(sword[n]) - from : from - flown_to(sword[n]);
            left[n] = way == BTN_RIGHT ? sight_right(&g) - 16 - sword[n]->x : sword[n]->x - sight_left(&g) - 8;
        }
        step(0);
    }
    check(!g.sword.active && !g.second.active, "every sword is gone in the end");
    for (int n = 0; n < (shot ? 2 : 1); n++) {
        if (on || w > VIEW_W) check(far[n] <= range, "no farther than it should");
        check(far[n] >= range - 12 || left[n] < 12, "nor less, unless it leaves the picture");
        if (w > 700) check(far[n] >= range - 12, "here it never comes to the edge");
    }
}

/* One already past the shorter way when he drops his better gloves is gone at once. */
static void check_reach_lost(void) {
    start(746);
    enter(HALL, 1);
    g.x = 120, g.y = 120;
    for (int i = 0; i < 100; i++) step(BTN_RIGHT);
    item_take(&g, ITEM_NORMAL_GLOVES);
    g.sword_button = 0;
    step(BTN_A);
    for (int i = 0; i < 100; i++) step(0);
    check(g.sword.active, "with gloves in his hands it still flies");
    item_drop(&g, 0);
    step(0);
    check(!g.sword.active, "without them it is gone");
}

/* What enemies throw goes no farther either, straight or slanting. */
static void check_shot(int w, int way, int speed) {
    start(w);
    enter(HALL, 1);
    g.x = 120, g.y = 200;
    for (int i = 0; i < 200; i++) step(i < 100 ? BTN_RIGHT : 0); /* until the camera stands still */
    Enemy *e = &g.enemy[SHOT_SLOT];
    const bool right = way != 1;
    const int at = g.screen * VIEW_W + g.scroll + (right ? sight_left(&g) + 16 : sight_right(&g) - 40);
    e->screen = (uint8_t)(at / VIEW_W), e->x = (uint8_t)at, e->above = 0, e->y = 60;
    e->view_x = (int16_t)(at - g.screen * VIEW_W - g.scroll), e->view_y = 60;
    g.shot = (Shot){ .straight = true, .way = (uint8_t)way };
    int far = 0, steps = 0;
    for (; steps < 400 && g.shot.straight; steps++) {
        const int now = e->screen * VIEW_W + e->x;
        far = right ? now - at : at - now;
        for (int i = 0; i < SHOT_SLOT; i++) g.enemy[i].built = false;
        e->built = true;
        g.shot.speed = (uint8_t)speed;
        g.leaving = LEAVE_NO;
        game_step(&g, &rom, 0);
    }
    check(!g.shot.straight, "a shot is gone in the end");
    check(far <= VIEW_W, "no farther than the NES's picture is wide");
    if (way < 2) check(far >= VIEW_W - 12, "nor less");
}

/* Bosses keep their own rooms, which are no wider than before. */
static void check_bosses(void) {
    for (int link = 0; link < LINKS; link++) {
        const Warp warp = link_record(&rom, link);
        if (warp.mode != MODE_WIDE) continue;
        start(W);
        game_enter(&g, &rom, warp);
        for (int i = 0; i < ENEMY_MAX; i++) check(!is_boss(g.enemy[i].type), "no boss in a wide room");
    }
}

/* A creature seen only at the side is awake there, and can be struck. */
static void check_reach(int w) {
    start(w);
    enter(HALL, 1);
    g.x = 120, g.y = 120;
    for (int i = 0; i < 100; i++) step(BTN_RIGHT);
    const int y = g.y, edge = sight_right(&g) - 24, reach = g.x + VIEW_W - 24, at = edge < reach ? edge : reach;
    g.inv.worn[WORN_GLOVES] = ITEM_NORMAL_GLOVES; /* others do not throw that far */
    step(BTN_A);
    Enemy *e = &g.enemy[0];
    for (int i = 0; i < 260; i++) {
        const int x = g.screen * VIEW_W + g.scroll + at;
        *e = (Enemy){ .built = true, .type = 0x0B, .twin = -1, .body = -1, .hp = 1, .screen = (uint8_t)(x / VIEW_W), .x = (uint8_t)x, .y = (uint8_t)y, .view_x = (int16_t)at, .view_y = (uint8_t)y };
        game_step(&g, &rom, 0);
        check(!e->hidden, "what is at the side is in the game");
        if (e->slain) break;
    }
    check(at >= VIEW_W && e->slain, "a sword strikes at the side");
    check(!g.hurt, "nobody is touched from afar");
}

/* Blind play through many rooms: how often he is hit on each width. */
static void count_hits(void) {
    static const int widths[] = { 256, W, 490, 746 };
    for (int n = 0; n < 4; n++) {
        long hits = 0, steps = 0;
        for (int link = 0; link < LINKS; link++)
            for (int run = 0; run < 8; run++) {
                const Warp warp = link_record(&rom, link);
                if (warp.mode != MODE_WIDE) continue;
                start(widths[n]);
                g.seed = (uint32_t)(run * 7919 + link * 31 + 1);
                game_enter(&g, &rom, warp);
                uint32_t dice = (uint32_t)(run + link * 8 + 1);
                uint8_t held = 0;
                for (int i = 0; i < 1800 && g.leaving == LEAVE_NO; i++) {
                    if (i % 24 == 0) {
                        dice = dice * 1103515245u + 12345u;
                        static const uint8_t ways[8] = { BTN_RIGHT, BTN_RIGHT, BTN_RIGHT, BTN_LEFT, BTN_UP, BTN_DOWN, BTN_RIGHT | BTN_UP, BTN_RIGHT | BTN_DOWN };
                        held = ways[dice >> 16 & 7];
                    }
                    const uint8_t hurt = g.hurt;
                    g.hp = 100;
                    game_step(&g, &rom, (uint8_t)(held | (i & 8 ? BTN_A : 0)));
                    hits += g.hurt == 1 && hurt != 1;
                    steps++;
                }
            }
        printf("%d dots wide: a hit every %ld steps of blind play\n", widths[n], hits ? steps / hits : 0);
    }
}

int main(int argc, char **argv) {
    const char *error = "usage: wide_check ROM [FOLDER]";
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f || !rom_load(&rom, image, fread(image, 1, sizeof image, f), &error)) {
        printf("%s\n", error);
        return 2;
    }
    fclose(f);
    folder = argc > 2 ? argv[2] : NULL;
    static const int widths[] = { 256, 258, 300, W, 490, 746, WIDE_MOST };
    for (int i = 0; i < 7; i++) {
        check_walk(widths[i], HALL);
        check_walk(widths[i], COURTYARD);
    }
    check_picture(W);
    check_picture(746);
    check_status(W);
    check_status(746);
    static const int gloves[] = { 0, ITEM_GLOVES, ITEM_NORMAL_GLOVES, ITEM_GAUNTLETS }, shots[] = { 0, ITEM_DOUBLE_SHOT, ITEM_PARALLEL_SHOT };
    for (int i = 0; i < 12; i++)
        for (int n = 0; n < 32; n++) check_flight((const int[]){ VIEW_W, W, 490, 746 }[n >> 3], gloves[i % 4], shots[i / 4], n & 1 ? BTN_LEFT : BTN_RIGHT, n & 2, n & 4);
    check_reach_lost();
    for (int speed = 2; speed <= 6; speed += 2)
        for (int n = 0; n < 6; n++) check_shot(n < 3 ? 490 : 746, (const int[]){ 0, 1, 6 }[n % 3], speed);
    check_bosses();
    check_reach(W);
    check_reach(746);
    count_hits();
    if (folder) {
        static const int shown[] = { 0x00, 0x22, 0x23, 0x24, 0x25, 0x28, 0x2B, 0x33, 0x4A, 0x01, 0x53 };
        for (size_t i = 0; i < sizeof shown / sizeof *shown; i++) {
            char name[20];
            start(W);
            game_enter(&g, &rom, link_record(&rom, shown[i]));
            for (int s = 0; s < 50; s++) game_step(&g, &rom, s > 20 && s < 40 ? BTN_RIGHT : 0);
            snprintf(name, sizeof name, "link-%02X", shown[i]);
            save(name);
        }
        start(W);
        for (int s = 0; s < 150; s++) game_step(&g, &rom, s > 20 ? BTN_RIGHT : 0);
        save("start");
    }
    printf(problems ? "%d problems\n" : "all good\n", problems);
    return problems != 0;
}
