#include "scenery.h"

#include "world.h"

#include <string.h>

/* A screen is painted in three steps. Its dots, 0 to 3 as in the original's tiles, are
 * copied with a margin from the screens beside it. Each dot gets a kind: what it is a
 * part of. Then every kind is painted with a palette and a level, 0 (black) to 3. */
enum { W = VIEW_W, H = SCREEN_ROWS * 8, EDGE = 24, FRAMES = 4, NO_PALETTE = -1 };

typedef enum {
    FLOOR, WALL, LEFT, RIGHT, FRONT, FRONT_LEFT, FRONT_RIGHT, BROKEN, DOOR, GLASS,
    FACE, STAIRS, STAIRS_EDGE, FIXTURE, PLANT, LADDER, LIP,
    WATER, SHORE, WINDOW, IDOL, DEMON, FRAME,
    LOW_WALL, BARK, FLAME, ARCH, RING
} Kind;
#define BIT(kind) (1u << (kind))

typedef uint8_t Plane[H + EDGE * 2][W + EDGE * 2];
typedef struct {
    const Room *room;
    int screen, frame;
    Plane dots, tiles, kinds;
    uint8_t level[H][W], palette[H][W];
    int8_t use[SCREEN_ROWS][SCREEN_COLS]; /* the palette a tile must use */
    uint8_t colors[4][3];
} Canvas;

static int dot(const Canvas *c, int x, int y) { return c->dots[y + EDGE][x + EDGE]; }
static int tile(const Canvas *c, int x, int y) { return c->tiles[y + EDGE][x + EDGE]; }
static int kind(const Canvas *c, int x, int y) { return c->kinds[y + EDGE][x + EDGE]; }

static void put(Canvas *c, int x, int y, int palette, int level) {
    c->palette[y][x] = (uint8_t)palette;
    c->level[y][x] = (uint8_t)(level < 0 ? 0 : level > 3 ? 3 : level);
}

/* The whole tile takes this palette, whatever else is in it. */
static void own(Canvas *c, int x, int y, int palette) { c->use[y / 8][x / 8] = (int8_t)palette; }

/* How far below something else a dot lies, when that is at most `most` lines; else 0. */
static int under(const Canvas *c, int x, int y, unsigned these, unsigned above, int most) {
    for (int i = 1; i <= most; i++) {
        const unsigned up = BIT(kind(c, x, y - i));
        if (up & above) return i;
        if (!(up & these)) return 0;
    }
    return 0;
}

/* Stones between lines: lit along the top and left, dark along the bottom and right. */
static int stone(const Canvas *c, int x, int y, int line, int body) {
    if (dot(c, x, y) == line) return 0;
    if (dot(c, x, y + 1) == line) return body - 1;
    if (dot(c, x, y - 1) == line) return body + 1;
    if (dot(c, x + 1, y) == line) return body - 1;
    return dot(c, x - 1, y) == line ? body + 1 : body;
}

/* Ground: the original's black dots become small pits with a soft rim. */
static int ground(const Canvas *c, int x, int y, int body, int rim) {
    if (dot(c, x, y) == 0) return 1;
    return dot(c, x - 1, y) == 0 || dot(c, x, y - 1) == 0 ? rim : body;
}

/* What each tile's four dots are parts of. Later lines go over earlier ones. */
typedef struct { uint8_t from, to, kind[4]; } Part;
#define ALL(k) { k, k, k, k }

/* ---- the castle's rooms (28-2F), and the shops with the same tiles ---- */
enum { STONE_COLORS, FLOOR_COLORS, GLASS_COLORS, WOOD_COLORS };

