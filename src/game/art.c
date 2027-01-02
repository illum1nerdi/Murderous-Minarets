#include "art.h"

#include "bells.h"
#include "coins.h"
#include "item_art.h"
#include "pedestal_art.h"
#include "rich_art.h"
#include "sprite_art.h"

#include <string.h>

/* Every picture is made of letters. k l b (black, light, body) are the prince's sprite
 * palette and r g c (red, gold, cream) the gold one; a picture that uses both is two
 * layers of sprites on the NES. Palettes 1 and 2 are the room's own. */
enum { PRINCE_PALETTE = 0, GOLD_PALETTE = 3 };
static const uint8_t PRINCE_COLORS[4] = { 0, 0x0F, 0x2C, 0x1C }, GOLD_COLORS[4] = { 0, 0x16, 0x27, 0x37 };

/* The same letters in the original's sprite colors. */
static uint8_t plain_color(const Room *room, char letter) {
    switch (letter) {
    case 'k': return room->palette[16 + PRINCE_PALETTE * 4 + 1];
    case 'l': return room->palette[16 + PRINCE_PALETTE * 4 + 2];
    case 'b': return room->palette[16 + PRINCE_PALETTE * 4 + 3];
    case 'r': return room->palette[16 + GOLD_PALETTE * 4 + 3];
    case 'g': return room->palette[16 + GOLD_PALETTE * 4 + 1];
    default: return room->palette[16 + GOLD_PALETTE * 4 + 2];
    }
}

/* Blinking steps both layers through the sprite palettes. */
static uint8_t color(const Room *room, char letter, int blink) {
    int palette = PRINCE_PALETTE, c = 0;
    switch (letter) {
    case 'k': c = 1; break;
    case 'l': c = 2; break;
    case 'b': c = 3; break;
    case '1': case '2': case '3': return room->palette[16 + (blink & 3) * 4 + letter - '0']; /* the original's own */
    case 'r': c = 1; palette = GOLD_PALETTE; break;
    case 'g': c = 2; palette = GOLD_PALETTE; break;
    default: c = 3; palette = GOLD_PALETTE; break;
    }
    palette = (palette + blink) & 3;
    return palette == PRINCE_PALETTE ? PRINCE_COLORS[c] : palette == GOLD_PALETTE ? GOLD_COLORS[c] : room->palette[16 + palette * 4 + c];
}

static void draw(const Room *room, const char *letters, int stride, int height, int blink, int left, int top, Color out[VIEW_H][VIEW_W]) {
    for (int y = 0; y < height; y++)
        for (int x = 0; x < 16; x++) {
            const char c = letters[y * stride + x];
            const int px = left + x, py = top + y;
            if (c != '.' && px >= 0 && px < VIEW_W && py >= 0 && py < VIEW_H) out[py][px] = color(room, c, blink);
        }
}

/* The prince is painted from the picture in the player's ROM, so that none of it is
 * stored here: each patch of one color in it is a part of him, known by its place. */
enum { W = 16, H = 32, BLACK = 1, PALE = 2, TEAL = 3 };
enum { PRINCE_BOTTOMS = 0x9363, PRINCE_TOPS = 0x9375 }; /* in bank 0: his walking sprites */
typedef uint8_t Pixels[H][W];
typedef struct { int size, left, right, top, bottom; uint16_t in[H]; } Patch;

static int at(Pixels p, int x, int y) { return x >= 0 && x < W && y >= 0 && y < H ? p[y][x] : 0; }

static const int8_t NEAR[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 } };

/* Takes the patch around a pixel; ways is 4, or 8 to join corners as well. */
static Patch take_patch(Pixels p, uint16_t done[H], int x, int y, int ways) {
    Patch s = { .left = x, .right = x, .top = y, .bottom = y };
    uint8_t todo[W * H][2] = { { (uint8_t)x, (uint8_t)y } };
    const int c = p[y][x];
    int count = 1;
    done[y] |= (uint16_t)(1u << x);
    while (count) {
        x = todo[--count][0], y = todo[count][1];
        s.in[y] |= (uint16_t)(1u << x);
        s.size++;
        if (x < s.left) s.left = x;
        if (x > s.right) s.right = x;
        if (y < s.top) s.top = y;
        if (y > s.bottom) s.bottom = y;
        for (int i = 0; i < ways; i++) {
            const int nx = x + NEAR[i][0], ny = y + NEAR[i][1];
            if (at(p, nx, ny) != c || done[ny] >> nx & 1) continue;
            done[ny] |= (uint16_t)(1u << nx);
            todo[count][0] = (uint8_t)nx;
            todo[count++][1] = (uint8_t)ny;
        }
    }
    return s;
}

