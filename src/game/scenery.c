#include "scenery.h"

#include "rich_room.h"
#include "scenery_art.h"
#include "world.h"

#include <string.h>

/* A whole room is painted at once, laid out as the prince walks it. Every dot of the
 * original's picture first gets a kind: which part of the room it belongs to. New
 * stonework is laid over each kind, then come shadows, firelight and furniture. Until
 * the last step a dot is a palette and a level, 0 (black) to 3. Then every 8x8 tile
 * keeps the one palette that changes it least, or the one that was asked for. */
enum { SCREEN_H = SCREEN_ROWS * 8, DOTS = ROOM_SCREENS * VIEW_W * SCREEN_H, FRAMES = 4, ANY = -1, NEVER = 0xFF };

#define BIT(kind) (1u << (kind))

typedef struct {
    const Room *room;
    int w, h, frame;
    uint8_t dot[DOTS], tile[DOTS / 64], kind[DOTS], palette[DOTS], level[DOTS], depth[DOTS];
    uint8_t art[DOTS], dims[DOTS], matter[DOTS]; /* for the 16-bit graphics, see RichRoom */
    uint8_t plain[2][2]; /* from and to which tile a wall is bare */
    int8_t use[DOTS / 64]; /* the palette a tile must take, or ANY */
    uint8_t colors[4][4];
    int angel_x, angel_y; /* where the statue of the Holy Flame is, or ANY */
} Canvas;

#define AT(plane, x, y) c->plane[(y) * c->w + (x)]
#define EACH_DOT for (int y = 0; y < c->h; y++) for (int x = 0; x < c->w; x++)

static bool is(const Canvas *c, int x, int y, unsigned kinds) { return kinds >> AT(kind, x, y) & 1; }
static int tile_at(const Canvas *c, int x, int y) { return c->tile[y / 8 * (c->w / 8) + x / 8]; }

static void put(Canvas *c, int x, int y, int palette, int level) {
    AT(palette, x, y) = (uint8_t)palette;
    AT(level, x, y) = (uint8_t)level;
    AT(art, x, y) = (uint8_t)level;
    AT(dims, x, y) = 0;
    AT(matter, x, y) = MATTER_STONE;
}

/* What a picture shows is made of. */
static Matter matter_of(const Picture *art) {
    static const struct { const Picture *art; Matter matter; } all[] = {
        { &courses_art, MATTER_STONE }, { &side_wall_art, MATTER_STONE }, { &big_side_wall_art, MATTER_STONE }, { &foundation_art, MATTER_STONE }, { &tower_wall_art, MATTER_STONE },
        { &tower_side_art, MATTER_STONE }, { &yard_wall_art, MATTER_STONE }, { &small_rubble_art, MATTER_STONE }, { &slabs_art, MATTER_STONE }, { &flagstones_art, MATTER_STONE },
        { &panel_art, MATTER_STONE }, { &cliff_art, MATTER_CLIFF }, { &grass_art, MATTER_GRASS }, { &water_art, MATTER_WATER },
        { &door_art, MATTER_DOOR }, { &low_door_art, MATTER_DOOR }, { &left_arch_art, MATTER_DOOR }, { &right_arch_art, MATTER_DOOR },
        { &window_art, MATTER_GLASS }, { &low_window_art, MATTER_GLASS }, { &slit_art, MATTER_GLASS }, { &left_window_art, MATTER_GLASS }, { &right_window_art, MATTER_GLASS },
        { &angel_art, MATTER_MARBLE }, { &hall_column_art, MATTER_MARBLE },
        { &ladder_art, MATTER_WOOD }, { &wooden_door_art, MATTER_WOOD }, { &stump_art, MATTER_WOOD }, { &roots_art, MATTER_WOOD }, { &cross_art, MATTER_WOOD },
        { &barred_gateway_art, MATTER_IRON }, { &bars_art, MATTER_IRON }, { &grate_art, MATTER_IRON }, { &chain_art, MATTER_IRON }, { &iron_ring_art, MATTER_IRON }, { &armor_art, MATTER_IRON },
        { &skull_art, MATTER_BONE }, { &bush_art, MATTER_BUSH }, { &boulder_art, MATTER_BOULDER }, { &demon_art, MATTER_MASONRY }, { &well_art, MATTER_MASONRY }, { &hole_art, MATTER_HOLE },
    };
    if (art >= torch_art && art < torch_art + FRAMES) return MATTER_FIRE;
    if (art >= wall_fire_art && art < wall_fire_art + FRAMES) return MATTER_FIRE;
    if (art >= holy_fire_art && art < holy_fire_art + FRAMES) return MATTER_HOLY_FIRE;
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) if (all[i].art == art) return all[i].matter;
    return MATTER_PLAIN;
}

/* Not a shadow but black by itself. */
static void blacken(Canvas *c, int x, int y) { AT(art, x, y) = AT(level, x, y) = 0; }

static void dim(Canvas *c, int x, int y, int lowest) {
    AT(dims, x, y)++;
    if (AT(level, x, y) > lowest) AT(level, x, y)--;
}

/* Half a shade is every other line: the television turns a checkerboard into stripes. */
static void dim_half(Canvas *c, int x, int y, int lowest) {
    if (y % 2 == 0) dim(c, x, y, lowest);
}

/* Makes every tile that the rectangle touches take this palette. */
static void own(Canvas *c, int x, int y, int w, int h, int palette) {
    for (int row = (y < 0 ? 0 : y) / 8; row * 8 < y + h && row * 8 < c->h; row++)
        for (int col = (x < 0 ? 0 : x) / 8; col * 8 < x + w && col * 8 < c->w; col++) c->use[row * (c->w / 8) + col] = (int8_t)palette;
}

/* The same for every tile with a dot of these kinds, and of those too if any are given. */
static void own_kinds(Canvas *c, unsigned kinds, unsigned also, int palette) {
    for (int row = 0; row < c->h; row += 8)
        for (int col = 0; col < c->w; col += 8) {
            unsigned seen = 0;
            for (int i = 0; i < 64; i++) seen |= BIT(AT(kind, col + i % 8, row + i / 8));
            if (seen & kinds && (!also || seen & also)) own(c, col, row, 8, 8, palette);
        }
}

/* ---- stonework ---- */

/* Lays a repeating picture over these kinds. shear 1 or -1 makes its courses climb at
 * 45 degrees; slant leans its upright joints instead. */
static void lay(Canvas *c, unsigned kinds, int palette, const Picture *art, int shear, int slant) {
    const Matter matter = matter_of(art);
    EACH_DOT if (is(c, x, y, kinds)) {
        const int px = x + slant * y + c->h * 8, py = y + shear * x + c->w * 8;
        put(c, x, y, palette, art->dots[py % art->h * art->w + px % art->w] - '0');
        AT(matter, x, y) = (uint8_t)matter;
    }
}

static void dim_kinds(Canvas *c, unsigned kinds, int lowest) {
    EACH_DOT if (is(c, x, y, kinds)) dim(c, x, y, lowest);
}

/* ---- shadows ---- */

/* Sets each dot's depth: how many lines these kinds have run on since the kinds above
 * them ended, from 1. Elsewhere it is NEVER. */
static void measure(Canvas *c, unsigned kinds, unsigned above) {
    for (int x = 0; x < c->w; x++) {
        int d = NEVER;
        for (int y = 0; y < c->h; y++) {
            if (!is(c, x, y, kinds)) d = NEVER;
            else if (y && !is(c, x, y - 1, kinds)) d = is(c, x, y - 1, above) ? 1 : NEVER;
            else if (d < NEVER - 1) d++;
            AT(depth, x, y) = (uint8_t)d;
        }
    }
}

/* The shadow of the walls on the floor below and to the right of them. */
static void shade_floor(Canvas *c, int deep, int soft, int lowest) {
    measure(c, BIT(FLOOR), ~BIT(FLOOR));
    for (int y = 0; y < c->h; y++)
        for (int x = 0, left = NEVER; x < c->w; x++) {
            if (!is(c, x, y, BIT(FLOOR))) { left = 0; continue; }
            if (left < NEVER) left++;
            const int d = left + 1 < AT(depth, x, y) ? left + 1 : AT(depth, x, y);
            if (d <= deep) dim(c, x, y, lowest);
            else if (d <= soft) dim_half(c, x, y, lowest);
        }
}

/* The dark under the ceiling: whole down to the line `full`, half down to `half`. */
static void shade_ceiling(Canvas *c, unsigned kinds, int full, int half) {
    EACH_DOT if (y < half && is(c, x, y, kinds)) {
        if (y < full) dim(c, x, y, 0);
        else dim_half(c, x, y, 0);
    }
}

/* The thick stone edge where the floor ends above a front wall. */
static void edge_floor(Canvas *c, unsigned fronts, int palette) {
    static const uint8_t level[7] = { 0, 3, 3, 2, 1, 0, 0 };
    measure(c, fronts, BIT(FLOOR));
    EACH_DOT {
        const int d = AT(depth, x, y);
        if (d <= 6) put(c, x, y, palette, d >= 2 && d <= 4 && x % 16 == 15 ? 0 : level[d]);
        else if (d < 11) dim_half(c, x, y, 0);
    }
}

/* ---- furniture ---- */

static void draw(Canvas *c, int x0, int y0, int palette, const Picture *art) {
    const Matter matter = matter_of(art);
    for (int j = 0; j < art->h; j++)
        for (int i = 0; i < art->w; i++) {
            const char dot = art->dots[j * art->w + i];
            const int x = x0 + i, y = y0 + j;
            if (dot == '.' || x < 0 || y < 0 || x >= c->w || y >= c->h) continue;
            put(c, x, y, palette, dot != 'd' ? dot - '0' : AT(level, x, y) > 1 ? 1 : AT(level, x, y));
            AT(matter, x, y) = (uint8_t)matter;
        }
}

