#include "ending_art.h"

#include "ending.h"
#include "art.h"
#include "enemy_paint.h"
#include "rich_art.h"
#include "rich_page.h"
#include "item_art.h"

#include <math.h>
#include <string.h>

enum { BANK_CODE = 0, BANK_TEXT = 3, BLACK = 0x0F };

/* ---- painting the figures ----
 *
 * Every dot of the original's outline and features stays, and only the colors inside
 * change. A figure's dots are BLACK_DOT, WHITE_DOT or BROWN_DOT. Its new colors are few
 * enough for four sprite palettes: 0F 1C 2C, 16 27 37, 06 16 26 and 07 17 30. */

enum { BLACK_DOT = 1, WHITE_DOT, BROWN_DOT };
enum { FIGURE_W = 36, FIGURE_H = 48 };
enum { NONE = -1 };

typedef struct { int w, h; uint8_t dot[FIGURE_H][FIGURE_W]; } Shape;
typedef struct { int color[FIGURE_H][FIGURE_W]; } Paint;
typedef bool Mask[FIGURE_H][FIGURE_W];

static const int NEXT[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

#define EACH_DOT(s) for (int y = 0; y < (s)->h; y++) for (int x = 0; x < (s)->w; x++)

static bool has(const Shape *s, Mask m, int x, int y) { return x >= 0 && x < s->w && y >= 0 && y < s->h && m[y][x]; }

static bool is(const Shape *s, int x, int y, int dot) { return x >= 0 && x < s->w && y >= 0 && y < s->h && s->dot[y][x] == dot; }

/* Dots of one kind that hang together. */
typedef struct { Mask in; int left, right, top, bottom, count; double cx, cy; } Region;

/* Takes the next region with this kind of dot out of those not done yet. */
static bool next_region(const Shape *s, int dot, Mask done, Region *r) {
    static uint8_t at[FIGURE_H * FIGURE_W][2];
    EACH_DOT(s) {
        if (s->dot[y][x] != dot || done[y][x]) continue;
        *r = (Region){ .left = x, .right = x, .top = y, .bottom = y, .count = 1 };
        at[0][0] = (uint8_t)x, at[0][1] = (uint8_t)y;
        done[y][x] = true;
        for (int i = 0; i < r->count; i++) {
            const int px = at[i][0], py = at[i][1];
            r->in[py][px] = true;
            r->cx += px, r->cy += py;
            if (px < r->left) r->left = px;
            if (px > r->right) r->right = px;
            if (py > r->bottom) r->bottom = py;
            for (int n = 0; n < 4; n++) {
                const int nx = px + NEXT[n][0], ny = py + NEXT[n][1];
                if (!is(s, nx, ny, dot) || done[ny][nx]) continue;
                done[ny][nx] = true;
                at[r->count][0] = (uint8_t)nx, at[r->count++][1] = (uint8_t)ny;
            }
        }
        r->cx /= r->count, r->cy /= r->count;
        return true;
    }
    return false;
}

static void fill(const Shape *s, Mask m, int color, Paint *to) {
    EACH_DOT(s) if (m[y][x]) to->color[y][x] = color;
}

/* Lit from the upper left like a cushion, in colors from dark to light. */
static void swell(const Shape *s, Mask m, const uint8_t colors[3], double brighter, Paint *to) {
    static Picture p;
    static Light light;
    memset(&p, 0, sizeof p);
    p.w = s->w, p.h = s->h;
    EACH_DOT(s) p.dot[y][x] = m[y][x];
    paint_light(&p, 0, light);
    EACH_DOT(s) {
        if (!m[y][x]) continue;
        const int shade = (int)((light[y][x] + brighter) * 1.15 * 3);
        to->color[y][x] = colors[shade < 0 ? 0 : shade > 2 ? 2 : shade];
    }
}

typedef struct { int left, right; double down; } Row; /* down: 0 at the top of the cloth, 1 at its hem */

static bool row_of(const Shape *s, Mask m, int y, Row *row) {
    int top = FIGURE_H, bottom = 0;
    for (int v = 0; v < s->h; v++)
        for (int x = 0; x < s->w; x++)
            if (m[v][x]) {
                if (v < top) top = v;
                bottom = v;
            }
    row->left = NONE;
    for (int x = 0; x < s->w; x++)
        if (m[y][x]) {
            if (row->left == NONE) row->left = x;
            row->right = x;
        }
    row->down = (double)(y - top) / (bottom > top ? bottom - top : 1);
    return row->left != NONE;
}

/* The king's robe hangs from his shoulders in folds that open towards the hem. */
static void paint_robe(const Shape *s, Mask m, Paint *to) {
    static const double FULL_TURN = 6.283185307179586;
    static Paint p;
    for (int y = 0; y < s->h; y++) {
        Row row;
        if (!row_of(s, m, y, &row)) continue;
        for (int x = row.left; x <= row.right; x++) {
            if (!m[y][x]) continue;
            const double across = (x - row.left + .5) / (row.right - row.left + 1);
            const double fold = sin((across + .12 * (1 - row.down)) * 2.6 * FULL_TURN + .9);
            double light = .62 - .36 * across + fold * (.10 + .30 * row.down);
            if (x == row.right || !m[y][x + 1]) light -= .22;
            if (row.down == 1) light -= .15;
            p.color[y][x] = light < .02 && row.down > .25 ? BLACK : light < .3 ? 0x06 : light < .72 ? 0x16 : 0x26;
        }
    }
    for (int again = 0; again < 2; again++) /* no single stray dots */
        EACH_DOT(s) {
            int near[4], count = 0, best = 0, most = 0;
            if (!m[y][x]) continue;
            for (int n = 0; n < 4; n++)
                if (has(s, m, x + NEXT[n][0], y + NEXT[n][1])) near[count++] = p.color[y + NEXT[n][1]][x + NEXT[n][0]];
            for (int i = 0; i < count; i++) {
                int same = 0;
                for (int k = 0; k < count; k++) same += near[k] == near[i];
                if (near[i] == p.color[y][x]) most = 5;
                if (same > most) most = same, best = near[i];
            }
            if (count > 1 && most < 5) p.color[y][x] = best;
        }
    EACH_DOT(s) if (m[y][x]) to->color[y][x] = p.color[y][x];
}

/* The prince's cloak has the two teals of his armor: light where it swells, with thin
 * black lines where it folds. */
typedef struct { double place, start; int width; } Fold; /* its place at the hem, from 0 to 1, and how far down it starts */

static void paint_cloak(const Shape *s, Mask m, const Fold *folds, int count, Paint *to) {
    for (int y = 0; y < s->h; y++) {
        Row row;
        if (!row_of(s, m, y, &row)) continue;
        const int w = row.right - row.left + 1;
        for (int x = row.left; x <= row.right; x++)
            if (m[y][x]) to->color[y][x] = x - row.left < 1 + w * .10 && row.down > .08 ? 0x2C : 0x1C;
        for (int i = 0; i < count; i++) {
            const Fold *f = &folds[i];
            if (row.down < f->start) continue;
            const int at = (int)rint(row.left + w * (.5 + (f->place - .5) * (.55 + .45 * row.down)));
            if (has(s, m, at, y) && at != row.left && at != row.right) to->color[y][at] = BLACK;
            for (int d = 1; d <= f->width; d++)
                if (has(s, m, at + d, y) && to->color[y][at + d] != BLACK && row.down > f->start + .1 * d) to->color[y][at + d] = 0x2C;
        }
    }
}

static void start_paint(const Shape *s, Paint *to) {
    EACH_DOT(s) to->color[y][x] = s->dot[y][x] ? BLACK : NONE;
}

static const uint8_t GOLD[3] = { 0x16, 0x27, 0x37 };

/* In a box 34 wide and 48 high, two dots of it left of him. The original draws everything
 * in white and brown, so what a region is follows from its place. */
static void paint_king(const Shape *s, Paint *to) {
    static const uint8_t HAIR[3] = { 0x07, 0x17, 0x17 };
    enum { STAFF = 9, HIP = 36 };
    static Mask done, robe, chain, hem, low;
    static Region r;
    start_paint(s, to);
    memset(done, 0, sizeof done);
    memset(robe, 0, sizeof robe);
    while (next_region(s, WHITE_DOT, done, &r)) {
        const bool staff = r.cx <= STAFF;
        if (!staff && r.top <= 10) swell(s, r.in, GOLD, .12, to); /* the crown */
        else if (staff && r.bottom <= 16 && r.top < 15) swell(s, r.in, GOLD, .2, to);
        else if (staff && r.top < 19 && r.count > 2 && r.bottom - r.top < 6) fill(s, r.in, 0x37, to); /* the hand */
        else if (staff) { EACH_DOT(s) if (r.in[y][x]) to->color[y][x] = y < HIP ? 0x37 : 0x27; }
        else if (r.bottom < 19 || (r.cy < 22 && r.cx > 11 && r.cx < 19)) fill(s, r.in, 0x37, to); /* the face */
        else fill(s, r.in, 0x27, to);
    }
    while (next_region(s, BROWN_DOT, done, &r)) {
        if (r.bottom > 23) { EACH_DOT(s) robe[y][x] |= r.in[y][x]; }
        if (r.cx > STAFF && r.bottom <= 10) { EACH_DOT(s) if (r.in[y][x]) to->color[y][x] = x == r.left ? 0x26 : 0x16; }
        else if (r.cx <= STAFF && r.bottom <= 16) fill(s, r.in, 0x16, to);
        else if (r.cx > STAFF && r.cx < 21 && r.top < 22 && r.bottom <= 23) swell(s, r.in, HAIR, .12, to);
    }
    EACH_DOT(s) { /* the right of the face is in shadow */
        const bool face = s->dot[y][x] == WHITE_DOT && y >= 13 && y < 19;
        if (face && x > 14 && !(is(s, x + 1, y, WHITE_DOT))) to->color[y][x] = 0x27;
    }
    EACH_DOT(s) chain[y][x] = s->dot[y][x] == WHITE_DOT && y >= 20 && x > 7 && to->color[y][x] == 0x27;
    static Mask cloth;
    static Paint folds;
    EACH_DOT(s) cloth[y][x] = robe[y][x] || chain[y][x];
    paint_robe(s, cloth, &folds);
    EACH_DOT(s) if (robe[y][x]) to->color[y][x] = folds.color[y][x];
    EACH_DOT(s) low[y][x] = y > 40 && robe[y][x] && !has(s, robe, x, y + 1);
    EACH_DOT(s) hem[y][x] = y > 40 && robe[y][x] && has(s, low, x, y + 1);
    EACH_DOT(s) {
        if (hem[y][x]) to->color[y][x] = x % 4 == 1 ? 0x37 : 0x27;
        if (low[y][x]) to->color[y][x] = 0x16;
        if (chain[y][x] && y >= 29) to->color[y][x] = 0x37;
    }
}

/* From the front, in a box two dots left of him. */
static void paint_prince_front(const Shape *s, Paint *to) {
    static const Fold folds[] = { { .24, .5, 2 }, { .45, .3, 3 }, { .68, .4, 2 }, { .86, .55, 1 } };
    static Mask cloak;
    start_paint(s, to);
    EACH_DOT(s) {
        const int dot = s->dot[y][x];
        int *c = &to->color[y][x];
        cloak[y][x] = dot == BROWN_DOT && y > 13;
        if (dot == BROWN_DOT && y <= 5) *c = y >= 3 && x < 17 ? 0x27 : x < 13 ? 0x37 : x < 20 ? 0x27 : 0x16; /* crown */
        else if (dot == BROWN_DOT && y <= 13) *c = x < 13 ? 0x17 : 0x07; /* hair */
        else if (dot == WHITE_DOT && y <= 5) *c = x > 10 && x < 17 ? 0x16 : 0x37; /* the crown's stones */
        else if (dot == WHITE_DOT && y < 13) *c = (x > 14 && !(is(s, x + 1, y, WHITE_DOT) && y < 13)) || y == 12 ? 0x27 : 0x37; /* face */
        else if (dot == WHITE_DOT) *c = y >= 14 ? 0x30 : 0x37;
    }
    paint_cloak(s, cloak, folds, 4, to);
    EACH_DOT(s) {
        if (!cloak[y][x] || y <= 26) continue;
        if (!has(s, cloak, x, y + 1)) to->color[y][x] = 0x16;
        else if (!has(s, cloak, x, y + 2)) to->color[y][x] = x % 4 == 1 ? 0x37 : 0x27;
    }
}

/* From the side as he walks, in a box two dots left of him. */
static void paint_prince_side(const Shape *s, Paint *to) {
    static const Fold folds[] = { { .36, .3, 2 }, { .62, .5, 2 } };
    static const uint8_t BOOTS[3] = { 0x1C, 0x1C, 0x2C };
    static Mask done, cloak, boots;
    static Region r;
    int left = FIGURE_W, top = FIGURE_H, most = 0;
    start_paint(s, to);
    EACH_DOT(s) if (s->dot[y][x]) {
        if (x < left) left = x;
        if (y < top) top = y;
    }
    memset(done, 0, sizeof done);
    memset(cloak, 0, sizeof cloak);
    while (next_region(s, BROWN_DOT, done, &r))
        if (r.count > most) most = r.count, memcpy(cloak, r.in, sizeof cloak);
    EACH_DOT(s) {
        const int dot = s->dot[y][x], v = y - top;
        int *c = &to->color[y][x];
        boots[y][x] = dot == WHITE_DOT && v >= 23;
        if (dot == BROWN_DOT && !cloak[y][x]) {
            if (v <= 6) *c = v == 3 ? 0x27 : v >= 5 ? 0x16 : x < left + 8 ? 0x37 : 0x27; /* crown */
            else if (v <= 13) *c = is(s, x + 1, y, BLACK_DOT) || v > 11 ? 0x07 : 0x17; /* hair */
            else *c = is(s, x - 1, y, BLACK_DOT) || is(s, x, y - 1, BLACK_DOT) ? 0x2C : 0x1C; /* arm */
        } else if (dot == WHITE_DOT) {
            if (v <= 6) *c = 0x16;
            else if (v <= 13) *c = v >= 12 ? 0x27 : 0x37; /* face */
            else if (v <= 15) *c = 0x30; /* collar */
            else *c = 0x37; /* hand */
        }
    }
    swell(s, boots, BOOTS, .05, to);
    paint_cloak(s, cloak, folds, 2, to);
    EACH_DOT(s) if (cloak[y][x] && y - top >= 24 && !has(s, cloak, x, y + 1)) to->color[y][x] = 0x27;
}

/* A painted figure, in its NES colors or in those of its ramps. */
static void draw_colors(const Game *g, const uint8_t *dots, int w, int h, int left, int top, Color out[VIEW_H][VIEW_W]) {
    if (art_rich(g)) {
        rich_draw(rich_thing(dots, w, h, w, RICH_THING), 0, left, top, out);
        return;
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const uint8_t c = dots[y * w + x];
            if (c != ART_CLEAR && left + x < VIEW_W && top + y >= 0 && top + y < VIEW_H) out[top + y][left + x] = c;
        }
}

/* Painting takes a while, so a figure is painted again only when it moves. */
typedef struct { Shape shape; Paint paint; } Kept;

static void draw_figure(const Game *g, const Rom *rom, int first, int last, int left, int top, int w, int h,
                        void (*paint)(const Shape *, Paint *), Kept kept[8], Color out[VIEW_H][VIEW_W]) {
    static Shape s;
    memset(&s, 0, sizeof s);
    s.w = w, s.h = h;
    for (int i = last - 1; i >= first; i--) { /* earlier ones are in front */
        const Enemy *e = &g->enemy[i];
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                const int c = sprite_pixel(&g->room, rom, e->frame, x, y), px = e->view_x + x - left, py = e->view_y + y - top;
                if (c && px >= 0 && px < w && py >= 0 && py < h) s.dot[py][px] = (uint8_t)c;
            }
    }
    int found = 0;
    while (found < 7 && kept[found].shape.w && memcmp(&kept[found].shape, &s, sizeof s)) found++;
    if (memcmp(&kept[found].shape, &s, sizeof s)) {
        kept[found].shape = s;
        paint(&s, &kept[found].paint);
    }
    uint8_t dots[FIGURE_H * FIGURE_W];
    EACH_DOT(&s) dots[y * w + x] = kept[found].paint.color[y][x] == NONE ? ART_CLEAR : (uint8_t)kept[found].paint.color[y][x];
    if (art_rich(g)) { /* faces of their own color, where the NES has only its gold */
        enum { CROWN = 6, CHIN = 14 };
        int first = 0;
        while (first < w * h && dots[first] == ART_CLEAR) first++;
        for (int i = (first / w + CROWN) * w; i < (first / w + CHIN) * w; i++)
            if (s.dot[i / w][i % w] == WHITE_DOT && (dots[i] == 0x37 || dots[i] == 0x27)) dots[i]--;
    }
    draw_colors(g, dots, w, h, left, top, out);
}