/* Armor: a round shine on the large parts, a lit edge on the small ones. u and v are
 * the pixel's place in its patch, from -1 to 1. */
static char armor(Pixels p, const Patch *s, int x, int y, double u, double v) {
    const double middle = (s->top + s->bottom) / 2.0;
    const bool helmet = middle < 13, boot = middle >= 24.5;
    if (middle >= 22 && !boot && s->size <= 3) return 'g'; /* studs of the skirt */
    if (s->size > 30) {
        const double du = u + (helmet ? .38 : .4), dv = v + (helmet ? .42 : .45), reach = helmet ? .42 : .5;
        return du * du + dv * dv < reach * reach ? 'l' : 'b';
    }
    if (s->size > 4) return (at(p, x - 1, y) == BLACK || at(p, x, y - 1) == BLACK) && u + v < -.2 ? 'l' : 'b';
    return boot || u + v > 0 ? 'b' : 'l';
}

/* Horns, face, pins at the collar, hands. */
static char skin(Pixels p, const Patch *s, int x, int y, double u, double v) {
    const double middle = (s->top + s->bottom) / 2.0;
    const bool above_line = at(p, x, y + 1) == BLACK;
    if (s->top <= 2) return (u + v > .5 || above_line) && y > 0 ? 'g' : 'c';
    if (middle < 13 && x >= 3 && x <= 13 && s->size > 9)
        return (at(p, x, y - 1) == BLACK && y < 9) || u > .72 || (v > .7 && u > .2) ? 'g' : 'c';
    if (s->size <= 2) return middle >= 13 && middle <= 15 ? 'g' : 'c';
    return above_line || at(p, x + 1, y) == BLACK ? 'g' : 'c';
}

/* Black spots alone inside the helmet are rivets. */
static bool is_rivet(Pixels p, const Patch *s) {
    if (s->size > 4 || s->bottom >= 12) return false;
    for (int y = s->top; y <= s->bottom; y++)
        for (int x = s->left; x <= s->right; x++)
            for (int i = 0; i < 4 && s->in[y] >> x & 1; i++) {
                const int c = at(p, x + NEAR[i][0], y + NEAR[i][1]);
                if (c != TEAL && c != BLACK) return false;
            }
    return true;
}

static bool on_belt(Pixels p, int x, int y) {
    for (int i = 0; i < 8; i++) if (!at(p, x + NEAR[i][0], y + NEAR[i][1])) return false;
    return at(p, x, y) == BLACK && at(p, x - 1, y) == BLACK && at(p, x + 1, y) == BLACK;
}

static void repaint(Pixels p, char letters[H][W]) {
    enum { BELT = 22 };
    uint16_t done[H] = { 0 };
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) if (!p[y][x]) letters[y][x] = '.';
    for (int top = 0; top < H; top++)
        for (int left = 0; left < W; left++) {
            const int c = p[top][left];
            if (!c || done[top] >> left & 1) continue;
            const Patch s = take_patch(p, done, left, top, c == BLACK ? 8 : 4);
            const bool rivet = c == BLACK && is_rivet(p, &s);
            const double w = s.right - s.left > 2 ? (s.right - s.left) / 2.0 : 1, h = s.bottom - s.top > 2 ? (s.bottom - s.top) / 2.0 : 1;
            for (int y = s.top; y <= s.bottom; y++)
                for (int x = s.left; x <= s.right; x++) {
                    if (!(s.in[y] >> x & 1)) continue;
                    const double u = (x - (s.left + s.right) / 2.0) / w, v = (y - (s.top + s.bottom) / 2.0) / h;
                    letters[y][x] = c == BLACK ? (rivet ? 'g' : 'k') : c == TEAL ? armor(p, &s, x, y, u, v) : skin(p, &s, x, y, u, v);
                }
        }
    for (int x = 0; x < W; x++) if (on_belt(p, x, BELT)) letters[BELT][x] = 'r';
}