static void furnish(Canvas *c, int x, int y, int palette, const Picture *art) {
    draw(c, x, y, palette, art);
    own(c, x, y, art->w, art->h, palette);
}

/* Goes through the places of a tile, which marks a piece of furniture's upper left. */
static bool find(const Canvas *c, int tile, int *x, int *y) {
    const int cols = c->w / 8;
    for (int i = *y < 0 ? 0 : *y / 8 * cols + *x / 8 + 1; i < cols * c->h / 8; i++)
        if (c->tile[i] == tile) return *x = i % cols * 8, *y = i / cols * 8, true;
    return false;
}
#define EACH_PLACE(tile) for (int x = -1, y = -1; find(c, tile, &x, &y);)

static void furnish_all(Canvas *c, int tile, int palette, const Picture *art) {
    EACH_PLACE(tile) furnish(c, x, y, palette, art);
}

/* ---- firelight ---- */

static void add_fire(Fires *f, int x, int y) {
    if (f->count == MOST_FIRES) return;
    f->x[f->count] = (int16_t)x;
    f->top[f->count] = 0;
    f->bottom[f->count] = DOTS / VIEW_W;
    f->y[f->count++] = (int16_t)y;
}

/* Is the nearest fire further off than this many hundredths of `reach` dots? */
static int fire_distance(const Fires *f, int x, int y) {
    int best = 1 << 28;
    for (int i = 0; i < f->count; i++) {
        if (y < f->top[i] || y >= f->bottom[i]) continue;
        const int dx = x - f->x[i], dy = y - f->y[i], d = dx * dx * 100 + dy * dy * 121;
        if (d < best) best = d;
    }
    return best;
}
static bool beyond(int distance, int hundredths, int reach) { return distance > hundredths * reach / 100 * (hundredths * reach / 100) * 100; }

static bool all_kind(const Canvas *c, int x0, int y0, int w, int h, unsigned kinds) {
    if (x0 < 0 || y0 < 0 || x0 + w > c->w || y0 + h > c->h) return false;
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++) if (!is(c, x, y, kinds)) return false;
    return true;
}

/* Cold walls get darker away from the fires, and take on the fire's color near them. */
static Fires walls_lit; /* by these, for the 16-bit graphics */
static void light_walls(Canvas *c, const Fires *f, unsigned walls, int warm, int reach) {
    walls_lit = *f;
    EACH_DOT if (is(c, x, y, walls)) {
        const int d = fire_distance(f, x, y);
        if (beyond(d, 100, reach)) dim(c, x, y, 0);
        else if (beyond(d, 80, reach)) dim_half(c, x, y, 0);
        if (beyond(d, 190, reach)) dim_half(c, x, y, 0);
        if (!beyond(fire_distance(f, x / 8 * 8 + 4, y / 8 * 8 + 4), 92, reach)) AT(palette, x, y) = (uint8_t)warm;
    }
}

/* ---- rooms of cold stone, which torches light in the room's own color ---- */
enum { COLD, GROUND, WARM, GLASS };

static void build_stone(Canvas *c) {
    lay(c, BIT(WALL), COLD, &courses_art, 0, 0);
    lay(c, BIT(ROUGH), COLD, &small_rubble_art, 0, 0);
    lay(c, BIT(LEFT), COLD, &side_wall_art, 1, 0);
    lay(c, BIT(RIGHT), COLD, &side_wall_art, -1, 0);
    lay(c, BIT(FRONT), COLD, &foundation_art, 0, 0);
    lay(c, BIT(FRONT_LEFT), COLD, &foundation_art, -1, 0);
    lay(c, BIT(FRONT_RIGHT), COLD, &foundation_art, 1, 0);
    dim_kinds(c, BIT(LEFT) | BIT(FRONT_LEFT) | BIT(ROUGH), 0);
    lay(c, BIT(FLOOR), GROUND, &slabs_art, 0, 0);
    EACH_DOT if (is(c, x, y, BIT(VOID))) put(c, x, y, COLD, 0);
}

static bool bare_wall(const Canvas *c, int x0, int y0, int w, int h) {
    if (!all_kind(c, x0, y0, w, h, BIT(WALL))) return false;
    for (int y = y0; y < y0 + h; y += 8)
        for (int x = x0; x < x0 + w; x += 8) {
            const int t = tile_at(c, x, y);
            if ((t < c->plain[0][0] || t > c->plain[0][1]) && (t < c->plain[1][0] || t > c->plain[1][1])) return false;
        }
    return true;
}

/* Torches need a bare piece of wall. */
static void hang(const Canvas *c, Fires *torches, int x, int y) {
    if (bare_wall(c, x, y - 8, 8, 32)) add_fire(torches, x, y);
}

static void hang_by_door(const Canvas *c, Fires *torches, int x, int y) {
    hang(c, torches, x - 16, (y - 2) & ~7);
    hang(c, torches, x + 40, (y - 2) & ~7);
}

/* More of them low on the walls, wherever the next one is far away. */
static bool near_one(const Fires *f, int x, int y) {
    for (int i = 0; f && i < f->count; i++) {
        const int dx = x - f->x[i], dy = y - f->y[i];
        if (dx > -120 && dx < 120 && dy > -56 && dy < 56) return true;
    }
    return false;
}
static void hang_along(const Canvas *c, Fires *torches, const Fires *glow) {
    for (int x = 8; x < c->w - 8; x += 8)
        for (int foot = 48; foot < c->h; foot += 8) {
            if (!is(c, x, foot, BIT(FLOOR)) || !is(c, x, foot - 1, BIT(WALL))) continue;
            const int y = foot - 40;
            if (!near_one(torches, x, y) && !near_one(glow, x, y) && bare_wall(c, x - 8, y - 8, 24, 40)) add_fire(torches, x, y);
        }
}

/* Light and shadow, and the stone edges of the floor. Glow is other light than torches. */
static void light_stone(Canvas *c, const Fires *torches, const Fires *glow) {
    const unsigned walls = BIT(WALL) | BIT(LEFT) | BIT(RIGHT) | BIT(ROUGH);
    Fires fires = { 0 };
    for (int i = 0; i < torches->count; i++) add_fire(&fires, torches->x[i] + 4, torches->y[i] + 6);
    for (int i = 0; glow && i < glow->count; i++) add_fire(&fires, glow->x[i], glow->y[i]);
    for (int i = 0; i < fires.count; i++) { /* none shines through a floor */
        int top = fires.y[i], bottom = fires.y[i];
        while (top && is(c, fires.x[i], top - 1, walls)) top--;
        while (bottom < c->h && is(c, fires.x[i], bottom, walls)) bottom++;
        fires.top[i] = (int16_t)top;
        fires.bottom[i] = (int16_t)(bottom + 48); /* side walls reach further down */
    }
    light_walls(c, &fires, walls, WARM, 60);
    shade_ceiling(c, walls, 16, 40);
    shade_floor(c, 3, 7, 0);
    edge_floor(c, BIT(FRONT) | BIT(FRONT_LEFT) | BIT(FRONT_RIGHT) | BIT(BROKEN), COLD);
}

static void draw_torches(Canvas *c, const Fires *torches) {
    for (int i = 0; i < torches->count; i++) {
        draw(c, torches->x[i], torches->y[i], WARM, &torch_art[c->frame]);
        own(c, torches->x[i], torches->y[i], 8, 8, WARM);
    }
}

/* A thin column or a corner post: eight levels from left to right, for 8 lines. */
static void post(Canvas *c, int x, int y, int palette, const char *levels) {
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++) put(c, x + i, y + j, palette, levels[i] - '0');
}

/* What each tile's four dots are parts of. Later lines go over earlier ones. */
typedef struct { uint8_t from, to, kind[4]; } Part;
#define ALL(k) { k, k, k, k }

/* ---- the castle's rooms (28-2F), and the shops with the same tiles ---- */
static const Part castle_parts[] = {
    { 0x00, 0xFF, ALL(WALL) },
    { 0x5C, 0x5F, ALL(FLOOR) }, { 0x60, 0x63, ALL(FLOOR) }, { 0x65, 0x65, ALL(FLOOR) }, { 0x67, 0x67, ALL(FLOOR) }, { 0xB1, 0xB1, ALL(FLOOR) },
    { 0x3C, 0x3F, ALL(BROKEN) }, { 0xFF, 0xFF, ALL(VOID) },
    { 0xCC, 0xCD, ALL(FRONT) }, { 0xB4, 0xB7, ALL(FRONT) }, { 0xD4, 0xD7, ALL(FRONT) }, { 0xEC, 0xEF, { FRONT, FRONT, FRONT, FLOOR } },
    { 0xD0, 0xD1, ALL(FRONT_LEFT) }, { 0xF2, 0xF3, { FRONT_LEFT, FRONT_LEFT, FRONT_LEFT, FLOOR } },
    { 0xCE, 0xCF, ALL(FRONT_RIGHT) }, { 0xF0, 0xF1, { FRONT_RIGHT, FRONT_RIGHT, FRONT_RIGHT, FLOOR } },
    { 0x82, 0x82, ALL(LEFT) }, { 0x86, 0x86, ALL(LEFT) }, { 0xD8, 0xDB, ALL(LEFT) }, { 0xF8, 0xFB, ALL(LEFT) },
    { 0x83, 0x83, { LEFT, LEFT, LEFT, FLOOR } }, { 0x87, 0x87, { LEFT, LEFT, LEFT, FLOOR } }, { 0xF5, 0xF5, { LEFT, LEFT, LEFT, FLOOR } },
    { 0x80, 0x80, ALL(RIGHT) }, { 0x84, 0x84, ALL(RIGHT) }, { 0xBC, 0xBF, ALL(RIGHT) }, { 0xDC, 0xDF, ALL(RIGHT) },
    { 0x81, 0x81, { RIGHT, RIGHT, RIGHT, FLOOR } }, { 0x85, 0x85, { RIGHT, RIGHT, RIGHT, FLOOR } }, { 0xF7, 0xF7, { RIGHT, RIGHT, RIGHT, FLOOR } },
    { 0x9B, 0x9B, { WALL, WALL, WALL, FLOOR } }, { 0x9D, 0x9D, { WALL, WALL, WALL, FLOOR } },
    { 0xE3, 0xE3, { WALL, WALL, WALL, FLOOR } }, { 0xE5, 0xE5, { WALL, WALL, WALL, FLOOR } },
    { 0x89, 0x89, { WALL, WALL, WALL, FLOOR } }, { 0x8B, 0x8B, { WALL, WALL, WALL, FLOOR } }
};

