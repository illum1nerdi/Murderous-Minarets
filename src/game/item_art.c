#include "item_art.h"

#include "menu_art.h"
#include "room.h"

#include <string.h>

enum { SIZE = ITEM_ART, HOLE = 0, BLACK = 0x0F, TOWER_BELL = ITEM_COUNT, PICTURES };

/* The original's color of each dot, 0 to 3, and what lies inside its outline. */
typedef struct {
    uint8_t dot[SIZE][SIZE];
    bool in[SIZE][SIZE];
    int left, right, top, bottom;
} Shape;

/* The three shades of a hue, dark to light. */
typedef enum { GOLD, RED, STEEL, BLUE, GREEN, FIRE } Hue;
static const uint8_t SHADES[][3] = {
    [GOLD] = { 0x17, 0x27, 0x37 }, [RED] = { 0x06, 0x16, 0x37 }, [STEEL] = { 0x00, 0x10, 0x30 },
    [BLUE] = { 0x11, 0x21, 0x31 }, [GREEN] = { 0x0A, 0x1A, 0x3A }, [FIRE] = { 0x16, 0x27, 0x37 },
};
typedef struct { uint8_t tile[4]; } Hues; /* upper left, upper right, lower left, lower right */

static Shape load_shape(const Rom *rom, int item) {
    Shape s = { .left = SIZE, .top = SIZE };
    uint8_t tile[4][16];
    room_item_tiles(rom, item, tile);
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            const uint8_t *t = tile[x / 8 * 2 + y / 8]; /* columns of two, as in all sprites */
            s.dot[y][x] = (uint8_t)((t[y % 8] >> (7 - x % 8) & 1) | (t[y % 8 + 8] >> (7 - x % 8) & 1) << 1);
            s.in[y][x] = true;
        }
    for (bool more = true; more;) {
        more = false;
        for (int y = 0; y < SIZE; y++)
            for (int x = 0; x < SIZE; x++) {
                const bool open = x == 0 || y == 0 || x == SIZE - 1 || y == SIZE - 1 || !s.in[y][x - 1] || !s.in[y][x + 1] || !s.in[y - 1][x] || !s.in[y + 1][x];
                if (s.in[y][x] && !s.dot[y][x] && open) s.in[y][x] = false, more = true;
            }
    }
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            if (!s.in[y][x]) continue;
            if (x < s.left) s.left = x;
            if (x > s.right) s.right = x;
            if (y < s.top) s.top = y;
            if (y > s.bottom) s.bottom = y;
        }
    return s;
}

static bool on(const Shape *s, int x, int y) { return x >= 0 && x < SIZE && y >= 0 && y < SIZE && s->dot[y][x]; }

/* The light comes from the upper right, as the original drew it. A broad thing grows
 * darker toward the lower left: dark and light are where that starts and ends, in
 * hundredths of its size. */
enum { NEVER = 900 };
static int broad(const Shape *s, int x, int y, int dark, int light) {
    const int w = s->right - s->left + 1, h = s->bottom - s->top + 1;
    const int across = (2 * x - s->left - s->right) * h, down = (2 * y - s->top - s->bottom) * w, at = (across - down) * 100, whole = 2 * w * h;
    return at < dark * whole ? 1 : at > light * whole ? 3 : 2;
}

/* A thin or bent thing is lit along one side. */
static int thin(const Shape *s, int x, int y) {
    const int lit = !on(s, x, y - 1) + !on(s, x + 1, y), dim = !on(s, x, y + 1) + !on(s, x - 1, y);
    return lit > dim ? 3 : dim > lit ? 1 : 2;
}