static const Part castle_parts[] = {
    { 0x00, 0xFF, ALL(WALL) },
    { 0x5C, 0x5F, ALL(FLOOR) }, { 0x60, 0x63, ALL(FLOOR) }, { 0x65, 0x65, ALL(FLOOR) }, { 0x67, 0x67, ALL(FLOOR) }, { 0xB1, 0xB1, ALL(FLOOR) },
    { 0x3C, 0x3F, { BROKEN, BROKEN, BROKEN, FLOOR } },
    { 0xCC, 0xCD, ALL(FRONT) }, { 0xB4, 0xB7, ALL(FRONT) }, { 0xD4, 0xD7, ALL(FRONT) }, { 0xEC, 0xEF, { FRONT, FRONT, FRONT, FLOOR } },
    { 0xD0, 0xD1, ALL(FRONT_LEFT) }, { 0xF2, 0xF3, { FRONT_LEFT, FRONT_LEFT, FRONT_LEFT, FLOOR } },
    { 0xCE, 0xCF, ALL(FRONT_RIGHT) }, { 0xF0, 0xF1, { FRONT_RIGHT, FRONT_RIGHT, FRONT_RIGHT, FLOOR } },
    { 0x82, 0x82, ALL(LEFT) }, { 0x86, 0x86, ALL(LEFT) }, { 0xD8, 0xDB, ALL(LEFT) }, { 0xF8, 0xFB, ALL(LEFT) },
    { 0x83, 0x83, { LEFT, LEFT, LEFT, FLOOR } }, { 0x87, 0x87, { LEFT, LEFT, LEFT, FLOOR } }, { 0xF5, 0xF5, { LEFT, LEFT, LEFT, FLOOR } },
    { 0x80, 0x80, ALL(RIGHT) }, { 0x84, 0x84, ALL(RIGHT) }, { 0xBC, 0xBF, ALL(RIGHT) }, { 0xDC, 0xDF, ALL(RIGHT) },
    { 0x81, 0x81, { RIGHT, RIGHT, RIGHT, FLOOR } }, { 0x85, 0x85, { RIGHT, RIGHT, RIGHT, FLOOR } }, { 0xF7, 0xF7, { RIGHT, RIGHT, RIGHT, FLOOR } },
    { 0x9B, 0x9B, { WALL, WALL, WALL, FLOOR } }, { 0x9D, 0x9D, { WALL, WALL, WALL, FLOOR } },
    { 0xC0, 0xC7, ALL(DOOR) }, { 0xE0, 0xE7, ALL(DOOR) },
    { 0xE3, 0xE3, { DOOR, DOOR, DOOR, FLOOR } }, { 0xE5, 0xE5, { DOOR, DOOR, DOOR, FLOOR } }
};

/* Tiles with a window in them, by its frame. */
static bool has_glass(int t) {
    return t == 0x6D || t == 0x6F || (t >= 0x8C && t <= 0x8F) || (t >= 0x70 && t <= 0x73) || t == 0x90 || t == 0x92 ||
           (t >= 0xD8 && t <= 0xDF) || (t >= 0xF8 && t <= 0xFB) || (t >= 0xBC && t <= 0xBF);
}

/* Black with the frame on both sides. */
static bool is_pane(const Canvas *c, int x, int y) {
    int left = 1, right = 1;
    if (dot(c, x, y)) return false;
    while (left < EDGE && !dot(c, x - left, y)) left++;
    while (right < EDGE && !dot(c, x + right, y)) right++;
    return dot(c, x - left, y) == 1 && dot(c, x + right, y) == 1;
}

static void paint_glass(Canvas *c, int col, int row) {
    bool any = false;
    for (int y = row * 8; y < row * 8 + 8; y++)
        for (int x = col * 8; x < col * 8 + 8; x++) any = any || is_pane(c, x, y);
    if (!any) return;
    own(c, col * 8, row * 8, GLASS_COLORS);
    for (int y = row * 8; y < row * 8 + 8; y++)
        for (int x = col * 8; x < col * 8 + 8; x++) {
            const int d = dot(c, x, y);
            if (is_pane(c, x, y)) c->level[y][x] = dot(c, x, y - 1) == 1 || dot(c, x - 1, y) == 1 ? 0 : 2; /* in the frame's shadow */
            else c->level[y][x] = d == 1 ? 3 : d ? 1 : 0;
        }
}