static void paint_castle(Canvas *c) {
    Fires torches = { 0 };
    build_stone(c);
    EACH_PLACE(0xC0) hang_by_door(c, &torches, x, y);
    EACH_PLACE(0xB8) if (y == 0) hang(c, &torches, x - 40, 72), hang(c, &torches, x + 40, 72); /* a shop */
    if (!torches.count || c->w > VIEW_W) hang_along(c, &torches, 0);
    const Room *room = c->room;
    Fires glow = { 0 }; /* light falls out of a shop's doorway */
    if (room->shop_row && room->mode == MODE_WIDE) add_fire(&glow, room->shop_col * 8 + 16, room->shop_row * 8 + 20);
    light_stone(c, &torches, &glow);

    /* a broken edge: loose floor stones over a black drop */
    static const uint8_t teeth[16] = { 5, 3, 1, 4, 6, 2, 1, 3, 5, 6, 3, 1, 2, 4, 1, 3 };
    measure(c, BIT(BROKEN), ~BIT(BROKEN));
    EACH_DOT if (is(c, x, y, BIT(BROKEN))) {
        const int d = AT(depth, x, y), long_ = teeth[x / 2 % 16], loose = x % 11 == 3;
        int v = d < long_ - 1 || (d == long_ - 1 && x % 2) ? 2 : d <= long_ ? 1 : 0;
        if (loose && (d == 7 || d == 8)) v = 9 - d;
        put(c, x, y, GROUND, v);
    }
    own_kinds(c, BIT(BROKEN), 0, GROUND);
    own_kinds(c, BIT(FLOOR), BIT(FRONT_LEFT) | BIT(FRONT_RIGHT), GROUND);
    EACH_DOT if ((tile_at(c, x, y) & 0xFC) == 0xEC && !is(c, x, y, BIT(FLOOR))) blacken(c, x, y); /* a path's shadow */

    EACH_PLACE(0x82) post(c, x, y, COLD, "01123210");
    EACH_PLACE(0x80) post(c, x, y, COLD, "01232210");
    EACH_PLACE(0x91) {
        post(c, x, y, COLD, "02332210");
        if (y % 64 == 56) { /* a ring around the column */
            static const char ring[6][9] = { "02332210", "13333330", "12322110", "10000000", "12322110", "11111110" };
            for (int i = 0; i < 48; i++) AT(level, x + i % 8, y + i / 8) = (uint8_t)(ring[i / 8][i % 8] - '0');
        }
    }
    EACH_PLACE(0xB1) draw(c, x - 1, y - 4, COLD, &foot_art);
    furnish_all(c, 0x6C, COLD, &frieze_art);
    furnish_all(c, 0x6E, COLD, &frieze_art);
    furnish_all(c, 0x88, COLD, &pillar_art);
    EACH_PLACE(0x89) draw(c, x, y, COLD, &pillar_foot_art);
    EACH_DOT if (is(c, x, y, BIT(VOID))) { /* the counter of a shop, with a rim of wood */
        const int near = !is(c, x - 2, y, BIT(VOID)) || !is(c, x, y - 2, BIT(VOID)) ? 3 : !is(c, x + 2, y, BIT(VOID)) || !is(c, x, y + 2, BIT(VOID)) ? 1 : 0;
        put(c, x, y, WARM, near);
        own(c, x, y, 1, 1, WARM);
    }
    furnish_all(c, 0xC0, WARM, &door_art);
    draw_torches(c, &torches);
    EACH_PLACE(0xB8) furnish(c, x, y, COLD, &ladder_art);
    EACH_PLACE(0xB9) furnish(c, x, y, COLD, &ladder_art);
    furnish_all(c, 0x78, COLD, &armor_art);
    furnish_all(c, 0x6D, GLASS, &window_art);
    furnish_all(c, 0x70, GLASS, &slit_art);
    furnish_all(c, 0xB4, GLASS, &window_art);
    for (int side = 0; side < 2; side++)
        EACH_PLACE(side ? 0xBC : 0xD8) {
            draw(c, x, y - 4, GLASS, side ? &right_window_art : &left_window_art);
            own(c, x, y, 16, 32, GLASS);
        }
}

/* ---- the hall where the game begins (26) ---- */
enum { PANELS, LAWN, POOL, CURB };
enum { POOL_TOP = 96, POOL_BOTTOM = 128, CURB_END = 136, HALL_FLOOR_END = 192 };

static const Part hall_parts[] = {
    { 0x00, 0xFF, ALL(WALL) },
    { 0xA4, 0xA7, ALL(FRONT) }, { 0xC4, 0xCB, ALL(LEFT) },
    { 0xE4, 0xE4, { LEFT, LEFT, LEFT, FLOOR } }, { 0xE7, 0xE7, { LEFT, LEFT, LEFT, FLOOR } }, { 0xE9, 0xEA, { LEFT, LEFT, LEFT, FLOOR } },
    { 0x89, 0x89, ALL(STAIRS) }, { 0xC1, 0xC1, { STAIRS_EDGE, STAIRS, STAIRS, WATER } }, { 0xC3, 0xC3, { STAIRS_EDGE, STAIRS, STAIRS, WATER } }
};

/* The pool and the floor share their tiles, so the line tells them apart. */
static void sort_hall(Canvas *c) {
    EACH_DOT {
        uint8_t *k = &AT(kind, x, y);
        if (*k == WALL && y >= POOL_TOP && y < HALL_FLOOR_END) *k = FLOOR;
        if (*k == FLOOR && y < POOL_BOTTOM) *k = WATER;
        if (*k == LEFT && x >= c->w / 2) *k = RIGHT;
    }
}

static void paint_hall(Canvas *c) {
    enum { REACH = 74 };
    const unsigned walls = BIT(WALL) | BIT(LEFT) | BIT(RIGHT);
    sort_hall(c);
    lay(c, BIT(WALL), PANELS, &panel_art, 0, 0);
    lay(c, BIT(LEFT), PANELS, &big_side_wall_art, 1, 0);
    dim_kinds(c, BIT(LEFT), 0);
    lay(c, BIT(RIGHT), PANELS, &big_side_wall_art, -1, 0);
    lay(c, BIT(FRONT), CURB, &foundation_art, 0, 0);

    static const uint8_t drift[FRAMES] = { 0, 2, 4, 2 }, step[8] = { 3, 2, 2, 2, 1, 1, 0, 0 };
    measure(c, BIT(WATER), ~BIT(WATER));
    for (int y = 0; y < c->h; y++)
        for (int x = 0, left = NEVER; x < c->w; x++) {
            if (!is(c, x, y, BIT(FLOOR))) left = 0;
            else if (left < NEVER) left++;
            if (is(c, x, y, BIT(FLOOR)) && y < CURB_END) { /* a stone rim along the pool */
                put(c, x, y, CURB, x % 16 == 0 && y > POOL_BOTTOM ? 0 : y < POOL_BOTTOM + 2 ? 3 : y < POOL_BOTTOM + 4 ? 2 : y < POOL_BOTTOM + 6 ? 1 : 0);
            } else if (is(c, x, y, BIT(FLOOR))) { /* polished squares in two tones, some with a cut diamond */
                const int cx = x % 32, cy = y % 16, light = (x / 32 + y / 16) % 2 == 0;
                const int off = (cx > 16 ? cx - 16 : 16 - cx) + (cy * 2 > 15 ? cy * 2 - 15 : 15 - cy * 2);
                put(c, x, y, LAWN, off < 7 ? 2 - light : cx == 0 || cy == 15 ? 0 : 1 + light + (cy == 0));
                if (left <= 3) dim(c, x, y, 0);
            } else if (is(c, x, y, BIT(WATER))) {
                const int px = x + (y / 4 % 2 ? -1 : 1) * drift[c->frame] + 64, d = AT(depth, x, y);
                put(c, x, y, POOL, water_art.dots[y % 32 * 64 + px % 64] - '0');
                if (d <= 5) dim(c, x, y, 0);
                else if (d <= 9) dim_half(c, x, y, 0);
            } else if (is(c, x, y, BIT(STAIRS))) put(c, x, y, PANELS, step[y % 8]);
            else if (is(c, x, y, BIT(STAIRS_EDGE))) put(c, x, y, PANELS, 0);
        }
    for (int x = 0; x < c->w; x += 8) if (is(c, x, POOL_BOTTOM + 7, BIT(FLOOR))) own(c, x, POOL_BOTTOM, 8, 8, CURB);
    shade_ceiling(c, walls, 10, 28);
    edge_floor(c, BIT(FRONT), CURB);

    Fires glow = { 0 };
    EACH_PLACE(0xE0) if (y == 0) furnish(c, x, y, CURB, &hall_column_art);
    furnish_all(c, 0xD0, CURB, &framed_face_art);
    for (int barred = 0; barred < 2; barred++)
        EACH_PLACE(barred ? 0xB8 : 0xB0) {
            furnish(c, x, y, CURB, barred ? &barred_gateway_art : &gateway_art);
            add_fire(&glow, x + 16, y + 28);
        }
    EACH_PLACE(0xCC) {
        furnish(c, x, y, POOL, &window_art);
        add_fire(&glow, x + 8, y + 16);
    }
    EACH_DOT if (is(c, x, y, walls) && AT(palette, x, y) == PANELS) {
        const int d = fire_distance(&glow, x, y);
        if (beyond(d, 105, REACH)) dim(c, x, y, 0);
        else if (beyond(d, 75, REACH)) dim_half(c, x, y, 0);
    }
}

