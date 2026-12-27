/* Checks that making way for the status bar changed no route: the same input through
 * the original's rules and the new ones must take the prince equally far down and
 * through the same exits, and he must stay above the bar. The camera costs a
 * step whenever it turns around, so the two drift apart by a few pixels; a run ends
 * when that lets one of them slip past a corner that stops the other.
 * It plays with the camera that looks ahead, and with the one he pushes along.
 * Usage: status_check ROM */
#include "game/links.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RUNS = 200, STEPS = 1500, DRIFT = 20, LATE = 24, LINKS = 0x55 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game old, new;

/* How far down the room he is, whatever the camera does. */
static int depth(const Game *g) {
    return g->room.mode == MODE_TALL ? g->y + g->scroll - g->screen * SCREEN_ROWS * 8 : g->y;
}

/* How far to the right he is, in a room that may go around in a ring. */
static int across(const Game *g) {
    return g->room.mode == MODE_WIDE ? (g->screen * 256 + g->scroll + g->x) % ROOM_WIDTH : g->x;
}

/* What decides his next step, but for the camera. */
typedef struct { int across, depth; uint8_t diagonal_step, slow_step, last_h, last_v; } Stand;

static Stand stand(const Game *g) {
    return (Stand){ across(g), depth(g), g->diagonal_step, g->slow_step, g->last_h, g->last_v };
}

/* Whether he leaves the same way under these rules from exactly the same spot. */
static bool leaves_too(Game *g, Stand at, uint8_t buttons, Warp to) {
    int right = at.across - across(g);
    if (right > ROOM_WIDTH / 2) right -= ROOM_WIDTH;
    if (right < -ROOM_WIDTH / 2) right += ROOM_WIDTH;
    const int x = g->x + right, y = g->y + at.depth - depth(g);
    if (x < 0 || x > 0xFF || y < 0 || y > 0xFF) return false;
    g->x = (uint8_t)x;
    g->y = (uint8_t)y;
    g->diagonal_step = at.diagonal_step;
    g->slow_step = at.slow_step;
    g->last_h = at.last_h;
    g->last_v = at.last_v;
    g->leaving = LEAVE_NO;
    g->hurt = 0;
    game_step(g, &rom, buttons);
    return g->leaving != LEAVE_NO && memcmp(&g->warp, &to, sizeof to) == 0;
}

static void begin(Game *g, Warp warp) {
    game_start(g, &rom);
    game_enter(g, &rom, warp);
    for (int i = 0; i < ENEMY_MAX; i++) g->enemy[i].built = false; /* their hits would part the two */
}

static int play(void);

int main(int argc, char **argv) {
    FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: status_check ROM\n"), 1;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    change_set(&old, CHANGE_CAMERA, false);
    change_set(&old, CHANGE_LOOK_AHEAD, false);
    change_set(&old, CHANGE_BAR_WALL, false);
    int bad = 0;
    for (int ahead = 0; ahead < 2; ahead++) {
        change_set(&new, CHANGE_LOOK_AHEAD, ahead);
        printf("%s: ", ahead ? "looking ahead" : "pushed along");
        bad += play();
    }
    return bad != 0;
}

static int play(void) {
    static const uint8_t ways[] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_DOWN | BTN_RIGHT, BTN_DOWN | BTN_LEFT };
    long steps = 0, exits = 0, foot = 0, retried = 0;
    int bad = 0, parted = 0;
    srand(1);
    for (int link = 0; link < LINKS; link++) {
        const Warp warp = link_record(&rom, link);
        if (warp.room >= ROOM_COUNT) continue;
        int lowest_old = -9999, lowest_new = -9999;
        for (int run = 0; run < RUNS; run++) {
            begin(&old, warp);
            begin(&new, warp);
            uint8_t buttons = 0;
            for (int i = 0; i < STEPS; i++, steps++) {
                /* Half the runs lean downward, to reach the foot of the towers. */
                if (i % 32 == 0) buttons = run & 1 && rand() % 3 ? ways[(const int[]){ 1, 6, 7 }[rand() % 3]] : ways[rand() % 8];
                const Stand old_at = stand(&old), new_at = stand(&new);
                game_step(&old, &rom, buttons);
                game_step(&new, &rom, buttons);
                const int apart = abs(depth(&old) - depth(&new));
                if (old.leaving == LEAVE_NO && new.leaving == LEAVE_NO && apart > DRIFT) {
                    parted++;
                    break;
                }
                if (depth(&old) > lowest_old) lowest_old = depth(&old);
                if (depth(&new) > lowest_new) lowest_new = depth(&new);
                foot += new.room.mode == MODE_TALL && new.y > 0x90;
                if (new.leaving == LEAVE_NO && new.y + 16 > STATUS_TOP && bad++ < 9) printf("room %02X: behind the bar at %d\n", new.room.id, new.y);
                if (old.leaving == LEAVE_NO && new.leaving == LEAVE_NO) continue;
                /* One is leaving: the other must follow within a few steps, or, when it has
                 * drifted past a door's edge, leave the same way from the same spot. */
                const bool old_first = old.leaving != LEAVE_NO;
                const Warp to = old_first ? old.warp : new.warp;
                for (int late = 0; late < LATE && (old.leaving == LEAVE_NO) != (new.leaving == LEAVE_NO); late++)
                    game_step(old.leaving == LEAVE_NO ? &old : &new, &rom, buttons);
                if (old.leaving != LEAVE_NO && new.leaving != LEAVE_NO && memcmp(&old.warp, &new.warp, sizeof(Warp)) == 0) exits++;
                else if (leaves_too(old_first ? &new : &old, old_first ? old_at : new_at, buttons, to)) retried++;
                else if (bad++ < 9)
                    printf("link %02X room %02X step %d: original y %d depth %d to %02X, new y %d depth %d to %02X\n", link, new.room.id, i,
                           old.y, depth(&old), old.leaving ? old.warp.room : 0xFF, new.y, depth(&new), new.leaving ? new.warp.room : 0xFF);
                break;
            }
        }
        if (abs(lowest_old - lowest_new) > 2 && bad++ < 9) printf("room %02X: the original reaches %d, the new game %d\n", warp.room, lowest_old, lowest_new);
    }
    printf("%ld steps, %ld of them near the foot of a tower, %ld exits, %ld more from the same spot, %d runs parted, %d problems\n", steps, foot, exits, retried, parted, bad);
    return bad;
}