static void load_picture(const Game *g, const Rom *rom, int top, int bottom, Pixels p) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) p[y][x] = (uint8_t)sprite_pixel(&g->room, rom, y < 16 ? top : bottom, x, y & 15);
}

/* Which of the original's 18 walking pictures he shows, two for each Facing, or -1. */
static int walking_picture(const Game *g, const Rom *rom) {
    for (int i = 0; i < FACE_DOORWAY * 2; i++)
        if (rom_byte(rom, 0, PRINCE_BOTTOMS + (unsigned)i) == g->frame_bottom && rom_byte(rom, 0, PRINCE_TOPS + (unsigned)i) == g->frame_top) return i;
    return -1;
}

/* The picture between a step and the next. Seen from the front or back he stands on both
 * feet; from the side his feet have come closer, and his arms follow a picture later. */
static void between_steps(const Game *g, const Rom *rom, int picture, Pixels p) {
    enum { LEGS = 24, HALF = W / 2 };
    Facing way = (Facing)(picture / 2 + 1);
    const bool mirrored = way == FACE_LEFT || way == FACE_UP_LEFT || way == FACE_DOWN_LEFT;
    if (mirrored) way = (Facing)(way - 1); /* made from the way he faces right */
    const unsigned first = (unsigned)(way - 1) * 2;
    Pixels a, b, legs = { { 0 } };
    load_picture(g, rom, rom_byte(rom, 0, PRINCE_TOPS + first), rom_byte(rom, 0, PRINCE_BOTTOMS + first), a);
    load_picture(g, rom, rom_byte(rom, 0, PRINCE_TOPS + first + 1), rom_byte(rom, 0, PRINCE_BOTTOMS + first + 1), b);
    if (way == FACE_UP || way == FACE_DOWN || way == FACE_DOORWAY) {
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const bool gap = y >= LEGS && y < H - 1 && (x == HALF - 1 || x == HALF);
                legs[y][x] = gap ? BLACK : x < HALF ? a[y][x] : b[y][x];
            }
    } else {
        const int closer = way == FACE_DOWN_RIGHT ? 1 : 2, boots = way == FACE_UP_RIGHT ? LEGS : LEGS + 1;
        memcpy(legs, picture & 1 ? b : a, (size_t)boots * W);
        for (int y = boots; y < H; y++) {
            for (int x = 0; x < HALF; x++) if (a[y][x]) legs[y][x + closer] = a[y][x];
            for (int x = HALF; x < W; x++) if (a[y][x]) legs[y][x - closer] = a[y][x];
        }
    }
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int c = legs[y][x];
            for (int i = 0; i < 4 && !c && y >= LEGS; i++) /* the outline, where moving the feet broke it */
                if (y + NEAR[i][1] >= LEGS && at(legs, x + NEAR[i][0], y + NEAR[i][1]) > BLACK) c = BLACK;
            p[y][mirrored ? W - 1 - x : x] = (uint8_t)c;
        }
}

/* Puts the shield he holds up into his own picture, so that he takes no more sprites than
 * without it. Where it is beyond him, the arm that holds it makes room. */
static void raise_shield(const Game *g, int step, char letters[H][W]) {
    enum { SHOULDER = 13, BELT_END = 23 };
    static const struct { uint8_t picture; bool mirrored; } look[FACE_DOORWAY - 1] = {
        { 0, false }, { 0, true }, { 1, false }, { 2, false }, { 3, false }, { 3, true }, { 4, false }, { 4, true },
    };
    /* arm: the columns it gives up, and the one beside them, which becomes his edge. */
    static const struct { uint8_t left, top; bool beyond; uint8_t arm, arm_end, edge; } place[5] = {
        { 10, 12, false, 0, 0, 0 }, { 0, 9, true, 0, 4, 4 }, { 4, 13, false, 0, 0, 0 }, { 7, 9, true, 12, W, 11 }, { 7, 13, false, 0, 0, 0 },
    };
    if (step < 0 || step / 2 >= FACE_DOORWAY - 1) return;
    const int picture = look[step / 2].picture, kind = g->shield == SHIELD_CURSED ? 0 : g->shield - 1; /* the cursed one passes for bronze */
    const int flip = look[step / 2].mirrored ? W - 1 : 0; /* x ^ flip mirrors a column */
    for (int y = SHOULDER; y < BELT_END && place[picture].beyond; y++) {
        for (int x = place[picture].arm; x < place[picture].arm_end; x++) letters[y][x ^ flip] = '.';
        if (letters[y][place[picture].edge ^ flip] != '.') letters[y][place[picture].edge ^ flip] = 'k';
    }
    for (int y = 0; y < SHIELD_ART_H; y++)
        for (int x = 0; x < SHIELD_ART_W && place[picture].left + x < W; x++) {
            char *at = &letters[place[picture].top + y][(place[picture].left + x) ^ flip], c = shield_art[kind][picture][y][x];
            if (c == '.' || (place[picture].beyond && *at != '.')) continue;
            *at = c != 'k' && g->shield_rings > SHIELD_RINGS / 2 ? 'c' : c; /* it flashes as it stops a shot */
        }
}