/* The original draws a drop in two palettes. */
static void paint_drop(const Room *room, const Rom *rom, int frame, Picture *to) {
    static Picture p;
    static uint8_t drawn[8]; /* the frames kept, plus one, */
    static Picture kept[8];
    int i = 0;
    while (i < 7 && drawn[i] && drawn[i] != frame + 1) i++;
    if (drawn[i] != frame + 1) {
        memset(&p, 0, sizeof p);
        p.w = p.h = 16;
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                const int c = sprite_pixel(room, rom, frame, x, y);
                p.dot[y][x] = (uint8_t)(c == BLACK_DOT && sprite_palette(rom, frame, x) ? 5 : c);
            }
        enemy_paint(PAINT_FALLING_FIRE, false, &p, &kept[i]);
        drawn[i] = (uint8_t)(frame + 1);
    }
    *to = kept[i];
}

static void draw_drop(const Game *g, const Rom *rom, int frame, int left, int top, Color out[VIEW_H][VIEW_W]) {
    static const uint8_t colors[7] = { BLACK, 0x02, 0x12, 0x21, 0x16, 0x27, 0x37 };
    static Picture p;
    uint8_t dots[16 * 16];
    paint_drop(&g->room, rom, frame, &p);
    for (int i = 0; i < 16 * 16; i++) dots[i] = p.dot[i / 16][i % 16] ? colors[p.dot[i / 16][i % 16]] : ART_CLEAR;
    draw_colors(g, dots, 16, 16, left, top, out);
}

