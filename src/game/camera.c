#include "camera.h"

#include "game.h"
#include "world.h"

enum { NEAR_EDGE = 0x30 }; /* a hit may throw him toward the edge behind him; from here the camera follows at once */
enum { SLOW_FROM = 8 }; /* the last pixels go at half speed */
enum { SCREEN_H = SCREEN_ROWS * 8 };

/* A sword that would leave the picture is gone. The mace whirls over its edges, and is
 * put beside him anew each step. */
static void shift_sword(Sword *s, bool whirls, int dx, int dy) {
    if (!s->active) return;
    const int x = s->x + dx, y = s->y + dy;
    if (!whirls && (x < 0 || x > 0xFF || y < 0 || y > 0xFF)) {
        *s = (Sword){ 0 };
        return;
    }
    s->x = (uint8_t)x;
    s->y = (uint8_t)y;
}

static void shift_swords(Game *g, int dx, int dy) {
    shift_sword(&g->sword, g->inv.spell[SPELL_MACE], dx, dy);
    shift_sword(&g->second, false, dx, dy);
}

void view_right(Game *g) {
    shift_swords(g, -1, 0);
    if (++g->scroll == 0) g->screen = (g->screen + 1) & (ROOM_SCREENS - 1);
}

void view_left(Game *g) {
    shift_swords(g, 1, 0);
    if (g->scroll-- == 0) g->screen = (g->screen - 1) & (ROOM_SCREENS - 1);
}

void view_down(Game *g) {
    shift_swords(g, 0, -1);
    if (++g->scroll == SCREEN_H) {
        g->scroll = 0;
        g->screen--;
    }
}

void view_up(Game *g) {
    shift_swords(g, 0, 1);
    if (g->scroll == 0) {
        g->scroll = SCREEN_H;
        g->screen++;
    }
    g->scroll--;
}

void camera_enter(Game *g) {
    g->camera_h = (CameraAxis){ .at = g->x };
    g->camera_v = (CameraAxis){ .at = g->y };
}

/* Notes the way he faces on one axis: 0 if neither. */
static void watch(CameraAxis *axis, int faces, bool walking, int length) {
    if (faces == 0) return;
    if (faces == axis->look) {
        axis->turn = 0;
        return;
    }
    axis->turn += walking ? WALKING : 1;
    if (axis->turn < length) return;
    *axis = (CameraAxis){ .look = (uint8_t)faces, .at = axis->at };
}

/* How far to move this step, right or down if positive, for where he is on the screen.
 * It never moves back while he looks the same way, so steps back and forth don't sway it. */
static int glide(CameraAxis *axis, int at, int ahead_first, int ahead_second, int last) {
    int way = axis->look == 1 ? 1 : -1, far = axis->look == 0 ? 0 : axis->look == 1 ? at - ahead_first : ahead_second - at;
    int walked = (at - axis->at) * way;
    if (far <= 0 && at < NEAR_EDGE) way = -1, far = walked = NEAR_EDGE - at;
    if (far <= 0 && at > last - NEAR_EDGE) way = 1, far = walked = at - (last - NEAR_EDGE);
    if (far <= 0) {
        axis->speed = axis->part = 0;
        return 0;
    }
    /* It keeps up with his walk, and gains on him by the glide, which sets off and stops gently. */
    if (axis->speed < GLIDE_SPEED) axis->speed++;
    const int most = far < SLOW_FROM ? GLIDE_SPEED / 2 : GLIDE_SPEED;
    if (axis->speed > most) axis->speed = (uint8_t)most;
    axis->part += axis->speed;
    int by = (walked > 0 ? walked : 0) + axis->part / PARTS;
    axis->part %= PARTS;
    if (by > far) by = far;
    return way * (by < MOVE_MOST ? by : MOVE_MOST);
}

void camera_step(Game *g) {
    static const uint8_t across[] = { [FACE_RIGHT] = 1, [FACE_LEFT] = 2, [FACE_UP_RIGHT] = 1, [FACE_DOWN_RIGHT] = 1, [FACE_UP_LEFT] = 2, [FACE_DOWN_LEFT] = 2, [FACE_DOORWAY] = 0 };
    static const uint8_t along[] = { [FACE_DOWN] = 1, [FACE_UP] = 2, [FACE_DOWN_RIGHT] = 1, [FACE_DOWN_LEFT] = 1, [FACE_UP_RIGHT] = 2, [FACE_UP_LEFT] = 2, [FACE_DOORWAY] = 0 };
    if (g->room.mode == MODE_SINGLE || g->leaving != LEAVE_NO) return;
    if (!g->hurt) { /* thrown back, he faces the wrong way for a while */
        watch(&g->camera_h, across[g->shown_dir], g->dir != FACE_NONE, TURN_ACROSS);
        watch(&g->camera_v, along[g->shown_dir], g->dir != FACE_NONE, TURN_ALONG);
    }
    const int screens = world_screens(g->room.id);
    if (g->room.mode == MODE_WIDE) {
        const bool ring = screens == ROOM_SCREENS;
        for (int by = glide(&g->camera_h, g->x, AHEAD_RIGHT, AHEAD_LEFT, SCREEN_COLS * 8 - 16); by != 0; by += by > 0 ? -1 : 1) {
            if (by > 0 ? !ring && g->screen >= screens - 1 : !ring && g->screen == 0 && g->scroll == 0) break;
            if (by > 0) view_right(g), g->x--;
            else view_left(g), g->x++;
        }
        g->camera_h.at = g->x;
        return;
    }
    for (int by = glide(&g->camera_v, g->y, AHEAD_DOWN, AHEAD_UP, STATUS_TOP); by != 0; by += by > 0 ? -1 : 1) {
        if (by > 0 ? g->screen == 0 && g->scroll == 0 : g->screen >= screens - 1 && g->scroll == 0) break;
        if (by > 0) view_down(g), g->y--;
        else view_up(g), g->y++;
    }
    g->camera_v.at = g->y;
}