/* Planks that share a tile with the floor use its darkest color. */
static void dim_planks(Canvas *c, int col, int row) {
    for (int y = row * 8; y < row * 8 + 8; y++)
        for (int x = col * 8; x < col * 8 + 8; x++) if (c->palette[y][x] == WOOD_COLORS) c->level[y][x] = c->level[y][x] > 1;
}

static void paint_castle(Canvas *c, int x, int y) {
    const int d = dot(c, x, y), k = kind(c, x, y);
    const unsigned floor = BIT(FLOOR);
    const bool shop = c->room->palette[1] == 0x11;
    int v;
    switch (k) {
    case WALL:
        v = d == 0 ? 0 : d == 1 ? (dot(c, x, y - 1) == 1 ? 2 : 3) : dot(c, x, y + 1) == 0 ? 1 : 2;
        put(c, x, y, STONE_COLORS, y < 28 || (y < 44 && y % 4 < 2) ? v - 1 : v); /* dark toward the ceiling */
        break;
    case LEFT:
    case RIGHT: { /* planks, each one rounded */
        const int side = k == RIGHT;
        v = d == 0 ? 0 : d == 1 ? 3 : dot(c, x - 1, y) == 0 ? 2 + side : dot(c, x + 1, y) == 0 ? 1 : 1 + side;
        put(c, x, y, WOOD_COLORS, side && y < 32 && v > 1 ? v - 1 : v);
        break;
    }
    case FLOOR:
        v = tile(c, x, y) >= 0x3C && tile(c, x, y) <= 0x3F ? 3 : ground(c, x, y, 3, 2);
        if (under(c, x, y, floor, ~floor, 2)) v = 1;
        else if (under(c, x, y, floor, ~floor, 4) && v > 2) v = 2;
        put(c, x, y, FLOOR_COLORS, v);
        break;
    case DOOR: /* a gilded frame */
        put(c, x, y, FLOOR_COLORS, d == 1 ? ((tile(c, x, y) & ~0x21) == 0xC0 && x % 8 < 3 ? 3 : 2) : d == 2 ? 1 : d);
        own(c, x, y, FLOOR_COLORS);
        break;
    default: { /* the front: d is already lit from the upper left */
        static const uint8_t level[4] = { 0, 2, 1, 3 };
        v = d == 1 && (dot(c, x, y - 1) == 0 || dot(c, x - 1, y) == 0) ? 3 : level[d];
        if (k == FRONT_LEFT) v = d == 2 ? 1 : v - 1;
        put(c, x, y, shop ? GLASS_COLORS : FLOOR_COLORS, v);
    }
    }
}

/* ---- the hall where the game begins (26) ---- */
enum { PANEL_COLORS, LAWN_COLORS, WATER_COLORS, ROCK_COLORS };

static const Part hall_parts[] = {
    { 0x00, 0xFF, ALL(WALL) },
    { 0xA4, 0xA7, ALL(FRONT) }, { 0xC4, 0xCB, ALL(LEFT) },
    { 0xE4, 0xE4, { LEFT, LEFT, LEFT, FLOOR } }, { 0xE7, 0xE7, { LEFT, LEFT, LEFT, FLOOR } }, { 0xE9, 0xEA, { LEFT, LEFT, LEFT, FLOOR } },
    { 0x89, 0x89, ALL(STAIRS) }, { 0xC1, 0xC1, ALL(SHORE) }, { 0xC3, 0xC3, ALL(SHORE) },
    { 0xB0, 0xBF, ALL(DEMON) }, { 0xD0, 0xD7, ALL(IDOL) }, { 0xF0, 0xF7, ALL(IDOL) },
    { 0xCC, 0xCF, ALL(WINDOW) }, { 0xEC, 0xEF, ALL(WINDOW) },
    { 0x97, 0x97, ALL(FRAME) }, { 0xE5, 0xE6, ALL(FRAME) }, { 0xE8, 0xE8, ALL(FRAME) }, { 0xEB, 0xEB, ALL(FRAME) }
};