static bool repainted(const Game *g) { return g->new_art && change_on(g, CHANGE_ENDING); }

bool render_ending_figures(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    enum { PRINCE_PARTS = 4, FIGURES = 10, KING_LEFT = 118, KING_TOP = 88, KING_W = 34, KING_H = 48, PRINCE_LEFT = 150, PRINCE_H = 32, MARGIN = 2 };
    static Kept king[8], front[8], side[8];
    if (g->ending < ENDING_FIRE || !repainted(g)) return false;
    if (!ending_fills_view(g)) {
        for (int i = ENEMY_MAX - 1; i >= 0; i--)
            if (g->enemy[i].built) draw_drop(g, rom, g->enemy[i].frame, g->enemy[i].view_x, g->enemy[i].view_y, out);
        return true;
    }
    if (g->ending < ENDING_THRONE) return true;
    const bool before_him = g->ending >= ENDING_TALK;
    int left = VIEW_W, top = VIEW_H;
    for (int i = 0; i < PRINCE_PARTS; i++) {
        const Enemy *e = &g->enemy[i];
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++)
                if (sprite_pixel(&g->room, rom, e->frame, x, y) && e->view_x + x < left) left = e->view_x + x;
        if (e->view_y < top) top = e->view_y;
    }
    draw_figure(g, rom, PRINCE_PARTS, FIGURES, KING_LEFT, KING_TOP, KING_W, KING_H, paint_king, king, out);
    draw_figure(g, rom, 0, PRINCE_PARTS, before_him ? PRINCE_LEFT : left - MARGIN, top, FIGURE_W, PRINCE_H, before_him ? paint_prince_front : paint_prince_side, before_him ? front : side, out);
    return true;
}