/* ---- the courtyard (00, 16) ---- */
enum { MASONRY, GRASS, CLIFF, FIRE };

static const Part yard_parts[] = {
    { 0x00, 0xFF, ALL(FRONT) },
    { 0x64, 0x77, ALL(WALL) }, { 0x4C, 0x53, ALL(WALL) }, { 0x5D, 0x5D, ALL(WALL) }, { 0x5F, 0x5F, ALL(WALL) }, { 0x61, 0x61, ALL(WALL) }, { 0x63, 0x63, ALL(WALL) },
    { 0x2C, 0x30, ALL(LOW_WALL) }, { 0x32, 0x32, ALL(LOW_WALL) }, { 0x60, 0x60, { LOW_WALL, LOW_WALL, FLOOR, LOW_WALL } },
    { 0x28, 0x2B, ALL(RIGHT) }, { 0x84, 0x87, ALL(LEFT) },
    { 0x44, 0x47, ALL(FLOOR) }, { 0x9C, 0x9F, ALL(FLOOR) }, { 0x54, 0x54, ALL(FLOOR) }, { 0x56, 0x56, ALL(FLOOR) }, { 0x58, 0x58, ALL(FLOOR) }, { 0x5A, 0x5A, ALL(FLOOR) },
    { 0x88, 0x88, { LEFT, LEFT, FLOOR, LEFT } }, { 0x8B, 0x8B, { LEFT, LEFT, FLOOR, LEFT } }, { 0x90, 0x90, { LEFT, LEFT, FLOOR, LEFT } },
    { 0x93, 0x93, { LEFT, LEFT, FLOOR, LEFT } }, { 0xA1, 0xA1, { LEFT, LEFT, FLOOR, LEFT } },
    { 0x8D, 0x8E, { RIGHT, RIGHT, FLOOR, RIGHT } }, { 0x95, 0x96, { RIGHT, RIGHT, FLOOR, RIGHT } }, { 0xA3, 0xA3, { RIGHT, RIGHT, FLOOR, RIGHT } },
    { 0x78, 0x83, ALL(FLOOR) }
};

static void paint_trunk(Canvas *c, int x0, int y0, int lines, bool foot) {
    static const char bark[] = "01233232212212111010";
    for (int j = 0; j < lines; j++) {
        const int y = y0 + j, half = 10 + (foot ? j / 2 : 0), wave = y % 57, bend = wave >= 4 && wave <= 24 ? 1 : wave >= 32 && wave <= 53 ? -1 : 0;
        for (int i = 0; i < 32; i++) {
            const int off = 2 * i - 31, far = off < 0 ? -off : off; /* twice the distance from the middle */
            if (far > half * 2 + 3) continue;
            if (far > half * 2) { blacken(c, x0 + i, y); continue; }
            int k = (off + half * 2) * 20 / (half * 4);
            if (k > 2 && k < 17) k += bend;
            int v = bark[k > 19 ? 19 : k] - '0';
            if (v >= 2 && (i * 5 + y / 6 * 3) % 7 == 0 && y % 6 < 5) v--;
            put(c, x0 + i, y, CLIFF, v);
        }
    }
    own(c, x0, y0, 32, lines, CLIFF);
}

/* Ivy hangs from the top of the far wall. */
static void paint_ivy(Canvas *c, int x0) {
    static const uint8_t length[4] = { 24, 48, 40, 16 };
    static const char leaf[4][5] = { "2320", "2210", "1210", "0100" };
    if (!all_kind(c, x0, 0, 32, 64, BIT(WALL))) return;
    for (int y = 0; y < 64; y += 8)
        for (int x = x0; x < x0 + 32; x += 8) if (tile_at(c, x, y) < 0x64) return; /* a tree */
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < length[i]; j++)
            for (int a = 0; a < 8; a++) {
                const int x = x0 + i * 8 + a, off = a < 4 ? 7 - 2 * a : 2 * a - 7;
                if (j > length[i] - 9 && off > length[i] - j) blacken(c, x, j);
                else put(c, x, j, GRASS, (x * 37 + j * 91 + x * j * 7) % 11 ? leaf[j % 4][(a + j / 4 % 2 * 2) % 4] - '0' : 0);
            }
        own(c, x0 + i * 8, 0, 8, length[i], GRASS);
    }
}

/* The angel over the Holy Flame reaches this far left of the ring, and above it. */
enum { ANGEL_LEFT = 56, ANGEL_ABOVE = 72 };

/* The marble, and the fire and the gold: each has whole 8x8 tiles of its own. */
static void paint_holy_flame(Canvas *c, int x0, int y0) {
    c->angel_x = x0;
    c->angel_y = y0;
    const Picture *layers[2] = { &angel_art, &holy_fire_art[c->frame] };
    for (int i = 0; i < 2; i++) {
        const int palette = i ? FIRE : MASONRY;
        draw(c, x0, y0, palette, layers[i]);
        for (int d = 0; d < layers[i]->w * layers[i]->h; d++)
            if (layers[i]->dots[d] != '.') own(c, x0 + d % layers[i]->w, y0 + d / layers[i]->w, 1, 1, palette);
    }
}

static void paint_yard(Canvas *c) {
    static const uint8_t blade[16] = { 3, 4, 5, 3, 2, 4, 6, 4, 3, 5, 4, 2, 3, 5, 3, 4 };
    lay(c, BIT(WALL), MASONRY, &yard_wall_art, 0, 0);
    dim_kinds(c, BIT(WALL), 0);
    lay(c, BIT(FRONT), CLIFF, &cliff_art, 0, 0);
    lay(c, BIT(LEFT), CLIFF, &cliff_art, -1, 0);
    dim_kinds(c, BIT(LEFT), 0);
    lay(c, BIT(RIGHT), CLIFF, &cliff_art, 1, 0);
    lay(c, BIT(LOW_WALL), MASONRY, &foundation_art, 0, 0);
    lay(c, BIT(FLOOR), GRASS, &grass_art, 0, 0);
    shade_floor(c, 2, 5, 1);
    own_kinds(c, BIT(FLOOR), ~BIT(FLOOR), GRASS);

    /* grass hangs over every drop */
    measure(c, BIT(FRONT) | BIT(LEFT) | BIT(RIGHT) | BIT(LOW_WALL), BIT(FLOOR));
    EACH_DOT {
        const int d = AT(depth, x, y), hang = blade[x % 16];
        if (d <= hang) put(c, x, y, GRASS, d == 1 ? 3 : d >= hang - 1 ? 1 : 2);
        else if (d <= 8) blacken(c, x, y);
        else if (d <= 13) dim_half(c, x, y, 0);
        if (d <= 6) own(c, x, y, 1, 1, GRASS);
    }
    int angel = -1, ring = -1;
    angel = find(c, 0x78, &angel, &ring) ? angel - ANGEL_LEFT : -c->w; /* no ivy on it */
    for (int x = 24; x < c->w; x += 96) {
        const int left = (x + x * 7 % 41) / 8 * 8;
        if (left + 32 <= angel || left >= angel + angel_art.w) paint_ivy(c, left);
    }
    EACH_PLACE(0x4C) paint_trunk(c, x, y, 16, false);
    EACH_PLACE(0x4D) paint_trunk(c, x, y, 8, true);
    EACH_PLACE(0x54) {
        draw(c, x, y, CLIFF, &roots_art);
        for (int i = 0; i < 256; i++) {
            const int px = x + i % 32, py = y + i / 32;
            if (AT(palette, px, py) == GRASS && AT(level, px, py) == 3) AT(level, px, py) = 2;
        }
    }
    furnish_all(c, 0x37, CLIFF, &ladder_art);
    furnish_all(c, 0x68, MASONRY, &low_door_art);
    furnish_all(c, 0x34, MASONRY, &low_door_art);
    furnish_all(c, 0x33, MASONRY, &parapet_art);
    furnish_all(c, 0x35, MASONRY, &parapet_post_art);
    furnish_all(c, 0x31, MASONRY, &parapet_post_art);
    EACH_PLACE(0x78) paint_holy_flame(c, x - ANGEL_LEFT, y - ANGEL_ABOVE);
}

/* ---- the towers' ledges (01-07, 17, 18, 1C-20, 39) ---- */
enum { BRICKS, LEDGE, MOSS, STONE };