void art_prince(const Game *g, const Rom *rom, int reel, Color out[VIEW_H][VIEW_W]) {
    Pixels p;
    char letters[H][W];
    const int step = walking_picture(g, rom);
    if (g->new_art && g->frame_between && step >= 0 && change_on(g, CHANGE_WALK)) between_steps(g, rom, step, p);
    else load_picture(g, rom, g->frame_top, g->frame_bottom, p);
    if (g->new_art) {
        repaint(p, letters);
    } else {
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) letters[y][x] = ".123"[p[y][x]];
    }
    if (g->shield) raise_shield(g, step, letters);
    if (art_rich(g)) {
        enum { FEET = 14 };
        rich_shadow(g->x + W / 2, g->y + FEET, out);
        rich_draw(rich_prince(letters[0]), reel, g->x, g->y - 16, out);
    } else draw(&g->room, letters[0], W, H, reel, g->x, g->y - 16, out);
}

/* A picture of NES colors, as it is or in 16-bit colors. */
static void draw_colors(const Game *g, const uint8_t *dots, int size, RichThing as, int left, int top, Color out[VIEW_H][VIEW_W]) {
    if (art_rich(g)) {
        rich_draw(rich_thing(dots, size, size, size, as), 0, left, top, out);
        return;
    }
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            const uint8_t c = dots[y * size + x];
            const int px = left + x, py = top + y;
            if (c != ART_CLEAR && px >= 0 && px < VIEW_W && py >= 0 && py < VIEW_H) out[py][px] = c;
        }
}

/* One of the original's sprites, 16x16, with a new color for each of its three. */
static void draw_recolored(const Game *g, const Rom *rom, int frame, const uint8_t colors[4], int left, int top, Color out[VIEW_H][VIEW_W]) {
    uint8_t dots[256];
    for (int i = 0; i < 256; i++) {
        const int c = sprite_pixel(&g->room, rom, frame, i % 16, i / 16);
        dots[i] = c ? colors[c] : ART_CLEAR;
    }
    draw_colors(g, dots, 16, RICH_FLAME, left, top, out);
}

static const uint8_t FIERY[4] = { 0, 0x27, 0x37, 0x16 };

void art_mace(const Game *g, const Rom *rom, const Sword *mace, int frame, Color out[VIEW_H][VIEW_W]) {
    draw_recolored(g, rom, frame, FIERY, mace->x, mace->y, out);
}

void art_flame(const Game *g, const Rom *rom, int frame, int x, int y, Color out[VIEW_H][VIEW_W]) {
    draw_recolored(g, rom, frame, FIERY, x, y, out);
}

/* A picture with a dark edge all around, which may reach a dot beyond it. */
static void draw_edged_as(const Game *g, const ItemPicture p, bool beyond, RichThing as, int left, int top, Color out[VIEW_H][VIEW_W]) {
    enum { SIZE = ITEM_ART + 2 };
    const int more = beyond ? 1 : 0;
    uint8_t dots[SIZE][SIZE];
    memset(dots, ART_CLEAR, sizeof dots);
    for (int y = -more; y < ITEM_ART + more; y++)
        for (int x = -more; x < ITEM_ART + more; x++) {
            uint8_t c = ART_CLEAR;
            for (int i = 0; i < 5; i++) { /* itself, then the four beside it */
                const int nx = x + (i == 1) - (i == 2), ny = y + (i == 3) - (i == 4);
                if (nx < 0 || nx >= ITEM_ART || ny < 0 || ny >= ITEM_ART || p[ny][nx] == ART_CLEAR) continue;
                c = i ? 0x0F : p[ny][nx];
                break;
            }
            dots[y + 1][x + 1] = c;
        }
    draw_colors(g, dots[0], SIZE, as, left - 1, top - 1, out);
}