/* ---- the text ---- */

enum {
    LETTERS = 0xBAB0, /* 8 rows each, with a bit for each dot */
    NEW_ROW = 0x2A, END = 0x26, SPACE = 0x24, FIRST_PICTURE = 0x80,
    ROW = 16, SIGN = 8, MARGIN = 8, PICTURE = 16, PICTURE_LEFT = 120
};

/* In letters like ASCII: the scrolls up to END, and each caption one row, of which the last
 * two in the USA release come together. The releases differ in a few words. */
enum { CAPTION_ROWS = 4 };
typedef struct { uint16_t prologue, story, credits, caption[CAPTION_ROWS]; /* 0 for none */ } Texts;
static const Texts release_texts[] = {
    [ROM_USA] = { 0xE27D, 0xEA0F, 0xED9D, { 0xDFAB, 0xDFC8, 0xDFE5, 0xDFFE } },
    [ROM_JAPAN] = { 0xE423, 0xEBB3, 0xEF41, { 0xE146, 0xE163, 0xE180 } },
};

enum { FADE_CLOCK = 8 }; /* before the credits */

int story_length(const Rom *rom) { return rom->release == ROM_JAPAN ? STORY_LENGTH_JAPAN : STORY_LENGTH; }
int credits_length(const Rom *rom) { return rom->release == ROM_JAPAN ? CREDITS_LENGTH_JAPAN : CREDITS_LENGTH; }

/* How many lines a text has risen after so many steps. */
static int risen(const Rom *rom, int clock) { return clock * (rom->release == ROM_JAPAN ? 101 : 88) >> 8; }

/* The new colors run down each letter. */
static const uint8_t white_letters[SIGN] = { 0x30, 0x30, 0x37, 0x37, 0x37, 0x27, 0x27, 0x27 };
static const uint8_t gold_letters[SIGN] = { 0x37, 0x37, 0x27, 0x27, 0x27, 0x17, 0x17, 0x17 };

static int letter(int sign) {
    if (sign < 10) return sign;
    if (sign >= 'A' && sign <= 'Z') return sign - 'A' + 10;
    switch (sign) {
    case '_': return 40; /* ' */
    case '`': return 41; /* ! */
    case '9': return 51; /* ? */
    case ':': return 52; /* " */
    case ';': return 53; /* , */
    case '<': return 54; /* - */
    case '=': return 55; /* . */
    case 0x5C: return 37; /* (c) */
    default: return NONE;
    }
}

void render_sign(const Rom *rom, int sign, int left, int top, const uint8_t colors[SIGN_LINES], Color out[VIEW_H][VIEW_W]) {
    const int n = letter(sign);
    if (n == NONE) return;
    for (int y = 0; y < SIGN; y++) {
        if (top + y < 0 || top + y >= VIEW_H) continue;
        const int dots = rom_byte(rom, BANK_TEXT, (unsigned)(LETTERS + n * SIGN + y));
        for (int x = 0; x < SIGN; x++)
            if (dots >> (7 - x) & 1 && left + x < VIEW_W) out[top + y][left + x] = colors[y];
    }
}

/* ---- the story's small pictures ----
 *
 * The original has them from its menus. Each painter gets their dots, 1 to 3, and answers
 * with NES colors. */

typedef struct { uint8_t dot[PICTURE][PICTURE]; } Small;

