#include "depth.h"

#include "game.h"

enum { KIND_BALL = 0x00, KIND_CHAIN = 0x1C, KIND_HEAD = 0x28, KIND_GATE_LEFT = 0x29, KIND_GATE_RIGHT = 0x2A, SPRITE = 16 };

/* The chain of balls stands at CHAIN_FLOOR, one ball above the other, but for the one that swings around it. */
enum { CHAIN_FLOOR = 0x90, CHAIN_SWINGER = 7, CHAIN_SWINGS = 2 /* its stage */, SWING_HEIGHT = CHAIN_FLOOR - 0x70, HEAD_HEIGHT = 16 };

/* How many rows of sprites are beneath each part of a creature, in the order of its slots. What isn't here is
 * a part that stands by itself. */
static const struct { uint8_t kind; const char *rows; } bodies[] = {
    { 0x0D, "1100" }, { 0x2B, "1100" }, { 0x4E, "1100" }, { 0x4F, "1100" }, { KIND_GATE_LEFT, "01" }, { KIND_GATE_RIGHT, "01" }, { KIND_HEAD, "01100" },
    { 0x44, "0222111000" }, { 0x33, "0222111000" }, { 0x31, "122211000" }, { 0x37, "222111000" }, { 0x35, "00111000" },
    { 0x38, "133322211000" }, { 0x43, "00000000001100" }, { 0x54, "222111000222111000" },
};

/* In one room the list of places has other creatures' where the parts of the head's body belong. */
static bool scattered(const Enemy *first) { return first->type == KIND_HEAD && first[3].y != (uint8_t)(first[1].y + SPRITE); }

static int rows_beneath(const Game *g, const Enemy *e) {
    const int slot = (int)(e - g->enemy);
    if (e->drop) return 0;
    if (e->twin >= 0) return e->twin < slot; /* the lower half comes first */
    if (e->body < 0 || scattered(&g->enemy[e->body])) return 0;
    for (size_t i = 0; i < sizeof bodies / sizeof *bodies; i++) {
        if (bodies[i].kind != g->enemy[e->body].type) continue;
        for (int part = 0; bodies[i].rows[part]; part++) if (part == slot - e->body) return bodies[i].rows[part] - '0';
    }
    return 0;
}

int depth_height(const Game *g, const Enemy *e) {
    if (e->drop) return 0;
    if (e->type == KIND_BALL) return e->height;
    if (e->body < 0) return 0;
    const Enemy *first = &g->enemy[e->body];
    const int part = (int)(e - first);
    if (first->type == KIND_HEAD && !part && !scattered(first)) return HEAD_HEIGHT; /* it circles on its neck */
    if (first->type != KIND_CHAIN) return 0;
    if (part == CHAIN_SWINGER && first->stage == CHAIN_SWINGS) return SWING_HEIGHT;
    return e->y < CHAIN_FLOOR ? CHAIN_FLOOR - e->y : 0;
}

bool depth_solid(const Game *g, const Enemy *e) {
    if (e->body >= 0) {
        const int kind = g->enemy[e->body].type;
        if (kind == KIND_GATE_LEFT || kind == KIND_GATE_RIGHT) return true; /* no way around behind it */
        if (is_boss(kind)) return rows_beneath(g, e) < 2;
    }
    return rows_beneath(g, e) == 0;
}

int depth_foot(const Game *g, const Enemy *e) { return e->view_y + depth_height(g, e) + (rows_beneath(g, e) + 1) * SPRITE; }

bool depth_has_shadow(const Game *g, const Enemy *e) {
    if (!e->built || e->hidden || e->slain) return false;
    if (e->type == KIND_BALL) return e->height > 0;
    return e->body >= 0 && g->enemy[e->body].type == KIND_CHAIN && e - &g->enemy[e->body] == CHAIN_SWINGER && depth_height(g, e) > 0;
}
