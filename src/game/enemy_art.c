#include "art.h"

#include "enemy_paint.h"
#include "enemy_swap.h"
#include "rich_art.h"
#include "world.h"

#include <string.h>

/* Kinds of enemy, by the original's numbers, whose parts have to be put together. */
enum {
    PAINT_SMOKE = 0x07, PAINT_SHOT = 0x32, KIND_SNAKE_HEAD = 0x28, KIND_HOLY_FLAME = 0x06, KIND_LINKS = 0x1C, /* a chain of separate balls */
    SPRITE = 16
};

/* Slots first to last - 1 make one picture, painted as one of a kind. */
typedef struct { int kind, first, last; } Part;

/* Bosses keep their parts in slots from 0 on. What circles around one is a part by itself. */
static bool boss_part(int boss, int slot, Part *out) {
    static const struct { uint8_t boss, cut, last; } bodies[] = { /* slots before the cut are single */
        { 0x44, 1, 10 }, { 0x31, 0, 9 }, { 0x37, 0, 9 }, { 0x33, 1, 10 }, { 0x35, 2, 8 }, { 0x38, 0, 12 }, { 0x43, 10, 14 }, { 0x2D, 10, 10 }, { 0x45, 10, 10 }, { 0x54, 0, 9 },
    };
    for (size_t i = 0; i < sizeof bodies / sizeof *bodies; i++) {
        if (bodies[i].boss != boss) continue;
        const bool pair = boss == 0x54;
        if (slot >= bodies[i].last * (pair ? 2 : 1)) return false;
        *out = (Part){ boss, slot, slot + 1 };
        if (pair) *out = (Part){ boss, slot / 9 * 9, slot / 9 * 9 + 9 };
        else if (slot >= bodies[i].cut) *out = (Part){ boss, bodies[i].cut, bodies[i].last };
        return true;
    }
    return false;
}

static int painted_as(int type) {
    switch (type) {
    case KIND_SHOT: case 0x34: case 0x36: case 0x39: return PAINT_SHOT;
    case 0x22: return 0x01;
    case 0x2A: return 0x29;
    case 0x4F: return 0x4E;
    default: return type;
    }
}

static Part part_of(const Game *g, const Enemy *e) {
    const int slot = (int)(e - g->enemy);
    Part part = { painted_as(e->type), slot, slot + 1 };
    if (g->enemy[HEART_SLOT].type == KIND_HOLY_FLAME && slot >= HEART_SLOT) return (Part){ KIND_HOLY_FLAME, HEART_SLOT, HEART_SLOT + 2 };
    if (e->slain) return (Part){ PAINT_SMOKE, slot, slot + 1 };
    if (boss_part(g->enemy[0].type, slot, &part) || e->body < 0) return part;
    part.kind = painted_as(g->enemy[e->body].type);
    if (part.kind == KIND_LINKS || (part.kind == KIND_SNAKE_HEAD && slot == e->body)) return part;
    part.first = e->body + (part.kind == KIND_SNAKE_HEAD);
    while (part.last < ENEMY_MAX && g->enemy[part.last].body == e->body) part.last++;
    return part;
}

static bool shows(const Enemy *e) { return e->built && !e->hidden && !e->slain; }

/* Adds a sprite where nothing is yet: earlier slots are in front. */
static void add(const Game *g, const Rom *rom, const Enemy *e, int left, int top, Picture *p) {
    const int px = e->view_x - left, py = e->view_y - top;
    if (px + SPRITE > PAINT_W || py + SPRITE > PAINT_H) return;
    if (px + SPRITE > p->w) p->w = px + SPRITE;
    if (py + SPRITE > p->h) p->h = py + SPRITE;
    for (int y = 0; y < SPRITE; y++)
        for (int x = 0; x < SPRITE; x++) {
            const int c = sprite_pixel(&g->room, rom, e->frame, x, y);
            uint8_t *to = &p->dot[py + y][px + x];
            if (c && !*to) *to = (uint8_t)(c + sprite_palette(rom, e->frame, x) * 4);
        }
}

/* Painting takes a millisecond or so, so pictures are kept. */
static const Picture *painted(int kind, bool dungeon, const Picture *p) {
    enum { KEPT = 256 };
    static struct { uint64_t mark; Picture picture; } kept[KEPT];
    uint64_t mark = 0xCBF29CE484222325u;
    const int start[4] = { kind, dungeon, p->w, p->h };
    for (int i = 0; i < 4; i++) mark = (mark ^ (uint64_t)start[i]) * 0x100000001B3u;
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) mark = (mark ^ p->dot[y][x]) * 0x100000001B3u;
    const size_t at = (size_t)(mark >> 32) % KEPT;
    if (kept[at].mark != mark) {
        enemy_paint(kind, dungeon, p, &kept[at].picture);
        kept[at].mark = mark;
    }
    return &kept[at].picture;
}

/* Three shades of a dungeon's color, or black with a cold sheen, and black with two
 * shades of its trim. */
static void dungeon_colors(const Room *room, uint8_t out[4][3]) {
    const uint8_t c = room->palette[21], trim = room->palette[23];
    if (c == 0x0F) {
        out[1][0] = 0x0F, out[1][1] = 0x0C, out[1][2] = 0x1C;
        return;
    }
    out[1][0] = c < 0x10 ? c : c < 0x20 ? c & 15 : c - 16;
    out[1][1] = c;
    out[1][2] = c < 0x30 ? c + 16 : c;
    out[2][0] = 0x0F;
    out[2][1] = trim == 0x0F ? 0x0F : trim < 0x10 ? trim : trim - 16;
    out[2][2] = trim == 0x0F ? 0x0C : trim < 0x10 ? trim + 16 : trim;
}