static bool on(const Small *s, int x, int y) { return x >= 0 && x < PICTURE && y >= 0 && y < PICTURE && s->dot[y][x]; }

static bool is_dot(const Small *s, int x, int y, int dot) { return on(s, x, y) && s->dot[y][x] == dot; }

static int beside(const Small *s, int x, int y) {
    int count = 0;
    for (int n = 0; n < 4; n++) count += on(s, x + NEXT[n][0], y + NEXT[n][1]);
    return count;
}

/* The places below count from the corner of what is drawn. */
static void corner_of(const Small *s, int *left, int *top) {
    *left = *top = PICTURE;
    for (int y = 0; y < PICTURE; y++)
        for (int x = 0; x < PICTURE; x++)
            if (s->dot[y][x]) {
                if (x < *left) *left = x;
                if (y < *top) *top = y;
            }
}

#define EACH_SMALL for (int y = 0; y < PICTURE; y++) for (int x = 0; x < PICTURE; x++)

static void paint_sword(const Small *s, uint8_t to[PICTURE][PICTURE]) {
    enum { SHADE = 1, STEEL = 2 };
    int right = 0, count = 0, seen = 0, middle = 0;
    int on_line[PICTURE * 2] = { 0 }; /* how many dots of the blade on each diagonal */
    EACH_SMALL if (s->dot[y][x] && x > right) right = x;
    const int hilt = right - 4;
    EACH_SMALL if (s->dot[y][x] == STEEL && x < hilt) on_line[x - y + PICTURE]++, count++;
    for (; middle < PICTURE * 2 && (seen += on_line[middle]) * 2 <= count; middle++) {}
    EACH_SMALL {
        const int line = x - y + PICTURE;
        if (s->dot[y][x] == STEEL) to[y][x] = x >= hilt ? 0x37 : line > middle ? 0x30 : line == middle ? 0x10 : 0x00;
        else if (s->dot[y][x] == SHADE) to[y][x] = on(s, x - 1, y) && on(s, x, y - 1) ? 0x17 : 0x27;
    }
}

static void paint_flask(const Small *s, uint8_t to[PICTURE][PICTURE]) {
    enum { GLASS = 1, SHINE = 2, DRINK = 3 };
    static Picture p;
    static Light light;
    int left, top;
    corner_of(s, &left, &top);
    memset(&p, 0, sizeof p);
    p.w = p.h = PICTURE;
    EACH_SMALL p.dot[y][x] = s->dot[y][x] == DRINK;
    paint_light(&p, 0, light);
    EACH_SMALL {
        const int dot = s->dot[y][x], u = x - left, v = y - top;
        const bool label = v >= 9 && v <= 13 && u >= 1 && u <= 8;
        if (dot == DRINK) to[y][x] = light[y][x] > .62 ? 0x23 : light[y][x] > .3 ? 0x13 : 0x03;
        else if (dot == GLASS) to[y][x] = label ? u >= 7 || v == 13 ? 0x17 : 0x27 : u + v >= 15 || (v >= 13 && u > 6) ? 0x1A : 0x2A;
        else if (dot == SHINE) to[y][x] = label ? 0x37 : 0x30;
    }
}

static void paint_book(const Small *s, uint8_t to[PICTURE][PICTURE]) {
    enum { LEATHER = 1, PAGES = 2, GEM = 3 };
    int left, top, bottom = 0, count = 0;
    double gx = 0, gy = 0;
    corner_of(s, &left, &top);
    EACH_SMALL {
        if (s->dot[y][x]) bottom = y;
        if (s->dot[y][x] == GEM) gx += x, gy += y, count++;
    }
    if (count) gx /= count, gy /= count;
    EACH_SMALL {
        const double off = x - gx + y - gy;
        switch (s->dot[y][x]) {
        case LEATHER: to[y][x] = !on(s, x - 1, y) || y - top <= 1 ? 0x21 : is_dot(s, x + 1, y, PAGES) || y >= bottom - 2 ? 0x02 : 0x12; break;
        case PAGES: to[y][x] = x > gx + 1 && (!is_dot(s, x + 1, y, PAGES) || (y - top) % 3 == 2) ? 0x27 : 0x37; break;
        case GEM: to[y][x] = off < -1 ? 0x30 : off < 1.5 ? 0x2A : 0x1A; break;
        }
    }
}

/* Around, in four colors from light to dark. */
static void paint_ball(const Small *s, const uint8_t colors[4], uint8_t to[PICTURE][PICTURE]) {
    enum { SHINE = 2 };
    double cx = 0, cy = 0;
    int count = 0;
    EACH_SMALL if (s->dot[y][x] && beside(s, x, y) > 2) cx += x, cy += y, count++;
    if (!count) return;
    cx /= count, cy /= count;
    const double r = sqrt(count / 3.141592653589793);
    EACH_SMALL {
        const int shade = (int)(hypot(x - cx + r * .35, y - cy + r * .4) / r * 4 / 1.45);
        if (s->dot[y][x]) to[y][x] = s->dot[y][x] == SHINE ? 0x30 : colors[shade > 3 ? 3 : shade];
    }
}

static void paint_mace(const Small *s, uint8_t to[PICTURE][PICTURE]) {
    static const uint8_t iron[4] = { 0x30, 0x10, 0x00, 0x00 };
    int left, top;
    corner_of(s, &left, &top);
    paint_ball(s, iron, to);
    EACH_SMALL if (s->dot[y][x] && beside(s, x, y) < 3 && hypot(x - left - 5.5, y - top - 5.5) > 4.2) to[y][x] = x - left + y - top < 10 ? 0x37 : 0x27;
}

static void paint_orb(const Small *s, uint8_t to[PICTURE][PICTURE]) {
    static const uint8_t glass[4] = { 0x31, 0x21, 0x12, 0x02 };
    paint_ball(s, glass, to);
}