enum { POOL_TOP = 96, POOL_BOTTOM = 128, HALL_FLOOR_END = 192 };

/* The pool and the floor share their tiles, so the line tells them apart. */
static int hall_kind(int k, int y) {
    if (k == WALL && y >= POOL_TOP && y < HALL_FLOOR_END) k = FLOOR;
    return k == FLOOR && y < POOL_BOTTOM ? WATER : k;
}

static void paint_hall(Canvas *c, int x, int y) {
    static const int8_t glint[FRAMES][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { -1, 1 } };
    const int d = dot(c, x, y);
    const unsigned pool = BIT(WATER) | BIT(SHORE);
    int v;
    switch (kind(c, x, y)) {
    case WALL:
    case LEFT:
        v = d == 1 ? stone(c, x, y, 0, 2) : d == 2 ? 1 : d;
        if (d == 1 && dot(c, x - 1, y) == 0 && v == 1) v = 1;
        put(c, x, y, PANEL_COLORS, kind(c, x, y) == WALL && y < 32 && v > 1 ? v - 1 : v);
        break;
    case FLOOR:
        put(c, x, y, LAWN_COLORS, y == POOL_BOTTOM ? 2 : ground(c, x, y, 3, 2));
        own(c, x, y, LAWN_COLORS);
        break;
    case WATER: {
        const int8_t *g = glint[c->frame], deep = (int8_t)under(c, x, y, pool, ~pool, 4);
        v = deep ? (deep <= 2 ? 0 : 1) : d == 0 ? 1 : dot(c, x - g[0], y - g[1]) == 0 ? 3 : 2;
        put(c, x, y, WATER_COLORS, v);
        break;
    }
    case SHORE: /* the stairs' slanting edge */
        put(c, x, y, ROCK_COLORS, d == 1 ? 2 : d == 2 || (d && y < POOL_TOP + 4) ? 1 : d);
        own(c, x, y, ROCK_COLORS);
        break;
    case STAIRS:
        put(c, x, y, LAWN_COLORS, d == 2 ? 1 : dot(c, x, y - 1) == 2 ? 3 : 2);
        break;
    case IDOL:
        v = d == 1 ? 2 : d == 2 ? 1 : d;
        if (d == 2 && ((dot(c, x, y - 1) == 0 && y % 32 < 6) || (dot(c, x - 1, y) == 0 && x % 32 < 6))) v = 3;
        put(c, x, y, ROCK_COLORS, v);
        own(c, x, y, ROCK_COLORS);
        break;
    case DEMON: put(c, x, y, PANEL_COLORS, d == 1 ? 2 : d == 2 ? 3 : d); break;
    case FRAME: put(c, x, y, LAWN_COLORS, d == 2 ? 1 : d); own(c, x, y, LAWN_COLORS); break;
    case WINDOW: put(c, x, y, WATER_COLORS, d == 3 ? ((x + y) % 32 > 13 ? 2 : 3) : d ? 1 : 0); own(c, x, y, WATER_COLORS); break;
    default: /* boulders: 1 is the lit rim */
        v = d == 1 ? (dot(c, x, y - 1) == 2 ? 0 : dot(c, x - 1, y) == 0 && dot(c, x, y + 1) != 0 ? 3 : 2) : d == 2 ? 1 : d;
        put(c, x, y, ROCK_COLORS, y == HALL_FLOOR_END ? 0 : v);
    }
}

/* ---- the courtyard (00) ---- */
enum { MOSS_COLORS, GRASS_COLORS, EARTH_COLORS, FIRE_COLORS };