static void draw_edged(const Game *g, const ItemPicture p, bool beyond, int left, int top, Color out[VIEW_H][VIEW_W]) {
    draw_edged_as(g, p, beyond, RICH_THING, left, top, out);
}

/* A sword in flight: the original's sprite, its blade lit along the upper or left edge. */
void art_sword(const Game *g, const Rom *rom, const Sword *s, int frame, Color out[VIEW_H][VIEW_W]) {
    enum { WHITE = 2 /* in the original's palette */ };
    static const struct { uint8_t blade[3], hilt, pommel; } colors[4] = { /* by sword_kind */
        { { 0x37, 0x2C, 0x1C }, 0x2C, 0x1C }, { { 0x37, 0x37, 0x2C }, 0x27, 0x16 },
        { { 0x37, 0x27, 0x16 }, 0x16, 0x27 }, { { 0x37, 0x37, 0x27 }, 0x27, 0x37 },
    };
    const int kind = sword_kind(g), dir = s->dir & 7; /* right, left, up, down, then up-right, up-left, down-right, down-left */
    ItemPicture p;
    for (int y = 0; y < ITEM_ART; y++)
        for (int x = 0; x < ITEM_ART; x++) {
            const int c = sprite_pixel(&g->room, rom, frame, x, y);
            const int over = dir & 1 ? 15 - x : x; /* as if it flew to the right */
            int across, along; /* from the middle of the blade, and from the pommel's end */
            if (dir < 2) across = y - 7, along = over;
            else if (dir < 4) across = x - 8, along = dir == 2 ? 15 - y : y;
            else {
                const int down = dir < 6 ? y : 15 - y, edge = over + down; /* 14 to 17 in the blade */
                across = edge < 15 ? -1 : edge > 16;
                if (dir >= 6) across = -across;
                along = (over - down + 13) / 2;
            }
            if (!c) p[y][x] = ART_CLEAR;
            else if (c == WHITE) p[y][x] = colors[kind].blade[across < 0 ? 0 : across > 0 ? 2 : 1];
            else p[y][x] = along <= 1 ? colors[kind].pommel : colors[kind].hilt;
        }
    draw_edged(g, p, false, s->x, s->y, out);
}

void art_item(const Game *g, const Rom *rom, int item, int left, int top, Color out[VIEW_H][VIEW_W]) {
    ItemPicture p;
    memcpy(p, *item_picture(rom, item), sizeof p);
    if (item >= ITEM_BLUE_NECKLACE && item <= ITEM_RED_NECKLACE) /* the floor shows through the loop */
        for (int y = 0; y < ITEM_ART; y++)
            for (int x = 0; x < ITEM_ART; x++) if (p[y][x] == 0x0F) p[y][x] = ART_CLEAR;
    draw_edged(g, p, true, left, top, out);
}

/* What is behind a heart in its ring. In 16-Bit a common cream would turn red beside the heart, like a shadow of it. */
static uint8_t heart_cream(const Game *g) { return art_rich(g) ? 0x38 : 0x37; }

/* The heart that heals, and the hidden one in its ring. */
static void draw_heart(const Game *g, const Rom *rom, const Enemy *e, bool hidden, int left, int top, Color out[VIEW_H][VIEW_W]) {
    enum { RED = 0x16, GOLD = 0x27, CREAM = 0x37, WHITE = 2 /* in the original's palette */ };
    ItemPicture p;
    for (int y = 0; y < ITEM_ART; y++)
        for (int x = 0; x < ITEM_ART; x++) {
            const int c = sprite_pixel(&g->room, rom, e->frame, x, y), dx = 2 * x - 15, dy = 2 * y - 15;
            if (!c) p[y][x] = ART_CLEAR;
            else if (hidden) p[y][x] = c == WHITE ? heart_cream(g) : dx * dx + dy * dy > 144 ? GOLD : RED;
            else p[y][x] = (x == 10 && (y == 6 || y == 7)) || (x == 9 && y == 6) ? CREAM : RED;
        }
    draw_edged_as(g, p, !hidden, hidden ? RICH_BADGE : RICH_THING, left, top, out);
}