static void draw_small(const Game *g, const Rom *rom, int tile, int left, int top, Color out[VIEW_H][VIEW_W]) {
    static const struct { uint8_t tile, colors[3]; void (*paint)(const Small *, uint8_t[PICTURE][PICTURE]); } pictures[] = {
        { 0xB4, { 0x00, 0x30, 0x30 }, paint_sword }, { 0xC8, { 0x28, 0x30, 0x12 }, paint_flask }, { 0xF0, { 0x11, 0x30, 0x2A }, paint_book },
        { 0xE8, { 0x00, 0x30, 0x30 }, paint_mace }, { 0xE0, { 0x28, 0x30, 0x12 }, paint_orb }, { 0xBC, { 0x00, 0x30, 0x30 }, NULL },
    };
    enum { FALLING = 0xBC, FALLING_FRAME = 0xE4, FALLING_LEFT = 4 };
    if (top <= -PICTURE || top >= VIEW_H) return;
    if (tile == FALLING && repainted(g)) { /* the drop from the scene before */
        draw_drop(g, rom, FALLING_FRAME, left + FALLING_LEFT, top, out);
        return;
    }
    for (size_t i = 0; i < sizeof pictures / sizeof *pictures; i++) {
        if (pictures[i].tile != tile) continue;
        uint8_t chr[PICTURE_BYTES], to[PICTURE][PICTURE] = { { 0 } };
        Small s;
        room_menu_picture(rom, tile, chr);
        EACH_SMALL {
            const int at = x / 8 * 32 + y / 8 * 16 + y % 8, bit = 7 - x % 8;
            const int c = (chr[at] >> bit & 1) | (chr[at + 8] >> bit & 1) << 1;
            s.dot[y][x] = (uint8_t)c;
            if (c) to[y][x] = pictures[i].colors[c - 1];
        }
        if (repainted(g)) pictures[i].paint(&s, to);
        EACH_SMALL if (!s.dot[y][x]) to[y][x] = ART_CLEAR;
        draw_colors(g, to[0], PICTURE, PICTURE, left, top, out);
    }
}

/* The story before the game shows items, in the original's colors or as they look in the game. */
static void draw_item(const Game *g, const Rom *rom, int tile, bool fancy, int left, int top, Color out[VIEW_H][VIEW_W]) {
    static const struct { uint8_t tile, item, colors[3]; } items[] = {
        { 0xC0, ITEM_FIRE_MAGIC, { 0x00, 0x30, 0x16 } }, { 0x8C, ITEM_IRON_HELMET, { 0x00, 0x30, 0x30 } },
        { 0xE4, ITEM_LION_SHIELD, { 0x00, 0x30, 0x30 } }, { 0xC4, ITEM_HYPER_BOOTS, { 0x11, 0x30, 0x2A } },
        { 0xCC, ITEM_RED_NECKLACE, { 0x00, 0x30, 0x16 } }, { 0xA4, ITEM_PLATE_ARMOR, { 0x00, 0x30, 0x30 } },
        { 0x9C, ITEM_KINGS_SHIELD, { 0x28, 0x30, 0x12 } }, { 0xDC, ITEM_GAUNTLETS, { 0x00, 0x30, 0x30 } },
        { 0xBC, ITEM_EVIL_BELL, { 0x1C, 0x30, 0x1C } },
    };
    static const uint8_t golden[] = { 0x28, 0x30, 0x12 };
    const bool gold = rom->release == ROM_JAPAN && tile == 0xBC; /* the bell, which is on another line there */
    if (top <= -PICTURE || top >= VIEW_H) return;
    for (size_t i = 0; i < sizeof items / sizeof *items; i++) {
        if (items[i].tile != tile) continue;
        uint8_t chr[PICTURE_BYTES];
        const ItemPicture *picture = fancy ? item_picture(rom, items[i].item) : NULL;
        room_menu_picture(rom, tile, chr);
        EACH_SMALL {
            const int at = x / 8 * 32 + y / 8 * 16 + y % 8, bit = 7 - x % 8;
            const int c = (chr[at] >> bit & 1) | (chr[at + 8] >> bit & 1) << 1;
            if (top + y < 0 || top + y >= VIEW_H) continue;
            if (picture && (*picture)[y][x] != ART_CLEAR) out[top + y][left + x] = (*picture)[y][x];
            else if (!picture && c) out[top + y][left + x] = (gold ? golden : items[i].colors)[c - 1];
        }
        if (picture && art_rich(g)) rich_draw(rich_thing((*picture)[0], ITEM_ART, ITEM_ART, ITEM_ART, RICH_THING), 0, left, top, out);
    }
}

/* The story before the game in our own words, after the Japanese manual's. A line has room for
 * 30 letters, and a number from FIRST_PICTURE on is an item. */