static const Part yard_parts[] = {
    { 0x00, 0xFF, ALL(FRONT) },
    { 0x64, 0x77, ALL(WALL) }, { 0x4C, 0x53, ALL(BARK) }, { 0x5D, 0x5D, ALL(BARK) }, { 0x5F, 0x5F, ALL(BARK) }, { 0x61, 0x61, ALL(BARK) }, { 0x63, 0x63, ALL(BARK) },
    { 0x2C, 0x30, ALL(LOW_WALL) }, { 0x32, 0x32, ALL(LOW_WALL) }, { 0x60, 0x60, { LOW_WALL, LOW_WALL, FLOOR, LOW_WALL } },
    { 0x28, 0x2B, ALL(RIGHT) }, { 0x84, 0x87, ALL(LEFT) },
    { 0x44, 0x47, ALL(FLOOR) }, { 0x9C, 0x9F, ALL(FLOOR) }, { 0x54, 0x54, ALL(FLOOR) }, { 0x56, 0x56, ALL(FLOOR) }, { 0x58, 0x58, ALL(FLOOR) }, { 0x5A, 0x5A, ALL(FLOOR) },
    { 0x88, 0x88, { LEFT, LEFT, FLOOR, LEFT } }, { 0x8B, 0x8B, { LEFT, LEFT, FLOOR, LEFT } }, { 0x90, 0x90, { LEFT, LEFT, FLOOR, LEFT } },
    { 0x93, 0x93, { LEFT, LEFT, FLOOR, LEFT } }, { 0xA1, 0xA1, { LEFT, LEFT, FLOOR, LEFT } },
    { 0x8D, 0x8E, { RIGHT, RIGHT, FLOOR, RIGHT } }, { 0x95, 0x96, { RIGHT, RIGHT, FLOOR, RIGHT } }, { 0xA3, 0xA3, { RIGHT, RIGHT, FLOOR, RIGHT } },
    { 0x78, 0x83, ALL(FLAME) }
};

/* The Holy Flame's ring keeps its picture, and light pulses inside it. */
static void paint_ring(Canvas *c, int x, int y) {
    enum { FIRST = 0x78, WIDE = 48, TALL = 16 };
    static const uint8_t reach[FRAMES] = { 13, 15, 17, 15 }, eye[FRAMES] = { 1, 2, 3, 2 };
    const int t = tile(c, x, y) - FIRST, rx = t / 2 * 8 + x % 8, ry = t % 2 * 8 + y % 8, d = dot(c, x, y);
    const int far = (rx * 2 - WIDE + 1) * (rx * 2 - WIDE + 1) / 5 + (ry * 2 - 13) * (ry * 2 - 13);
    bool left = false, right = false;
    for (int i = 0; i < WIDE; i++)
        if (dot(c, x - rx + i, y) == 0) *(i < rx ? &left : &right) = true;
    int v = d == 0 ? 0 : d == 1 ? 1 : d == 3 ? eye[c->frame] : 2;
    if (d == 2 && far < 23) v = c->frame ? 3 : 2;
    else if (d == 2 && left && right && ry > 0 && ry < TALL - 3 && far < reach[c->frame] * reach[c->frame]) v = 3;
    put(c, x, y, FIRE_COLORS, v);
    own(c, x, y, FIRE_COLORS);
}

static void paint_yard(Canvas *c, int x, int y) {
    static const uint8_t level[4] = { 0, 1, 3, 2 };
    const int d = dot(c, x, y), k = kind(c, x, y);
    const unsigned floor = BIT(FLOOR) | BIT(FLAME);
    int v = level[d];
    switch (k) {
    case FLOOR: {
        v = ground(c, x, y, 2, 3);
        if (under(c, x, y, floor, ~floor, 3)) v = 1;
        else if (!(BIT(kind(c, x, y + 1)) & floor)) v = 3; /* the edge of a drop */
        put(c, x, y, GRASS_COLORS, v);
        own(c, x, y, GRASS_COLORS);
        break;
    }
    case FLAME: paint_ring(c, x, y); break;
    case BARK:
        put(c, x, y, EARTH_COLORS, d == 0 ? 0 : d == 1 ? 1 : dot(c, x - 1, y) == 1 ? 3 : 2);
        own(c, x, y, EARTH_COLORS);
        break;
    case LEFT:
    case RIGHT:
        if (d != 3) v = k == RIGHT;
        else v = dot(c, x, y + 1) != 3 ? 1 : dot(c, x, y - 1) != 3 ? 2 + (k == RIGHT) : 2;
        put(c, x, y, EARTH_COLORS, v);
        break;
    default: /* 1 is stone and 3 the lit top of the one below */
        if (d == 1 && dot(c, x, y + 1) == 3) v = 0;
        if (d == 3 && dot(c, x + 1, y) == 1 && dot(c, x, y + 1) == 1) v = 3;
        if (k == WALL && y < 16 && v > 1) v--;
        put(c, x, y, k == FRONT ? EARTH_COLORS : MOSS_COLORS, v);
    }
}