static const Part ledge_parts[] = {
    { 0x00, 0xFF, ALL(MIXED) },
    { 0x30, 0x37, ALL(FLOOR) }, { 0x44, 0x47, ALL(FLOOR) }, { 0xA8, 0xB3, ALL(FLOOR) }, { 0xD8, 0xDF, ALL(FLOOR) }, { 0xF8, 0xFF, ALL(FLOOR) },
    { 0x28, 0x28, ALL(WALL) }, { 0x2A, 0x2A, ALL(WALL) }, { 0x38, 0x43, ALL(WALL) }, { 0x48, 0x48, ALL(WALL) }, { 0x4B, 0x4B, ALL(WALL) }, { 0x4D, 0x4D, ALL(WALL) },
    { 0x57, 0x5B, ALL(WALL) }, { 0x51, 0x52, ALL(ROUGH) }, { 0x5C, 0x5F, ALL(ROUGH) }, { 0x60, 0x63, ALL(LEFT) }, { 0x80, 0x81, ALL(LEFT) },
    { 0x4A, 0x4A, ALL(STAIRS) }, { 0x50, 0x50, ALL(STAIRS) },
    { 0x49, 0x49, { STAIRS_EDGE, WALL, STAIRS, STAIRS } }, { 0x4C, 0x4C, { STAIRS_EDGE, WALL, STAIRS, STAIRS } },
    { 0x53, 0x53, { STAIRS_EDGE, WALL, STAIRS, STAIRS } }, { 0x56, 0x56, { STAIRS_EDGE, WALL, STAIRS, STAIRS } },
    { 0x4E, 0x4F, { FLOOR, FLOOR, FLOOR, STAIRS } }, { 0x54, 0x55, { FLOOR, FLOOR, FLOOR, STAIRS } },
    { 0x6A, 0x6F, ALL(BUTTRESS) }, { 0x71, 0x72, { FLOOR, FLOOR, FLOOR, BUTTRESS } }, { 0x75, 0x76, { FLOOR, FLOOR, FLOOR, BUTTRESS } },
    { 0x78, 0x78, { FLOOR, FLOOR, FLOOR, BUTTRESS } }, { 0x7B, 0x7B, { FLOOR, FLOOR, FLOOR, BUTTRESS } },
    { 0x7C, 0x7F, ALL(WALL) }, { 0x94, 0xA7, ALL(WALL) }, { 0xB4, 0xD7, ALL(WALL) }, { 0xE0, 0xF7, ALL(WALL) }
};

static void paint_ledge(Canvas *c) {
    const unsigned walls = BIT(WALL) | BIT(ROUGH);
    lay(c, BIT(WALL), BRICKS, &tower_wall_art, 0, 0);
    lay(c, BIT(ROUGH), BRICKS, &small_rubble_art, 0, 0);
    dim_kinds(c, walls, 0);
    lay(c, BIT(LEFT), BRICKS, &tower_side_art, -1, 0);
    lay(c, BIT(BUTTRESS), BRICKS, &tower_side_art, 1, 0);
    lay(c, BIT(FLOOR), LEDGE, &flagstones_art, 0, -1);
    EACH_DOT {
        if (is(c, x, y, BIT(LEFT)) && x < 16) dim(c, x, y, 0);
        else if (is(c, x, y, BIT(LEFT)) && x < 22) dim_half(c, x, y, 0);
        if (is(c, x, y, BIT(STAIRS_EDGE))) put(c, x, y, BRICKS, 0);
        if (is(c, x, y, BIT(STAIRS))) { /* those with high numbers climb to the left */
            static const uint8_t step[8] = { 0, 0, 0, 2, 2, 2, 2, 1 };
            put(c, x, y, LEDGE, step[(tile_at(c, x, y) >= 0x50 ? x + y : x - y + c->h) % 8]);
        }
    }
    shade_floor(c, 2, 5, 1);

    /* a ledge is as thick as a slab, and throws a shadow on the wall below */
    static const uint8_t slab[6] = { 0, 2, 1, 1, 0, 0 };
    measure(c, walls | BIT(STAIRS_EDGE), BIT(FLOOR));
    EACH_DOT {
        const int d = AT(depth, x, y);
        if (d <= 5) put(c, x, y, d <= 3 ? LEDGE : BRICKS, d <= 3 && x % 16 == 7 ? 0 : slab[d]);
        else if (d <= 10) dim(c, x, y, 0);
        else if (d <= 14) dim_half(c, x, y, 0);
    }
    own_kinds(c, BIT(FLOOR), ~BIT(FLOOR), LEDGE);

    for (int face = 0; face < 2; face++) /* chains */
        EACH_PLACE(face ? 0x80 : 0x28) {
            static const char link[8][6] = { "0330.", "3003.", "3003.", "0220.", ".02..", ".02..", ".02..", "0220." };
            for (int i = 0; i < 128 && y + i / 8 < c->h; i++) {
                const char dot = i % 8 && i % 8 < 6 ? link[(y + i / 8) % 8][i % 8 - 1] : '.';
                put(c, x + i % 8, y + i / 8, BRICKS, dot == '.' ? 0 : dot - '0');
            }
        }
    furnish_all(c, 0xAC, MOSS, &boulder_art);
    furnish_all(c, 0xB0, MOSS, &boulder_art);
    furnish_all(c, 0xD8, MOSS, &bush_art);
    furnish_all(c, 0xA8, STONE, &stump_art);
    furnish_all(c, 0x34, STONE, &well_art);
    furnish_all(c, 0x98, STONE, &cross_art);
    EACH_PLACE(0x58) draw(c, x, y, BRICKS, &hole_art);
    furnish_all(c, 0x9C, STONE, &low_slit_art);
    furnish_all(c, 0x94, STONE, &low_window_art);
    furnish_all(c, 0x7C, STONE, &bars_art);
    furnish_all(c, 0xC8, STONE, &low_door_art);
    furnish_all(c, 0xD0, STONE, &wooden_door_art);
    furnish_all(c, 0xA0, STONE, &demon_art);
    EACH_PLACE(0x38) { /* as high as the wall is */
        int below = 0;
        while (y + 32 + below < c->h && (tile_at(c, x, y + 32 + below) & 0xFE) == 0x6A) below += 8;
        for (; below >= 0; below -= 8) furnish(c, x, y + below, STONE, &grate_art);
    }
}

/* ---- the upper towers (08-0E, 19-1B, 21-24) ---- */
#define SIDE(from, to) { from, to, { LEFT, LEFT, FLOOR, LEFT } }

static const Part tower_parts[] = {
    { 0x00, 0xFF, ALL(WALL) },
    { 0x28, 0x2B, ALL(FLOOR) }, { 0x30, 0x37, ALL(LEFT) }, { 0x58, 0x5F, ALL(LEFT) }, { 0x44, 0x47, ALL(FRONT) }, { 0x4C, 0x4F, ALL(FRONT) },
    SIDE(0x39, 0x3A), SIDE(0x3C, 0x3C), SIDE(0x3F, 0x3F), SIDE(0xA0, 0xA3), SIDE(0xC1, 0xC3), SIDE(0xE0, 0xE3), SIDE(0xC4, 0xC7),
    { 0x51, 0x57, { ROUGH, ROUGH, FLOOR, WALL } }, { 0x70, 0x77, { ROUGH, ROUGH, FRONT, WALL } }, { 0x7C, 0x7F, ALL(ROUGH) }
};

static void draw_pillars(Canvas *c, int shaft, int foot) {
    furnish_all(c, shaft, COLD, &pillar_art);
    EACH_PLACE(foot) {
        if (tile_at(c, x + 8, y) != foot + 2) continue; /* a corner of the room */
        draw(c, x, y, COLD, &pillar_foot_art);
        own(c, x, y, 16, 8, COLD);
    }
}

static void paint_tower(Canvas *c) {
    Fires torches = { 0 }, glow = { 0 };
    EACH_DOT if (is(c, x, y, BIT(LEFT)) && x >= c->w / 2) AT(kind, x, y) = RIGHT;
    build_stone(c);
    EACH_PLACE(0x94) hang_by_door(c, &torches, x, y);
    EACH_PLACE(0xDC) if (tile_at(c, x, y + 8) == 0xDD) add_fire(&glow, x + 8, y + 13);
    hang_along(c, &torches, &glow);
    light_stone(c, &torches, &glow);

    measure(c, BIT(WALL) | BIT(LEFT) | BIT(RIGHT), BIT(FRONT)); /* the next floor's shadow */
    EACH_DOT {
        if (AT(depth, x, y) <= 8) dim(c, x, y, 0);
        else if (AT(depth, x, y) <= 14) dim_half(c, x, y, 0);
    }
    draw_torches(c, &torches);
    EACH_PLACE(0x48) draw(c, x, y, COLD, &hole_art);
    draw_pillars(c, 0xCC, 0xEC);
    furnish_all(c, 0xCD, COLD, &pillar_art);
    furnish_all(c, 0x68, COLD, &bars_art);
    furnish_all(c, 0x78, GLASS, &low_window_art);
    furnish_all(c, 0x6C, GLASS, &low_window_art);
    furnish_all(c, 0x90, GLASS, &window_art);
    furnish_all(c, 0xE9, COLD, &loophole_art);
    furnish_all(c, 0xEB, COLD, &loophole_art);
    furnish_all(c, 0x94, WARM, &low_door_art);
    furnish_all(c, 0x88, COLD, &framed_face_art);
    furnish_all(c, 0xD0, COLD, &skull_art);
    furnish_all(c, 0xF0, COLD, &idol_art);
    furnish_all(c, 0xD4, COLD, &iron_ring_art);
    furnish_all(c, 0xD8, COLD, &chain_art);
    EACH_PLACE(0xDC) {
        if (tile_at(c, x, y + 8) == 0xDD) furnish(c, x, y, WARM, &wall_fire_art[c->frame]);
        else furnish(c, x, y, COLD, &statue_art);
    }
    furnish_all(c, 0x7C, COLD, &ladder_art);
    furnish_all(c, 0x7D, COLD, &ladder_art);
}