const struct HeartPlace heart_places[3][3] = { { { 0, 0 } }, { { -5, 0 }, { 5, 0 } }, { { 0, -4 }, { -5, 4 }, { 5, 4 } } };

static void draw_either(const Game *g, const char *letters, int size, int left, int top, Color out[VIEW_H][VIEW_W]) {
    uint8_t dots[RICH_W * RICH_W];
    for (int i = 0; i < size * size; i++) {
        const char c = letters[i / size * (size + 1) + i % size];
        dots[i] = c == '.' ? ART_CLEAR : g->new_art ? color(&g->room, c, 0) : plain_color(&g->room, c);
    }
    draw_colors(g, dots, size, RICH_THING, left, top, out);
}

/* Each metal's light, face, dark and sign, the same in both graphics. */
static const uint8_t METAL[COIN_VALUES][4] = {
    { 0x37, 0x27, 0x17, 0x07 }, /* a penny, yellow */
    { 0x27, 0x17, 0x07, 0x37 }, /* bronze */
    { 0x30, 0x10, 0x00, 0x0F }, /* silver */
    { 0x38, 0x27, 0x17, 0x07 }, /* gold */
    { 0x30, 0x3C, 0x2C, 0x0C }, /* platinum */
};

static uint8_t metal_color(const uint8_t metal[4], char letter) {
    switch (letter) {
    case 'c': return metal[0];
    case 'g': return metal[1];
    case 'r': return metal[2];
    case 'i': return metal[3];
    default: return 0x0F;
    }
}

void art_coin(const Game *g, int value, int x, int y, Color out[VIEW_H][VIEW_W]) {
    const int kind = coin_index(value), turn = g->new_art ? g->clock >> 3 & 3 : 0;
    const bool big = kind == COIN_VALUES - 1;
    const int size = big ? BIG_ART : 16, left = x - (size - 16) / 2, top = y - (size - 16) / 2;
    const char *letters = big ? big_coin_art[turn][0] : coin_art[kind][turn][0];
    uint8_t dots[BIG_ART * BIG_ART];
    for (int i = 0; i < size * size; i++) {
        const char c = letters[i / size * (size + 1) + i % size];
        dots[i] = c == '.' ? ART_CLEAR : metal_color(METAL[kind], c);
    }
    draw_colors(g, dots, size, RICH_THING, left, top, out);
}

void art_big_heart(const Game *g, int x, int y, Color out[VIEW_H][VIEW_W]) {
    enum { BROWN = 0x17, WHITE = 0x30 }; /* of the original's hearts */
    const bool painted = g->new_art && change_on(g, CHANGE_ENEMIES);
    uint8_t dots[BIG_ART * BIG_ART];
    for (int i = 0; i < BIG_ART * BIG_ART; i++) {
        switch (big_heart_art[i / BIG_ART][i % BIG_ART]) {
        case '.': dots[i] = ART_CLEAR; break;
        case 'k': dots[i] = painted ? 0x0F : BROWN; break;
        case 'g': dots[i] = painted ? 0x27 : WHITE; break;
        case 'd': dots[i] = painted ? 0x17 : WHITE; break;
        case 'c': dots[i] = painted ? heart_cream(g) : WHITE; break;
        case 'w': dots[i] = painted ? 0x37 : BROWN; break;
        case 'R': dots[i] = !painted ? BROWN : art_rich(g) ? 0x16 : 0x06; break; /* 16-Bit shades it by itself */
        default: dots[i] = painted ? 0x16 : BROWN; break;
        }
    }
    draw_colors(g, dots, BIG_ART, RICH_BADGE, x - (BIG_ART - 16) / 2, y - (BIG_ART - 16) / 2, out);
}

void art_chest(const Game *g, int x, int y, Color out[VIEW_H][VIEW_W]) {
    draw_either(g, chest_art[0], CHEST_ART, x, y, out);
}