/* ---- putting a screen together ---- */
typedef struct {
    const Part *parts;
    int count;
    void (*paint)(Canvas *c, int x, int y);
} Style;
#define STYLE(name) { name##_parts, sizeof name##_parts / sizeof *name##_parts, paint_##name }
static const Style castle = STYLE(castle), hall = STYLE(hall), yard = STYLE(yard);

static const Style *style_of(int id) {
    if (id == 0 || id == 0x16 || id == 0x25) return &yard;
    if (id == ROOM_START || id == 0x27) return &hall;
    if ((id >= 0x28 && id <= 0x37) || id == ROOM_MAZE_SHOP) return &castle;
    return 0;
}

/* New palettes by the first color of the original's, which tells its rooms apart. */
typedef struct { uint8_t first, colors[4][3]; } Theme;
static const Theme yard_theme = { 0x08, { { 0x08, 0x18, 0x28 }, { 0x18, 0x28, 0x38 }, { 0x07, 0x17, 0x28 }, { 0x16, 0x28, 0x38 } } };
static const Theme hall_theme = { 0x2B, { { 0x0C, 0x1B, 0x2B }, { 0x1B, 0x2B, 0x3B }, { 0x1C, 0x2C, 0x3C }, { 0x1C, 0x2B, 0x2C } } };
static const Theme castle_themes[] = {
    { 0x27, { { 0x07, 0x17, 0x27 }, { 0x17, 0x27, 0x37 }, { 0x07, 0x01, 0x27 }, { 0x07, 0x06, 0x17 } } },
    { 0x2A, { { 0x0B, 0x1B, 0x2A }, { 0x1B, 0x2A, 0x38 }, { 0x08, 0x01, 0x2A }, { 0x08, 0x07, 0x18 } } },
    { 0x2B, { { 0x0C, 0x1C, 0x2B }, { 0x1C, 0x2B, 0x3B }, { 0x0C, 0x01, 0x2B }, { 0x0C, 0x0B, 0x1B } } },
    { 0x20, { { 0x0C, 0x00, 0x10 }, { 0x00, 0x10, 0x37 }, { 0x07, 0x01, 0x10 }, { 0x07, 0x06, 0x17 } } },
    { 0x11, { { 0x0C, 0x1B, 0x2B }, { 0x08, 0x18, 0x28 }, { 0x01, 0x11, 0x21 }, { 0x0C, 0x0B, 0x1B } } },
    { 0 }
};

static const Theme *theme_of(const Style *s, const Room *room) {
    if (s == &yard) return &yard_theme;
    if (s == &hall) return &hall_theme;
    const Theme *t = castle_themes;
    while (t[1].first && t->first != room->palette[1]) t++;
    return t;
}