/* ---- the bells' rooms (0F-15) and the Final Tower (3A-3C) ---- */
static const Part bell_parts[] = {
    { 0x00, 0xFF, ALL(WALL) },
    { 0xB0, 0xB3, ALL(FLOOR) }, { 0xB4, 0xB7, ALL(FRONT) }, { 0xDC, 0xDF, ALL(FRONT) },
    { 0xB8, 0xBB, ALL(LEFT) }, { 0xA0, 0xA3, ALL(LEFT) }, { 0xBC, 0xBF, ALL(RIGHT) }, { 0xFC, 0xFF, ALL(RIGHT) },
    SIDE(0xD5, 0xD6), SIDE(0xC6, 0xC6), { 0xD8, 0xD8, { RIGHT, RIGHT, FLOOR, RIGHT } }, { 0xDB, 0xDB, { RIGHT, RIGHT, FLOOR, RIGHT } }, { 0xC7, 0xC7, { RIGHT, RIGHT, FLOOR, RIGHT } },
    { 0xC1, 0xC3, { ROUGH, ROUGH, FLOOR, ROUGH } }, { 0xD7, 0xD7, ALL(ROUGH) }, { 0xD9, 0xD9, ALL(ROUGH) }
};

static void paint_bell(Canvas *c) {
    enum { DOOR_X = 112, DOOR_Y = 64, FRONT_Y = 192 };
    Fires torches = { 0 }, glow = { 0 };
    EACH_DOT { /* where the side walls meet the floor, a clean line */
        const int t = tile_at(c, x, y);
        if (t == 0xD5 || t == 0xD6 || t == 0xC6) AT(kind, x, y) = x % 8 + y % 8 >= 7 ? FLOOR : LEFT;
        if (t == 0xD8 || t == 0xDB || t == 0xC7) AT(kind, x, y) = y % 8 >= x % 8 ? FLOOR : RIGHT;
    }
    EACH_DOT if (y >= FRONT_Y && is(c, x, y, BIT(LEFT) | BIT(RIGHT))) AT(kind, x, y) = ROUGH; /* beside the ladder down */
    build_stone(c);
    hang_by_door(c, &torches, DOOR_X, DOOR_Y);
    EACH_PLACE(0xE4) add_fire(&glow, x + 16, y + 20); /* it is bright behind the door */
    light_stone(c, &torches, &glow);
    draw_torches(c, &torches);
    EACH_PLACE(0xE0) draw(c, x, y, COLD, &hole_art);
    EACH_PLACE(0xA0) draw(c, x, y, COLD, &hole_art);
    EACH_PLACE(0xFC) draw(c, x, y, COLD, &hole_art);
    furnish_all(c, 0xE4, WARM, &door_art);
    EACH_PLACE(0xF6) for (int i = 0; i < 4; i++) furnish(c, x, y + i * 8, COLD, &ladder_art);
    furnish_all(c, 0xD7, COLD, &ladder_art);
}

/* ---- the dungeons (38) ---- */
static const Part dungeon_parts[] = {
    { 0x00, 0xFF, ALL(WALL) },
    { 0x40, 0x47, ALL(LEFT) }, { 0xAC, 0xAF, ALL(LEFT) }, { 0x48, 0x4F, ALL(RIGHT) }, { 0x68, 0x6B, ALL(RIGHT) },
    { 0x51, 0x52, { LEFT, LEFT, LEFT, FLOOR } }, { 0x54, 0x57, { RIGHT, RIGHT, RIGHT, FLOOR } }, { 0x89, 0x89, { WALL, WALL, WALL, FLOOR } }, { 0x8B, 0x8B, { WALL, WALL, WALL, FLOOR } },
    { 0x5C, 0x5F, ALL(FLOOR) }, { 0xCC, 0xCD, ALL(FRONT) }, { 0x24, 0x24, ALL(VOID) }, { 0x30, 0x3B, { VOID, RING_DARK, RING_LIGHT, FLOOR } }
};

static void paint_dungeon(Canvas *c) {
    enum { UP_X = 112, UP_Y = 80, ARCH_Y = 104, ARCH_H = 72, LEFT_X = 16, RIGHT_X = 208, DOWN_X = 104, DOWN_Y = 192, BLACK = 0x24 };
    const bool left = tile_at(c, LEFT_X + 8, ARCH_Y + 16) == BLACK, right = tile_at(c, RIGHT_X + 16, ARCH_Y + 16) == BLACK;
    for (int y = ARCH_Y; y < ARCH_Y + ARCH_H; y++)
        for (int i = 0; i < 32; i++) {
            if (left) AT(kind, LEFT_X + i, y) = y > 191 - LEFT_X - i ? FLOOR : LEFT;
            if (right) AT(kind, RIGHT_X + i, y) = y > RIGHT_X + i - 64 ? FLOOR : RIGHT;
        }
    Fires torches = { 0 };
    build_stone(c);
    hang_by_door(c, &torches, UP_X, UP_Y);
    light_stone(c, &torches, 0);
    draw_torches(c, &torches);
    for (int side = 0; side < 2; side++) {
        if (!(side ? right : left)) continue;
        const int x = side ? RIGHT_X : LEFT_X;
        draw(c, x, ARCH_Y, WARM, side ? &right_arch_art : &left_arch_art);
        for (int col = 0; col < 32; col += 8) /* but not where the floor cuts it off */
            own(c, x + col, ARCH_Y, 8, 40 + (side ? col : 24 - col), WARM);
    }
    if (tile_at(c, UP_X + 8, UP_Y + 8) == BLACK) furnish(c, UP_X, UP_Y, WARM, &door_art);
    if (tile_at(c, DOWN_X, DOWN_Y) == BLACK) { /* steps lead down through the edge */
        static const uint8_t step[8] = { 3, 2, 0, 2, 1, 0, 1, 0 };
        for (int i = 0; i < 48 * 8; i++) put(c, DOWN_X + i % 48, DOWN_Y + i / 48, GROUND, i % 48 < i / 48 || i % 48 >= 48 - i / 48 ? 0 : step[i / 48]);
        own(c, DOWN_X, DOWN_Y, 48, 8, GROUND);
    }
    EACH_PLACE(0x8A) if (x < 8 || tile_at(c, x - 8, y) != 0x88) post(c, x, y, COLD, "01232210");
    draw_pillars(c, 0x88, 0x89);
    furnish_all(c, 0xF4, GLASS, &window_art);

    /* the magic ring lies on a dark slab, and light runs around it */
    EACH_DOT if (tile_at(c, x, y) >= 0x30 && tile_at(c, x, y) <= 0x3B) {
        const int bright = (x / 6 + c->frame) % FRAMES == 0;
        put(c, x, y, GLASS, is(c, x, y, BIT(VOID)) ? 0 : is(c, x, y, BIT(RING_LIGHT)) ? 3 : is(c, x, y, BIT(RING_DARK)) ? 2 + bright : y % 16 == 15 ? 0 : 1);
        own(c, x, y, 1, 1, GLASS);
    }
}

/* ---- the throne room of the ending (3E) ---- */
static const Part throne_parts[] = { { 0x00, 0xFF, ALL(VOID) } }; /* its places are always the same */

/* Blue glass, with the dark behind it. */
static void shine(Canvas *c, int x, int y, const Picture *art) {
    for (int i = 0; i < art->w * art->h; i++) blacken(c, x + i % art->w, y + i / art->w);
    furnish(c, x, y, GLASS, art);
}

static void paint_throne(Canvas *c) {
    enum { FOOT = 128, EDGE = 153, END = 160, SIDE_W = 64, RIGHT_X = 192, CURTAIN_X = 96, ROD_Y = 24, THRONE_X = 112, THRONE_Y = 80, REACH = 74 };
    enum { ROYAL = GROUND };
    static const uint8_t lip[END - EDGE] = { 3, 3, 2, 1, 0, 0, 0 };
    Fires fires = { 0 }, torches = { 0 };
    EACH_DOT AT(kind, x, y) = y < FOOT ? WALL : y < END ? FLOOR : VOID;
    build_stone(c);
    lay(c, BIT(FLOOR), COLD, &slabs_art, 0, 0);
    EACH_DOT if (y >= FOOT && y < EDGE && x >= CURTAIN_X && x < CURTAIN_X + 64) { /* a carpet */
        const int in = x - CURTAIN_X < 32 ? x - CURTAIN_X : CURTAIN_X + 63 - x;
        put(c, x, y, ROYAL, in == 0 ? 0 : in < 3 ? 3 : in == 3 ? 0 : (x + y) % 8 == 0 || (x - y + 64) % 8 == 0 ? 2 : 1);
    }
    shade_floor(c, 3, 7, 0);
    EACH_DOT if (y >= EDGE && y < END) put(c, x, y, COLD, y < EDGE + 3 && x % 16 == 15 ? 0 : lip[y - EDGE]);
    add_fire(&torches, 88, 56);
    add_fire(&torches, 160, 56);
    for (int i = 0; i < torches.count; i++) add_fire(&fires, torches.x[i] + 4, torches.y[i] + 6);
    light_walls(c, &fires, BIT(WALL), WARM, REACH);

    for (int side = 0; side < 2; side++) {
        const int left = side ? RIGHT_X : 0;
        for (int i = 0; i < 6; i++) {
            const int x = left + i % 2 * 32, y = i / 2 * 32;
            if (i == (side ? 2 : 3)) furnish(c, x, y, COLD, &lion_art);
            else {
                furnish(c, x, y, ROYAL, &panel_art);
                for (int k = 0; k < 32 * 32; k++) { /* the light hardly reaches them */
                    const int px = x + k % 32, py = y + k / 32, d = fire_distance(&fires, px, py);
                    if (beyond(d, 80, REACH)) dim(c, px, py, 0);
                    else dim_half(c, px, py, 0);
                }
            }
        }
        furnish(c, left, 96, WARM, &table_art);
        for (int x = left; x < left + SIDE_W; x += 32) shine(c, x, 96, &bottle_art);
        const int column = side ? 168 : 72;
        for (int y = 0; y < FOOT; y += 8) furnish(c, column, y, COLD, &pillar_art);
        furnish(c, column, FOOT, COLD, &pillar_foot_art);
    }
    shade_ceiling(c, BIT(WALL), 6, 20);
    draw_torches(c, &torches);
    shine(c, 120, 8, &orb_art);
    furnish(c, CURTAIN_X, ROD_Y, WARM, &curtain_rod_art);
    furnish(c, CURTAIN_X, ROD_Y + 8, ROYAL, &curtain_art);
    furnish(c, THRONE_X, THRONE_Y, WARM, &throne_art);
    furnish(c, THRONE_X + 8, THRONE_Y + 8, ROYAL, &cushion_art);
}