/* The pale shield bears the sacred flame. 0 where the shield is as the original's. */
static uint8_t kings_field(int x, int y) {
    enum { LEFT = 4, RIGHT = 11, TOP = 4, BOTTOM = 13, FLAME_TOP = 5 };
    static const char flame[8][9] = { "...r....", "...rr...", ".r.rrr..", ".rrrgrr.", ".rrggrr.", ".rrgggr.", "..rggr..", "...rr..." };
    if (x < LEFT || x > RIGHT || y < TOP || y > BOTTOM || (y == TOP && x < 7) || (y == 12 && (x < 5 || x > 10)) || (y == BOTTOM && (x < 6 || x > 9))) return 0;
    const char c = y >= FLAME_TOP && y < FLAME_TOP + 8 ? flame[y - FLAME_TOP][x - LEFT] : '.';
    return SHADES[FIRE][c == 'r' ? 0 : c == 'g' ? 1 : 2];
}

/* The shade of a dot, 1 to 3, or HOLE for black. The original's 1 is the thing itself, 2
 * its highlights, and 3 what is precious in it. */
static int shade(const Shape *s, int item, int x, int y) {
    const int c = s->dot[y][x], side = thin(s, x, y);
    if (!c) return item == ITEM_CHAIN_HELMET || item == ITEM_EVIL_BELL || item == TOWER_BELL ? 1 : HOLE;
    if (item == ITEM_KINGS_SHIELD) return (c == 2 || x > 12) && y < 4 ? 3 : 2;
    if (c == 2) return 3;
    switch (item) {
    case ITEM_CHAIN_HELMET: return (x > 12 && y < 8) || y == 1 ? 3 : 2;
    case ITEM_IRON_HELMET: case ITEM_HYPER_HELMET: case ITEM_LION_SHIELD: case ITEM_PLATE_ARMOR: return broad(s, x, y, -30, 55);
    case ITEM_HYPER_ARMOR: return c == 3 ? 1 : broad(s, x, y, -30, 55);
    case ITEM_SHIELD: case ITEM_CURSED_SHIELD: return broad(s, x, y, -35, NEVER);
    case ITEM_LEATHER_ARMOR: return side == 3 || y == 8 || y == 12 ? 2 : 1;
    case ITEM_FIRE_MAGIC: return c != 3 ? side : x == 15 || y < 4 || x <= 10 ? 1 : 2;
    case ITEM_HYPER_BOOTS: return c == 3 || (side == 3 && y < 6) ? 3 : side == 1 && y > 9 ? 1 : 2;
    case ITEM_FIGURE: return side == 1 || x < 6 ? 1 : 2;
    case ITEM_MAGIC_MACE: return broad(s, x, y, -12, 20);
    case ITEM_FULL_CUP: case ITEM_EMPTY_CUP: return c == 3 ? 1 : broad(s, x, y, -20, NEVER);
    case ITEM_BLUE_CRYSTAL: case ITEM_GREEN_CRYSTAL: case ITEM_ORANGE_CRYSTAL: case ITEM_RED_CRYSTAL: return broad(s, x, y, -20, 50);
    case ITEM_BLUE_SCROLL: case ITEM_GREEN_SCROLL: case ITEM_ORANGE_SCROLL: case ITEM_RED_SCROLL: return c == 3 ? 3 : x < 5 ? 1 : 2;
    case ITEM_BLUE_NECKLACE: case ITEM_GREEN_NECKLACE: case ITEM_AGATE_NECKLACE: case ITEM_RED_NECKLACE: {
        const Shape gem = { .left = 3, .right = 6, .top = 11, .bottom = 14 };
        return c == 3 ? broad(&gem, x, y, -20, NEVER) : side;
    }
    case ITEM_BLUE_DRINK: case ITEM_GREEN_DRINK: case ITEM_ORANGE_DRINK: case ITEM_RED_DRINK:
        if (c == 3) return (x == 11 && y == 9) || (x == 12 && y == 10) ? 3 : 2;
        return y < 8 && x > 9 && side == 3 ? 2 : 1;
    default: return side;
    }
}