static const char new_prologue[] =
    "\n\n"
    "\xC0" "\n"
    "\n"
    "  LONG AGO, IN THE AGES OF\n"
    "STONE AND COPPER, A TIME NOW\n"
    "KNOWN ONLY IN LEGEND, MEN AND\n"
    "MONSTERS SHARED THE WORLD.\n"
    "\n\n"
    "\x8C" "\n"
    "\n"
    "  PRINCE MYER WAS RESTLESS.\n"
    "HIS COMING-OF-AGE CEREMONY WAS\n"
    "NEAR, AND ON THAT DAY HE WOULD\n"
    "INHERIT THE THRONE OF WILLNER.\n"
    "TROUBLED BY THOUGHTS OF THE\n"
    "KINGDOM'S FUTURE, HE WENT\n"
    "ALONE TO THE LAKE NEAR THE\n"
    "CASTLE TO THINK.  BEFORE HE\n"
    "KNEW IT, NIGHT HAD FALLEN.\n"
    "SUDDENLY, A SHADOW FELL ACROSS\n"
    "THE MOONLIT WATER.  SLOWLY IT\n"
    "TOOK THE SHAPE OF A MAN, WHO\n"
    "STOOD UPON THE LAKE AND SPOKE.\n"
    "\n\n"
    "\xE4" "\n"
    "\n"
    "  \"PRINCE MYER!  LIGHT OF THE\n"
    "HOLY ROYAL HOUSE!  THE TIME\n"
    "HAS COME TO LIGHT UP THE\n"
    "DARKNESS.  THE DEMON KING\n"
    "RUBAS IS REACHING OUT FOR YOUR\n"
    "KINGDOM.  HE PLANS TO BUILD A\n"
    "CASTLE ON THE NORTHERN\n"
    "MOUNTAIN, RING MAGIC BELLS TO\n"
    "GATHER HIS MONSTERS, AND\n"
    "INVADE WILLNER IN A SINGLE\n"
    "STROKE.\n"
    "\n\n"
    "\xC4" "\n"
    "\n"
    "  \"IF YOU WANT LASTING PEACE\n"
    "FOR YOUR KINGDOM, YOU MUST GO\n"
    "TO THE DEMON KING'S PALACE,\n"
    "CLIMB ITS SEVEN TOWERS, AND\n"
    "BURN THEIR EVIL BELLS IN THE\n"
    "SACRED FLAME.  ONLY YOU CAN DO\n"
    "THIS, PRINCE MYER.  GO TO THE\n"
    "MOUNTAIN!  BURN THE SEVEN\n"
    "BELLS!  DEFEND YOUR KINGDOM!\"\n"
    "\n\n"
    "\xCC" "\n"
    "\n"
    "  WITH THOSE WORDS, THE SHADOW\n"
    "FADED INTO MIST AND WAS GONE,\n"
    "LEAVING THE BEAUTIFUL LAKE AS\n"
    "STILL AS BEFORE.\n"
    "\n\n"
    "\xA4" "\n"
    "\n"
    "  THE PRINCE STOOD DAZED.\n"
    "\"WAS THAT A MESSAGE FROM GOD?\"\n"
    "HE MURMURED.  THEN HE\n"
    "REMEMBERED THE LEGEND OF KHAN.\n"
    "\n\n"
    "\x9C" "\n"
    "\n"
    "  THE LEGEND SAID THAT WHEN\n"
    "THE IMAGE OF GOD APPEARED FROM\n"
    "THE LAKE, A YOUNG MAN WOULD BE\n"
    "GIVEN A GREAT POWER TO DEFEAT\n"
    "THE DEMON KING AND RESTORE\n"
    "PEACE TO THE KINGDOM.  THE\n"
    "PRINCE HURRIED BACK TO THE\n"
    "CASTLE AND TOLD THE KING WHAT\n"
    "HE HAD SEEN.\n"
    "\n\n"
    "\xDC" "\n"
    "\n"
    "  THE KING BELIEVED EVERY\n"
    "WORD.  FILLED WITH EXCITEMENT,\n"
    "HE ORDERED PRINCE MYER TO\n"
    "DESTROY RUBAS.  AND THE\n"
    "PRINCE, WHO LONGED FOR PEACE,\n"
    "MADE UP HIS MIND TO FIGHT.\n"
    "\n\n\n\n\n\n"
    "\xBC" "\n"
    "\n\n\n\n\n\n\n\n\n";

/* The story after the last fight, to go with it. Its last picture is as far down as the original's,
 * so that it takes as long. */
static const char new_story[] =
    "\n"
    "\xB4" "\n"
    "\n"
    "  THE LONG AND BITTER BATTLE\n"
    "WAS OVER AT LAST.  GAZING\n"
    "WEARILY AT THE RUINS OF\n"
    "RUBAS'S CASTLE, PRINCE MYER\n"
    "KNEW THAT HIS VICTORY HAD\n"
    "BROUGHT THE KINGDOM THE PEACE\n"
    "HE WAS PROMISED.\n"
    "\n\n"
    "\xC8" "\n"
    "\n"
    "  SUDDENLY, A FEELING OF\n"
    "WONDER FILLED HIS HEART.  HE\n"
    "LOOKED UP TO THE HEAVENS AND\n"
    "HEARD A VOICE FROM FAR ABOVE,\n"
    "THE SAME VOICE THAT HAD SPOKEN\n"
    "TO HIM AT THE LAKE.\n"
    "\n\n"
    "\xF0" "\n"
    "\n"
    "  \"MY NAME IS KHAN.  PRINCE\n"
    "MYER, YOU HAVE DONE A GREAT\n"
    "DEED.  THE SEVEN BELLS ARE\n"
    "BURNED, AND THE DEMON KING IS\n"
    "DEFEATED.  THE AGES OF STONE\n"
    "AND COPPER HAVE COME TO AN\n"
    "END, AND PEACE WILL FLOURISH\n"
    "IN YOUR KINGDOM.\"\n"
    "\n\n"
    "\xE8" "\n"
    "\n"
    "  THE PRINCE RETURNED AT ONCE\n"
    "TO BRING THE KING NEWS OF HIS\n"
    "VICTORY.\n"
    "\n\n"
    "\xE0" "\n"
    "\n"
    "  THE NEXT DAY HE TOOK THE\n"
    "THRONE, AND THE PEOPLE HAILED\n"
    "HIM AS THE KING OF LIGHT.  THE\n"
    "KINGDOM LIVED IN PEACE AND\n"
    "PROSPERITY FOR ABOUT A\n"
    "THOUSAND YEARS, UNTIL THE IRON\n"
    "AGE CAME, AND WITH IT THE\n"
    "RETURN OF THE DEMON KING.\n"
    "\n\n\n\n\n\n\n\n"
    "\xBC" "\n"
    "\n\n\n\n\n\n\n\n\n";

/* What stands under the king and the prince, in rows like the USA release's. */
static const struct { uint8_t col, row; const char *text; } new_caption[CAPTION_ROWS] = {
    { 7, 23, "HE TOOK THE THRONE" }, { 14, 23, "AND" }, { 7, 23, "PEACE WOULD REIGN" }, { 7, 26, "FOR YEARS TO COME." },
};