/* ---- which room is painted how ---- */
typedef struct { uint8_t first, colors[4][3]; } Theme; /* for rooms whose first color is `first` */
typedef struct {
    const Part *parts;
    int count;
    void (*paint)(Canvas *c);
    const Theme *themes; /* the last one starts with a 0 and serves every other room */
    uint8_t plain[2][2], mixed[4]; /* its bare walls' tiles, and what the dots of a MIXED tile are */
} Style;

static const Theme castle_themes[] = {
    { 0x2A, { { 0x0C, 0x00, 0x10 }, { 0x0B, 0x0A, 0x19 }, { 0x0B, 0x19, 0x28 }, { 0x01, 0x21, 0x31 } } },
    { 0x2B, { { 0x0C, 0x00, 0x10 }, { 0x0C, 0x1B, 0x3B }, { 0x0B, 0x1B, 0x2B }, { 0x01, 0x21, 0x31 } } },
    { 0x11, { { 0x0C, 0x00, 0x10 }, { 0x08, 0x18, 0x28 }, { 0x07, 0x17, 0x27 }, { 0x01, 0x21, 0x31 } } },
    { 0x20, { { 0x0C, 0x00, 0x10 }, { 0x07, 0x00, 0x37 }, { 0x06, 0x16, 0x27 }, { 0x01, 0x21, 0x31 } } },
    { 0x00, { { 0x0C, 0x00, 0x10 }, { 0x07, 0x17, 0x37 }, { 0x07, 0x17, 0x27 }, { 0x01, 0x21, 0x31 } } }
};
static const Theme hall_themes[] = { { 0, { { 0x0C, 0x0B, 0x1B }, { 0x0B, 0x1B, 0x2B }, { 0x01, 0x11, 0x21 }, { 0x0C, 0x00, 0x10 } } } };
static const Theme yard_themes[] = { { 0, { { 0x0C, 0x00, 0x30 }, { 0x0C, 0x1B, 0x2B }, { 0x07, 0x08, 0x18 }, { 0x16, 0x27, 0x38 } } } };

static const Theme ledge_themes[] = {
    { 0x13, { { 0x03, 0x13, 0x33 }, { 0x0C, 0x00, 0x3A }, { 0x0C, 0x0B, 0x00 }, { 0x07, 0x00, 0x10 } } },
    { 0x17, { { 0x07, 0x17, 0x27 }, { 0x0C, 0x00, 0x37 }, { 0x0C, 0x0A, 0x00 }, { 0x07, 0x00, 0x10 } } },
    { 0x18, { { 0x08, 0x18, 0x28 }, { 0x0C, 0x00, 0x38 }, { 0x0C, 0x0B, 0x00 }, { 0x07, 0x00, 0x10 } } },
    { 0x14, { { 0x04, 0x14, 0x34 }, { 0x0C, 0x00, 0x34 }, { 0x0C, 0x0B, 0x00 }, { 0x07, 0x00, 0x10 } } },
    { 0x1B, { { 0x0B, 0x1B, 0x3B }, { 0x0C, 0x00, 0x38 }, { 0x0C, 0x0A, 0x00 }, { 0x07, 0x00, 0x10 } } },
    { 0x11, { { 0x01, 0x11, 0x31 }, { 0x0C, 0x00, 0x10 }, { 0x0C, 0x0B, 0x00 }, { 0x07, 0x00, 0x10 } } },
    { 0x00, { { 0x0C, 0x1C, 0x3C }, { 0x0C, 0x00, 0x36 }, { 0x0C, 0x0B, 0x00 }, { 0x07, 0x00, 0x10 } } }
};

#define STONE_COLORS { 0x0C, 0x00, 0x10 }
#define GLASS_COLORS { 0x01, 0x21, 0x31 }
static const Theme tower_themes[] = {
    { 0x19, { STONE_COLORS, { 0x09, 0x19, 0x39 }, { 0x09, 0x19, 0x29 }, GLASS_COLORS } },
    { 0x1A, { STONE_COLORS, { 0x0B, 0x0A, 0x19 }, { 0x0A, 0x1A, 0x2A }, GLASS_COLORS } },
    { 0x1B, { STONE_COLORS, { 0x0C, 0x1B, 0x3B }, { 0x0B, 0x1B, 0x2B }, GLASS_COLORS } },
    { 0x11, { STONE_COLORS, { 0x01, 0x11, 0x31 }, { 0x01, 0x11, 0x21 }, GLASS_COLORS } },
    { 0x14, { STONE_COLORS, { 0x04, 0x14, 0x34 }, { 0x04, 0x14, 0x24 }, GLASS_COLORS } },
    { 0x17, { STONE_COLORS, { 0x07, 0x17, 0x37 }, { 0x07, 0x17, 0x27 }, GLASS_COLORS } },
    { 0x00, { STONE_COLORS, { 0x08, 0x18, 0x38 }, { 0x08, 0x18, 0x28 }, GLASS_COLORS } }
};
static const Theme bell_themes[] = {
    { 0x03, { STONE_COLORS, { 0x03, 0x13, 0x33 }, { 0x03, 0x13, 0x23 }, GLASS_COLORS } },
    { 0x07, { STONE_COLORS, { 0x05, 0x15, 0x35 }, { 0x05, 0x15, 0x25 }, GLASS_COLORS } },
    { 0x09, { STONE_COLORS, { 0x09, 0x19, 0x39 }, { 0x09, 0x19, 0x29 }, GLASS_COLORS } },
    { 0x01, { STONE_COLORS, { 0x01, 0x11, 0x31 }, { 0x01, 0x11, 0x21 }, GLASS_COLORS } },
    { 0x18, { STONE_COLORS, { 0x07, 0x17, 0x37 }, { 0x07, 0x17, 0x27 }, GLASS_COLORS } },
    { 0x28, { STONE_COLORS, { 0x08, 0x18, 0x38 }, { 0x08, 0x18, 0x28 }, GLASS_COLORS } },
    { 0x00, { STONE_COLORS, { 0x0C, 0x00, 0x31 }, { 0x0C, 0x1C, 0x2C }, GLASS_COLORS } }
};
static const Theme throne_themes[] = { { 0, { STONE_COLORS, { 0x04, 0x14, 0x24 }, { 0x08, 0x18, 0x28 }, GLASS_COLORS } } };
static const Theme dungeon_themes[] = { { 0, { STONE_COLORS, STONE_COLORS, STONE_COLORS, GLASS_COLORS } } }; /* see color_dungeon */

#define STYLE(name, ...) { name##_parts, sizeof name##_parts / sizeof *name##_parts, paint_##name, name##_themes, __VA_ARGS__ }
static const Style castle = STYLE(castle, { { 0xC8, 0xCB }, { 0xE8, 0xEB } }, { 0 }), hall = STYLE(hall, { { 0 } }, { 0 }), yard = STYLE(yard, { { 0 } }, { 0 }),
    ledge = STYLE(ledge, { { 0 } }, { WALL, WALL, FLOOR, LEFT }), tower = STYLE(tower, { { 0x2C, 0x2F }, { 0x6F, 0x6F } }, { 0 }),
    bell = STYLE(bell, { { 0xA4, 0xAF } }, { 0 }), dungeon = STYLE(dungeon, { { 0xA0, 0xAB } }, { 0 }),
    throne = STYLE(throne, { { 0 } }, { 0 });

static const Style *style_of(int id) {
    if (id == 0 || id == 0x16) return &yard;
    if (id == ROOM_START) return &hall;
    if (id >= 0x28 && id <= 0x2F) return &castle;
    if ((id >= 0x30 && id <= 0x37) || id == 0x3D) return &castle; /* shops */
    if ((id >= 0x08 && id <= 0x0E) || (id >= 0x19 && id <= 0x1B) || (id >= 0x21 && id <= 0x24)) return &tower;
    if ((id >= 0x0F && id <= 0x15) || (id >= 0x3A && id <= 0x3C)) return &bell;
    if (id == ROOM_MAZE) return &dungeon;
    if (id == ROOM_THRONE) return &throne;
    if ((id >= 0x01 && id <= 0x07) || id == 0x17 || id == 0x18 || (id >= 0x1C && id <= 0x20) || id == 0x39) return &ledge;
    return 0;
}