/* Black, then the stone's dark, face and light, gold's light, face and dark, the blade's sheen and shade, and white. In the
 * original's graphics it has the colors of its
 * sprites. */
static uint8_t pedestal_color(const Game *g, char letter) {
    static const char letters[] = "ksmhcgrbow";
    static const uint8_t painted[] = { 0x0F, 0x00, 0x10, 0x30, 0x37, 0x27, 0x17, 0x21, 0x11, 0x30 };
    static const char plain[] = "kblllgrbbl"; /* of plain_color */
    const int i = (int)(strchr(letters, letter) - letters);
    return g->new_art ? painted[i] : plain_color(&g->room, plain[i]);
}

static void draw_pedestal_part(const Game *g, const char *letters, int size, int left, int top, Color out[VIEW_H][VIEW_W]) {
    uint8_t dots[PEDESTAL_ART * PEDESTAL_ART];
    for (int i = 0; i < size * size; i++) {
        const char c = letters[i / size * (size + 1) + i % size];
        dots[i] = c == '.' ? ART_CLEAR : pedestal_color(g, c);
    }
    draw_colors(g, dots, size, RICH_THING, left, top, out);
}

void art_pedestal(const Game *g, bool sword, int x, int y, Color out[VIEW_H][VIEW_W]) {
    enum { SPOTS = 4, TWINKLE = 20, TURN = 64 };
    static const struct { int8_t x, y; } spot[SPOTS] = { { 6, 1 }, { 27, 7 }, { 4, 13 }, { 25, -3 } };
    static const int8_t size[5] = { 0, 1, 2, 1, 0 };
    const int left = x + 8 - PEDESTAL_ART / 2, top = y + 16 - PEDESTAL_ART;
    draw_pedestal_part(g, pedestal_art[sword][0], PEDESTAL_ART, left, top, out);
    for (int i = 0; i < SPOTS && sword; i++) { /* one after another, each a single sprite on the NES */
        const int age = (g->clock + i * TURN) & 0xFF;
        if (age < TWINKLE * 4) draw_pedestal_part(g, sparkle_art[size[age / (TWINKLE * 4 / 5)]][0], SPARKLE_ART, left + spot[i].x, top + spot[i].y, out);
    }
}

enum { SMOKE_FRAME = 0x9F }; /* the original's sprites, four of them */

bool art_smoke(const Game *g, int frame, int x, int y, Color out[VIEW_H][VIEW_W]) {
    if (frame < SMOKE_FRAME || frame >= SMOKE_FRAME + 4) return false;
    uint8_t dots[256];
    const char *letters = smoke_art[frame - SMOKE_FRAME][0];
    for (int i = 0; i < 256; i++) dots[i] = letters[i / 16 * ART_ROW + i % 16] == '.' ? ART_CLEAR : color(&g->room, letters[i / 16 * ART_ROW + i % 16], 0);
    draw_colors(g, dots, 16, RICH_THING, x, y, out);
    return true;
}

bool art_enemy(const Game *g, const Rom *rom, const Enemy *e, Color out[VIEW_H][VIEW_W]) {
    enum { BELL_FRAME = 0x8A }; /* the original's sprite */
    if (e->type == KIND_TREASURE) {
        art_item(g, rom, e->timer, e->view_x, e->view_y, out);
    } else if (e->type == KIND_BELL || (g->bell_scene == BELL_OFFERED && e->frame == BELL_FRAME)) {
        draw_edged(g, *tower_bell_picture(rom), true, e->view_x, e->view_y, out);
    } else if (e->slain && drop_hearts(e->drop)) {
        const int count = drop_hearts(e->drop);
        for (int i = 0; i < count; i++) {
            const struct HeartPlace at = heart_places[count - 1][i];
            draw_heart(g, rom, e, false, e->view_x + at.x, e->view_y + at.y, out);
        }
    } else if (e->slain && e->drop != DROP_NONE) {
        art_coin(g, e->drop, e->view_x, e->view_y, out);
    } else if (!e->slain && e->type == KIND_HEART) {
        draw_heart(g, rom, e, true, e->view_x, e->view_y, out);
    } else if (!e->slain || !art_smoke(g, e->frame, e->view_x, e->view_y, out)) {
        return art_creature(g, rom, e, out);
    }
    return true;
}