/* The next letter of a text of ours, or else of the ROM's, as the ROM has them. */
static int sign_at(const Rom *rom, const char *own, unsigned text) {
    if (!own) return rom_byte(rom, BANK_TEXT, text);
    const uint8_t sign = (uint8_t)own[text];
    switch (sign) {
    case 0: return END;
    case '\n': return NEW_ROW;
    case ' ': return SPACE;
    case '\'': return '_';
    case '!': return '`';
    case '?': return '9';
    case '"': return ':';
    case ',': return ';';
    case '-': return '<';
    case '.': return '=';
    default: return sign;
    }
}

/* Text is an address in the ROM, or a place in own if there is one. */
static void draw_scroll(const Game *g, const Rom *rom, const char *own, unsigned text, bool items, bool fancy, int top, Color out[VIEW_H][VIEW_W]) {
    static const uint8_t plain[SIGN] = { 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30 };
    int left = MARGIN, height = ROW;
    for (int sign; top < VIEW_H && (sign = sign_at(rom, own, text)) != END; text++) {
        if (sign == NEW_ROW) {
            top += height;
            left = MARGIN, height = ROW;
            continue;
        }
        if (sign >= FIRST_PICTURE) {
            if (items) draw_item(g, rom, sign, fancy, PICTURE_LEFT, top, out);
            else draw_small(g, rom, sign, PICTURE_LEFT, top, out);
            height = ROW * 2;
        } else {
            render_sign(rom, sign, left, top, fancy ? white_letters : plain, out);
        }
        left += SIGN;
    }
}

static void draw_caption(const Game *g, const Rom *rom, int number, Color out[VIEW_H][VIEW_W]) {
    /* Each begins with its place in the NES's video memory, a cell of 32 in a row. */
    static const uint8_t gray[SIGN] = { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10 };
    for (int i = number; i < (number == 2 ? CAPTION_ROWS : number + 1); i++) {
        const uint8_t *colors = repainted(g) ? gold_letters : gray;
        if (change_on(g, CHANGE_STORY_TEXT)) {
            const char *text = new_caption[i].text;
            for (int n = 0; text[n]; n++) render_sign(rom, sign_at(rom, text, (unsigned)n), (new_caption[i].col + n) * SIGN, new_caption[i].row * SIGN, colors, out);
            continue;
        }
        unsigned at = release_texts[rom->release].caption[i];
        if (!at) continue;
        const int cell = (rom_byte(rom, BANK_TEXT, at) << 8 | rom_byte(rom, BANK_TEXT, at + 1)) & 0x3FF;
        int left = cell % 32 * 8;
        for (at += 2; rom_byte(rom, BANK_TEXT, at) != NEW_ROW; at++, left += SIGN)
            render_sign(rom, rom_byte(rom, BANK_TEXT, at), left, cell / 32 * 8, colors, out);
    }
}

static void draw_text(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    enum { STORY_TOP = 260, CREDITS_TOP_USA = 278, CREDITS_TOP_JAPAN = 282, LAST_CAPTION = 2 };
    const bool ours = change_on(g, CHANGE_STORY_TEXT);
    const int credits_top = rom->release == ROM_JAPAN ? CREDITS_TOP_JAPAN : CREDITS_TOP_USA;
    switch (g->ending) {
    case ENDING_STORY:
        color_fill(out[0], BLACK, VIEW_H * VIEW_W);
        draw_scroll(g, rom, ours ? new_story : NULL, ours ? 0 : release_texts[rom->release].story, false, repainted(g), STORY_TOP - risen(rom, g->ending_clock), out);
        break;
    case ENDING_TALK:
        draw_caption(g, rom, g->ending_clock / CAPTION_LENGTH > LAST_CAPTION ? LAST_CAPTION : g->ending_clock / CAPTION_LENGTH, out);
        break;
    case ENDING_CREDITS: /* the room goes dark around the two */
        if (g->ending_clock < FADE_CLOCK * FADE_STEPS) {
            const int fade = 1 + g->ending_clock / FADE_CLOCK;
            draw_caption(g, rom, LAST_CAPTION, out);
            for (int y = 0; y < VIEW_H; y++)
                for (int x = 0; x < VIEW_W; x++) out[y][x] = color_faded(out[y][x], fade);
            break;
        }
        color_fill(out[0], BLACK, VIEW_H * VIEW_W);
        draw_scroll(g, rom, NULL, release_texts[rom->release].credits, false, repainted(g), credits_top - risen(rom, g->ending_clock), out);
        break;
    case ENDING_DONE:
        color_fill(out[0], BLACK, VIEW_H * VIEW_W);
        draw_scroll(g, rom, NULL, release_texts[rom->release].credits, false, repainted(g), credits_top - risen(rom, credits_length(rom)), out);
        break;
    default: break;
    }
}

bool ending_scrolls(const Game *g) {
    return art_rich(g) && repainted(g) && (g->ending == ENDING_STORY || g->ending == ENDING_DONE || (g->ending == ENDING_CREDITS && g->ending_clock >= FADE_CLOCK * FADE_STEPS));
}

void render_ending_text(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    draw_text(g, rom, out);
    if (ending_scrolls(g)) rich_page(out[0], VIEW_W, VIEW_H, VIEW_W, RICH_NIGHT);
    else if (art_rich(g) && repainted(g) && g->ending == ENDING_TALK) rich_page(out[0], VIEW_W, VIEW_H, VIEW_W, RICH_DARK);
}

void render_prologue(const Game *g, const Rom *rom, bool fancy, int clock, Color out[VIEW_H][VIEW_W]) {
    enum { PROLOGUE_TOP = 240 };
    const bool ours = change_on(g, CHANGE_STORY_TEXT);
    draw_scroll(g, rom, ours ? new_prologue : NULL, ours ? 0 : release_texts[rom->release].prologue, true, fancy, PROLOGUE_TOP - risen(rom, clock), out);
}