/* Each cell of a dungeon has its own colors. Its floor tells the prince things: how far
 * the end is with the Orange Crystal, and which ring leads out. */
static void color_dungeon(Canvas *c) {
    enum { EXIT = 0x0C, NEAR_END = 0x10 };
    const uint8_t floor = c->room->palette[3], hue = floor & 0x0F, wall = c->room->palette[1] & 0x0F;
    const uint8_t plain[3] = { hue, hue | 0x10, hue | 0x30 }, dark[3] = { 0x0C, 0x0C, 0x1C }, pale[3] = { 0x00, 0x10, 0x30 };
    memcpy(c->colors[GROUND] + 1, floor == EXIT ? dark : floor == NEAR_END ? pale : plain, 3);
    for (int i = 0; i < 3; i++) c->colors[WARM][i + 1] = (uint8_t)(wall | i << 4);
}

static void choose_colors(Canvas *c, const Style *style) {
    const Theme *t = style->themes;
    while (t->first && t->first != c->room->palette[1]) t++;
    for (int p = 0; p < 4; p++) {
        c->colors[p][0] = 0x0F;
        memcpy(c->colors[p] + 1, t->colors[p], 3);
    }
    if (style == &dungeon) color_dungeon(c);
}

/* ---- putting a room together ---- */

/* Screens of a tall room lie on top of each other, from the bottom up. */
static int screen_top(const Canvas *c, int screen) { return c->h > SCREEN_H ? c->h - (screen + 1) * SCREEN_H : 0; }
static int screen_left(const Canvas *c, int screen) { return c->h > SCREEN_H ? 0 : screen * VIEW_W; }

/* The lines in mixed tiles belong to whatever is next to them. */
static void sort_mixed(Canvas *c, const uint8_t mixed[4]) {
    static const int8_t near[][2] = { { 0, 0 }, { -1, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 }, { -2, 0 }, { 0, -2 }, { 2, 0 }, { 0, 2 } };
    EACH_DOT if (AT(kind, x, y) == MIXED) {
        int dot = 0;
        for (size_t i = 0; i < sizeof near / sizeof *near && !dot; i++) {
            const int nx = x + near[i][0], ny = y + near[i][1];
            if (nx >= 0 && ny >= 0 && nx < c->w && ny < c->h) dot = AT(dot, nx, ny);
        }
        AT(kind, x, y) = mixed[dot];
    }
}

static void read_room(Canvas *c, const Style *style) {
    uint8_t kinds[256][4];
    for (int i = 0; i < style->count; i++)
        for (int t = style->parts[i].from; t <= style->parts[i].to; t++) memcpy(kinds[t], style->parts[i].kind, 4);
    const int screens = c->w / VIEW_W * (c->h / SCREEN_H);
    for (int s = 0; s < screens; s++)
        for (int i = 0; i < SCREEN_ROWS * SCREEN_COLS * 64; i++) {
            const int px = i % VIEW_W, py = i / VIEW_W, x = screen_left(c, s) + px, y = screen_top(c, s) + py;
            const int t = c->room->tile[py / 8][s * SCREEN_COLS + px / 8];
            const uint8_t *row = c->room->chr + 0x1000 + t * 16 + py % 8;
            const int dot = (row[0] >> (7 - px % 8) & 1) | (row[8] >> (7 - px % 8) & 1) << 1;
            c->tile[y / 8 * (c->w / 8) + x / 8] = (uint8_t)t;
            AT(dot, x, y) = (uint8_t)dot;
            AT(kind, x, y) = kinds[t][dot];
        }
    sort_mixed(c, style->mixed);
}

/* How different two colors look, weighing brightness more than hue. */
static int difference(int a, int b) {
    static const int gray[3] = { 30, 59, 11 };
    int sum = 0, light = 0;
    for (int i = 0; i < 3; i++) {
        const int d = (int)(nes_color[a] >> (16 - i * 8) & 0xFF) - (int)(nes_color[b] >> (16 - i * 8) & 0xFF);
        sum += d * d * 30;
        light += d * gray[i];
    }
    return sum + light / 10 * (light / 10) / 100 * 169;
}

static uint8_t used[ROOM_SCREENS][SCREEN_ROWS][SCREEN_COLS]; /* the palette each tile got */
static bool only_grass_flashes;

bool scenery_flashes(int screen, int row, int col) { return !only_grass_flashes || used[screen][row][col] == GRASS; }

static void choose_palettes(const Canvas *c, SceneryScreen *out) {
    int miss[4][4][4]; /* a palette's and level's color, shown with another palette */
    uint8_t best[4][4][4];
    for (int p = 0; p < 4; p++)
        for (int v = 0; v < 4; v++)
            for (int other = 0; other < 4; other++) {
                miss[p][v][other] = 1 << 30;
                for (int i = 0; i < 4; i++) {
                    const int d = difference(c->colors[p][v], c->colors[other][i]);
                    if (d < miss[p][v][other]) miss[p][v][other] = d, best[p][v][other] = c->colors[other][i];
                }
            }
    for (int row = 0; row < c->h / 8; row++)
        for (int col = 0; col < c->w / 8; col++) {
            int palette = c->use[row * (c->w / 8) + col], count[4][4] = { { 0 } };
            for (int i = 0; i < 64; i++) count[AT(palette, col * 8 + i % 8, row * 8 + i / 8)][AT(level, col * 8 + i % 8, row * 8 + i / 8)]++;
            if (palette == ANY) {
                int64_t least = INT64_MAX;
                for (int other = 0; other < 4; other++) {
                    int64_t sum = 0;
                    for (int i = 0; i < 16; i++) sum += (int64_t)count[i / 4][i % 4] * miss[i / 4][i % 4][other];
                    if (sum < least) least = sum, palette = other;
                }
            }
            const int screen = c->h > SCREEN_H ? c->h / SCREEN_H - 1 - row / SCREEN_ROWS : col / SCREEN_COLS;
            used[screen][row % SCREEN_ROWS][col % SCREEN_COLS] = (uint8_t)palette;
            for (int i = 0; i < 64; i++) {
                const int x = col * 8 + i % 8, y = row * 8 + i / 8;
                out[screen][y % SCREEN_H][x % VIEW_W] = best[AT(palette, x, y)][AT(level, x, y)][palette];
            }
        }
}

static RoomLook look_of(const Style *style) { return style == &yard ? LOOK_YARD : style == &hall ? LOOK_HALL : style == &ledge ? LOOK_LEDGE : LOOK_STONE; }

/* Cuts the room into its screens. */
static void paint_rich(const Canvas *c, const Style *style, int screens, bool again, SceneryScreen *out) {
    static Color whole[DOTS];
    const RichRoom room = { .w = c->w, .h = c->h, .look = look_of(style), .kind = c->kind, .palette = c->palette, .art = c->art, .dims = c->dims, .matter = c->matter, .colors = c->colors, .fires = &walls_lit };
    rich_room(&room, again, whole);
    for (int i = 0; i < RICH_ANGEL_W * RICH_ANGEL_H && c->angel_x != ANY; i++) { /* the statue has a picture of its own */
        const int x = c->angel_x + i % RICH_ANGEL_W, y = c->angel_y + i / RICH_ANGEL_W;
        if (rich_angel_art[i] && x >= 0 && y >= 0 && x < c->w && y < c->h) whole[y * c->w + x] = rich_angel_art[i];
    }
    for (int s = 0; s < screens; s++)
        for (int y = 0; y < SCREEN_H; y++) memcpy(out[s][y], whole + (screen_top(c, s) + y) * c->w + screen_left(c, s), sizeof out[s][y]);
}

/* For one look, the pictures of the room that was asked for last. */
typedef struct { Room room; SceneryScreen picture[FRAMES][ROOM_SCREENS]; bool done[FRAMES]; } Kept;

const SceneryScreen *scenery_screen(const Room *room, int screen, uint8_t clock, bool rich) {
    static Kept looks[2];
    static Canvas canvas;
    Kept *kept = &looks[rich];
    const Style *style = style_of(room->id);
    const int screens = room->mode == MODE_SINGLE ? 1 : world_screens(room->id);
    if (!style) return 0;
    if (kept->room.id != room->id || kept->room.mode != room->mode || memcmp(kept->room.tile, room->tile, sizeof room->tile) ||
        memcmp(kept->room.palette, room->palette, 16) || memcmp(kept->room.chr + 0x1000, room->chr + 0x1000, 0x1000)) {
        kept->room = *room;
        memset(kept->done, 0, sizeof kept->done);
    }
    only_grass_flashes = style == &yard;
    const int frame = clock >> 3 & (FRAMES - 1);
    if (!kept->done[frame]) {
        canvas.room = room;
        canvas.frame = frame;
        canvas.w = room->mode == MODE_WIDE ? screens * VIEW_W : VIEW_W;
        canvas.h = room->mode == MODE_TALL ? screens * SCREEN_H : SCREEN_H;
        memset(canvas.use, ANY, sizeof canvas.use);
        memcpy(canvas.plain, style->plain, sizeof canvas.plain);
        choose_colors(&canvas, style);
        read_room(&canvas, style);
        walls_lit.count = 0;
        canvas.angel_x = canvas.angel_y = ANY;
        style->paint(&canvas);
        choose_palettes(&canvas, kept->picture[frame]); /* also says which tiles are grass */
        if (rich) paint_rich(&canvas, style, screens, kept->done[0] || kept->done[1] || kept->done[2] || kept->done[3], kept->picture[frame]);
        kept->done[frame] = true;
    }
    return screen < screens ? &kept->picture[frame][screen] : 0;
}