bool art_dyed(const Game *g) { return g->room.id == ROOM_MAZE && g->room.palette[21] != 0x0F; }

/* The four sprite palettes. */
static void sprite_colors(const Game *g, int kind, bool undyed, uint8_t out[4][3]) {
    static const uint8_t prince[3] = { 0x0F, 0x2C, 0x1C }, gold[3] = { 0x16, 0x27, 0x37 };
    memcpy(out[0], prince, 3);
    memcpy(out[1], enemy_paint_colors(kind)[0], 3);
    memcpy(out[2], enemy_paint_colors(kind)[1], 3);
    memcpy(out[3], gold, 3);
    if (g->room.id == ROOM_MAZE && !undyed) dungeon_colors(&g->room, out);
}

/* The palette of each of the picture's three layers. */
static const uint8_t palette_of[3] = { 1, 3, 2 };

void art_creature_layers(const Game *g, int kind, bool undyed, uint8_t out[3][3]) {
    uint8_t colors[4][3];
    sprite_colors(g, kind, undyed, colors);
    for (int i = 0; i < 3; i++) memcpy(out[i], colors[palette_of[i]], 3);
}

/* Draws one sprite of a creature, whose picture has its corner at left, top. */
static void draw_painted(const Game *g, const Rom *rom, int kind, const Picture *whole, const Enemy *e, int left, int top, Color out[VIEW_H][VIEW_W]) {
    const Picture *p = painted(kind, art_dyed(g), whole);
    uint8_t colors[4][3];
    const Swap swap = enemy_swap(g, e->slain ? KIND_NONE : kind); /* smoke is smoke */
    sprite_colors(g, kind, swap.swapped, colors);
    const RichPicture *rich = NULL;
    if (art_rich(g)) {
        uint8_t layers[3][3];
        bool changed = swap.swapped;
        for (int i = 0; i < 3; i++) memcpy(layers[i], colors[palette_of[swap.layer[i]]], 3), changed |= swap.layer[i] != i;
        rich = rich_creature(kind, whole, p, layers, art_dyed(g) && !swap.swapped, changed);
    }
    for (int y = 0; y < SPRITE; y++)
        for (int x = 0; x < SPRITE; x++) {
            const int px = e->view_x + x, py = e->view_y + y;
            if (px < 0 || px >= VIEW_W || py >= VIEW_H || !sprite_pixel(&g->room, rom, e->frame, x, y)) continue;
            if (rich) {
                out[py][px] = rich_blink(rich->dot[py - top][px - left], e->stun);
                continue;
            }
            const int c = p->dot[py - top][px - left] - 1;
            out[py][px] = colors[(palette_of[swap.layer[c / 3]] + e->stun) & 3][c % 3]; /* blinks as the original does */
        }
}

/* Puts together the creature a slot belongs to; left and top are its corner. False if it can't be painted. */
static bool compose(const Game *g, const Rom *rom, const Enemy *e, Picture *whole, int *as, int *corner_x, int *corner_y) {
    const Part part = part_of(g, e);
    int kind = part.kind;
    if (e->twin >= 0 && !e->slain && e->type == KIND_NONE) kind = painted_as(g->enemy[e->twin].type);
    if (!enemy_has_paint(kind)) return false;
    int left = e->view_x, top = e->view_y;
    const Enemy *half = e->twin >= 0 && !e->slain && shows(&g->enemy[e->twin]) ? &g->enemy[e->twin] : NULL;
    if (half) {
        if (half->view_x < left) left = half->view_x;
        if (half->view_y < top) top = half->view_y;
    }
    for (int i = part.first; i < part.last; i++) {
        if (part.last - part.first == 1 || !shows(&g->enemy[i])) continue;
        if (g->enemy[i].view_x < left) left = g->enemy[i].view_x;
        if (g->enemy[i].view_y < top) top = g->enemy[i].view_y;
    }
    if (e->view_x - left + SPRITE > PAINT_W || e->view_y - top + SPRITE > PAINT_H) return false; /* torn apart at the screen's edge */
    memset(whole, 0, sizeof *whole);
    for (int i = part.first; i < part.last; i++)
        if (part.last - part.first == 1 || shows(&g->enemy[i])) add(g, rom, &g->enemy[i], left, top, whole);
    if (half) add(g, rom, half, left, top, whole);

    *as = kind;
    *corner_x = left;
    *corner_y = top;
    return true;
}

bool art_creature(const Game *g, const Rom *rom, const Enemy *e, Color out[VIEW_H][VIEW_W]) {
    static Picture whole;
    int kind, left, top;
    if (!compose(g, rom, e, &whole, &kind, &left, &top)) return false;
    draw_painted(g, rom, kind, &whole, e, left, top, out);
    return true;
}

const Picture *art_creature_paint(const Game *g, const Rom *rom, const Enemy *e, int *kind) {
    static Picture whole;
    int left, top;
    if (!compose(g, rom, e, &whole, kind, &left, &top)) return NULL;
    return painted(*kind, art_dyed(g), &whole);
}

void art_holy_flame(const Game *g, const Rom *rom, int frame, int x, int y, Color out[VIEW_H][VIEW_W]) {
    static Picture whole;
    const Enemy e = { .frame = (uint8_t)frame, .view_x = (int16_t)x, .view_y = (uint8_t)y };
    memset(&whole, 0, sizeof whole);
    add(g, rom, &e, x, y, &whole);
    draw_painted(g, rom, KIND_HOLY_FLAME, &whole, &e, x, y, out);
}