/* Copies the dots and tiles, reaching into the screens next to this one. */
static void copy_dots(Canvas *c) {
    const Room *room = c->room;
    for (int y = -EDGE; y < H + EDGE; y++)
        for (int x = -EDGE; x < W + EDGE; x++) {
            int s = c->screen, px = x, py = y;
            if (room->mode == MODE_TALL && y < 0) s++, py += H;
            else if (room->mode == MODE_TALL && y >= H) s--, py -= H;
            else if (room->mode == MODE_WIDE) s += (x + W) / W - 1, px = (x + W) % W;
            px = px < 0 ? 0 : px >= W ? W - 1 : px;
            py = py < 0 ? 0 : py >= H ? H - 1 : py;
            const int t = room->tile[py / 8][(s & (ROOM_SCREENS - 1)) * SCREEN_COLS + px / 8];
            const uint8_t *row = room->chr + 0x1000 + t * 16 + py % 8;
            c->tiles[y + EDGE][x + EDGE] = (uint8_t)t;
            c->dots[y + EDGE][x + EDGE] = (uint8_t)((row[0] >> (7 - px % 8) & 1) | (row[8] >> (7 - px % 8) & 1) << 1);
        }
}

static void set_kinds(Canvas *c, const Style *s) {
    uint8_t of[256][4];
    for (int i = 0; i < s->count; i++)
        for (int t = s->parts[i].from; t <= s->parts[i].to; t++) memcpy(of[t], s->parts[i].kind, 4);
    for (int y = 0; y < H + EDGE * 2; y++)
        for (int x = 0; x < W + EDGE * 2; x++) {
            const int k = of[c->tiles[y][x]][c->dots[y][x]];
            c->kinds[y][x] = (uint8_t)(s == &hall ? hall_kind(k, y - EDGE) : k);
        }
}

/* The palette most of a tile's dots ask for. */
static int most_used(const Canvas *c, int col, int row) {
    int count[4] = { 0 }, best = 0;
    if (c->use[row][col] != NO_PALETTE) return c->use[row][col];
    for (int y = row * 8; y < row * 8 + 8; y++)
        for (int x = col * 8; x < col * 8 + 8; x++) if (c->level[y][x]) count[c->palette[y][x]]++;
    for (int i = 1; i < 4; i++) if (count[i] > count[best]) best = i;
    return best;
}

static void paint(Canvas *c, const Style *s, const Theme *theme, SceneryScreen out) {
    copy_dots(c);
    set_kinds(c, s);
    memset(c->use, NO_PALETTE, sizeof c->use);
    memcpy(c->colors, theme->colors, sizeof c->colors);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) s->paint(c, x, y);
    for (int row = 0; row < SCREEN_ROWS; row++)
        for (int col = 0; col < SCREEN_COLS; col++) {
            if (s == &castle && has_glass(tile(c, col * 8, row * 8))) paint_glass(c, col, row);
            const int used = most_used(c, col, row);
            const uint8_t *colors = c->colors[used];
            if (s == &castle && used == FLOOR_COLORS) dim_planks(c, col, row);
            for (int y = row * 8; y < row * 8 + 8; y++)
                for (int x = col * 8; x < col * 8 + 8; x++) out[y][x] = c->level[y][x] ? colors[c->level[y][x] - 1] : 0x0F;
        }
}

const SceneryScreen *scenery_screen(const Room *room, int screen, uint8_t clock) {
    static Room kept;
    static SceneryScreen picture[FRAMES][ROOM_SCREENS];
    static bool done[FRAMES][ROOM_SCREENS];
    static Canvas canvas;
    const Style *style = style_of(room->id);
    if (!style) return 0;
    if (kept.id != room->id || kept.mode != room->mode || memcmp(kept.tile, room->tile, sizeof kept.tile) ||
        memcmp(kept.palette, room->palette, 16) || memcmp(kept.chr + 0x1000, room->chr + 0x1000, 0x1000)) {
        kept = *room;
        memset(done, 0, sizeof done);
    }
    const int frame = style == &hall || style == &yard ? clock >> 3 & (FRAMES - 1) : 0;
    screen &= ROOM_SCREENS - 1;
    if (!done[frame][screen]) {
        canvas.room = room;
        canvas.screen = screen;
        canvas.frame = frame;
        paint(&canvas, style, theme_of(style, room), picture[frame][screen]);
        done[frame][screen] = true;
    }
    return &picture[frame][screen];
}