static Hues hues(int item) {
    static const uint8_t gems[4] = { BLUE, GREEN, GOLD, RED }; /* the order of all things in four colors */
    if (item >= ITEM_BLUE_NECKLACE && item <= ITEM_RED_NECKLACE) return (Hues){ { GOLD, GOLD, gems[item - ITEM_BLUE_NECKLACE], GOLD } };
    if (item >= ITEM_BLUE_CRYSTAL && item <= ITEM_RED_DRINK) {
        const int past = item > ITEM_RED_NECKLACE ? item - ITEM_BLUE_DRINK : item - ITEM_BLUE_CRYSTAL;
        const uint8_t hue = gems[past % 4];
        return (Hues){ { hue, hue, hue, hue } };
    }
    switch (item) { /* gear is blue, steel or gold, by how good it is */
    case ITEM_CHAIN_HELMET: case ITEM_SHIELD: case ITEM_GLOVES: case ITEM_HYPER_BOOTS: case ITEM_FIGURE: return (Hues){ { BLUE, BLUE, BLUE, BLUE } };
    case ITEM_IRON_HELMET: case ITEM_LION_SHIELD: case ITEM_CURSED_SHIELD: case ITEM_PLATE_ARMOR: case ITEM_NORMAL_GLOVES:
    case ITEM_MAGIC_MACE: case ITEM_EMPTY_CUP: return (Hues){ { STEEL, STEEL, STEEL, STEEL } };
    case ITEM_KINGS_SHIELD: return (Hues){ { FIRE, FIRE, FIRE, FIRE } };
    case ITEM_EVIL_BELL: return (Hues){ { STEEL, STEEL, RED, RED } };
    case ITEM_FIRE_MAGIC: return (Hues){ { GOLD, FIRE, FIRE, FIRE } };
    default: return (Hues){ { GOLD, GOLD, GOLD, GOLD } };
    }
}

static void paint(const Rom *rom, int item, ItemPicture out) {
    const Shape s = load_shape(rom, item == TOWER_BELL ? ITEM_EVIL_BELL : item);
    const Hues hue = hues(item);
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            if (!s.in[y][x]) continue;
            const uint8_t field = item == ITEM_KINGS_SHIELD ? kings_field(x, y) : 0;
            const int c = shade(&s, item, x, y);
            out[y][x] = field ? field : c == HOLE ? BLACK : SHADES[hue.tile[y / 8 * 2 + x / 8]][c - 1];
        }
}

/* The swords and the shots. */
static bool own_drawing(int item) {
    return (item >= ITEM_SHORT_SWORD && item <= ITEM_SPLENDOR) || item == ITEM_DOUBLE_SHOT || item == ITEM_PARALLEL_SHOT;
}

static void copy_drawing(int item, ItemPicture out) {
    const MenuIcon *icon = &menu_icon[item];
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            const uint8_t *tile = menu_tile[icon->tile[y / 8 * 2 + x / 8]];
            const int c = (tile[y % 8] >> (7 - x % 8) & 1) | (tile[y % 8 + 8] >> (7 - x % 8) & 1) << 1;
            if (c) out[y][x] = menu_palette[icon->palette][c];
        }
}

/* All are painted the first time one is asked for. */
static const ItemPicture *picture(const Rom *rom, int item) {
    static ItemPicture made[PICTURES];
    static const Rom *made_from;
    if (made_from != rom) {
        memset(made, ART_CLEAR, sizeof made);
        for (int i = 0; i < PICTURES; i++) {
            if (i < ITEM_COUNT && !item_name(rom, i)) continue;
            if (own_drawing(i)) copy_drawing(i, made[i]);
            else if (i != ITEM_NONE) paint(rom, i, made[i]);
        }
        made_from = rom;
    }
    return &made[item];
}

const ItemPicture *item_picture(const Rom *rom, int item) { return picture(rom, item); }

const ItemPicture *tower_bell_picture(const Rom *rom) { return picture(rom, TOWER_BELL); }
