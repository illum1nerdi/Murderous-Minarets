#include "rich_page.h"

#include "ramps.h"

#include <math.h>
#include <string.h>

enum { DOTS = VIEW_W * VIEW_H };

static float limit(float v, float low, float high) { return v < low ? low : v > high ? high : v; }

typedef struct { int left, top, right, bottom, size; } Piece;
typedef enum { NOT_OURS, BLACK, INKED } Sort;

static Sort sort_of(Color c) { return c & COLOR_RICH ? NOT_OURS : (c & 15) > 13 || c == 0x0D || c == 0x1D ? BLACK : INKED; }

/* Numbers the dots that hang together, from 1. The black ones do by their sides, others by
 * their corners too. */
static int find_pieces(const uint8_t *sort, int w, int h, int32_t *piece, Piece *list) {
    static int32_t queue[DOTS];
    int count = 0;
    memset(piece, 0, (size_t)(w * h) * sizeof *piece);
    for (int start = 0; start < w * h; start++) {
        if (piece[start] || sort[start] == NOT_OURS) continue;
        Piece p = { w, h, 0, 0, 1 };
        queue[0] = start;
        piece[start] = ++count;
        for (int i = 0; i < p.size; i++) {
            const int x = queue[i] % w, y = queue[i] / w;
            if (x < p.left) p.left = x;
            if (x > p.right) p.right = x;
            if (y < p.top) p.top = y;
            if (y > p.bottom) p.bottom = y;
            for (int n = 0; n < 9; n++) {
                const int dx = n % 3 - 1, dy = n / 3 - 1, nx = x + dx, ny = y + dy;
                if ((dx && dy && sort[start] == BLACK) || nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                if (piece[ny * w + nx] || sort[ny * w + nx] != sort[start]) continue;
                piece[ny * w + nx] = count;
                queue[p.size++] = ny * w + nx;
            }
        }
        list[count] = p;
    }
    return count;
}

/* Five bits a color leave steps in a smooth area; this breaks them up. */
static Color dithered(const float c[3], int x, int y) {
    static const int8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    const float by = ((float)bayer[y & 3][x & 3] - 7.5f) * .5f;
    return color_rich(c[0] + by, c[1] + by, c[2] + by);
}

static float chance(uint32_t n) { /* 0 to 1, always the same */
    n = (n ^ n >> 15) * 0x2C1B3C6Du;
    n = (n ^ n >> 12) * 0x297A2D39u;
    return (float)((n ^ n >> 15) & 0xFFFF) / 65535;
}

static float chance_at(int x, int y) { return chance((uint32_t)(y * 7919 + x) + 0x9E37u); }

static bool star_at(int x, int y, float *light) {
    const float c = chance_at(x, y);
    *light = (c - .9965f) / .0035f;
    return c > .9965f;
}

static void back_color(RichBack back, int x, int y, int h, float c[3]) {
    const float down = (float)y / (float)h;
    float light;
    c[0] = c[1] = c[2] = 0;
    if (back == RICH_NIGHT) {
        c[0] = 5 + 24 * down * down, c[1] = 6 + 12 * down, c[2] = 22 + 38 * down;
        if (star_at(x, y, &light)) for (int k = 0; k < 3; k++) c[k] += 50 + 110 * light;
    } else if (back == RICH_WEAVE) {
        const int a = (x + y) & 15, b = (x - y) & 15;
        const float line = a == 0 || b == 0 ? 11 : a == 1 || b == 15 ? -5 : 0;
        c[0] = 14 + line, c[1] = 12 + line * .9f, c[2] = 34 - 10 * down + line * 1.6f;
    }
}

static void panel_color(const Piece *p, int x, int y, float c[3]) {
    static const float above[3] = { 38, 44, 104 }, below[3] = { 12, 12, 40 };
    const float t = limit((float)(y - p->top) / (float)(p->bottom - p->top + 1), 0, 1);
    float shade = 1;
    if (y - p->top < 2 || x - p->left < 2) shade = .7f; /* the frame's own shadow */
    for (int k = 0; k < 3; k++) c[k] = (above[k] + (below[k] - above[k]) * t) * shade;
}

static void paint_page(const Color *from, int w, int h, RichBack back, Color *to) {
    enum { LETTER_H = 11, SMALL = 90, FILLED = 5, BUTTON_H = 24, EDGE = 3 };
    static uint8_t sort[DOTS];
    static int32_t piece[DOTS];
    static Piece list[DOTS + 1];
    static uint8_t run[DOTS], place[DOTS]; /* how many dots of one color stand here, and which of them this is */
    for (int i = 0; i < w * h; i++) sort[i] = (uint8_t)sort_of(from[i]);
    find_pieces(sort, w, h, piece, list);
    for (int x = 0; x < w; x++)
        for (int y = 0, end; y < h; y = end) {
            for (end = y + 1; end < h && end - y < 255 && from[end * w + x] == from[y * w + x]; end++) {}
            for (int i = y; i < end; i++) run[i * w + x] = (uint8_t)(end - y), place[i * w + x] = (uint8_t)(i - y);
        }
    for (int y = 0; y < h; y++) {
        const Piece *around = NULL; /* the window this line is in */
        for (int x = 0; x < w; x++) {
            const int i = y * w + x;
            const Piece *p = &list[piece[i]];
            float c[3];
            if (sort[i] == NOT_OURS) { to[i] = from[i]; continue; }
            const bool left_in = x && sort[i - 1] == INKED, up_in = y && sort[i - w] == INKED;
            if (sort[i] == BLACK) {
                if (p->size >= SMALL || !around) around = p;
                else p = around;
                const bool outside = p->left == 0 || p->right == w - 1 || p->top == 0 || p->bottom == h - 1;
                if (outside) back_color(back, x, y, h, c);
                else panel_color(p, x, y, c);
                const bool cast = x && y && sort[i - w - 1] == INKED;
                if (cast || left_in || up_in) for (int k = 0; k < 3; k++) c[k] *= cast ? .3f : .62f;
                to[i] = dithered(c, x, y);
                continue;
            }
            const int nes = from[i] & 63, tall = p->bottom - p->top + 1;
            const bool right_in = x < w - 1 && sort[i + 1] == INKED, down_in = y < h - 1 && sort[i + w] == INKED;
            float level;
            const Ramp *ramp = ramp_of(nes, &level);
            Ramp own;
            if (!ramp) {
                const uint8_t three[3] = { (uint8_t)(nes >= 16 ? nes - 16 : nes), (uint8_t)nes, (uint8_t)(nes < 48 ? nes + 16 : nes) };
                ramp_from_nes(three, .84f, &own);
                ramp = &own, level = .57f;
            }
            if (tall <= LETTER_H) {
                level += .20f * (.5f - (float)(y - p->top) / (float)(tall > 1 ? tall - 1 : 1));
            } else {
                level += (up_in ? 0 : .08f) - (down_in ? 0 : .10f) + (left_in ? 0 : .05f) - (right_in ? 0 : .07f);
                if (run[i] < FILLED) level += .07f * sinf((float)(x + y) * .11f); /* a shine along the metal */
                else if (tall <= BUTTON_H) level += .34f * (.42f - (float)(y - p->top) / (float)tall);
                else { /* darker toward its edges */
                    const int down = place[i] < run[i] - 1 - place[i] ? place[i] : run[i] - 1 - place[i];
                    int near = down < EDGE ? down : EDGE;
                    for (int n = 1; n <= near; n++) if (x < n || x + n >= w || from[i - n] != from[i] || from[i + n] != from[i]) near = n - 1;
                    level += .05f * (float)(near - 1);
                }
            }
            ramp_at(ramp, limit(level, .04f, .97f), c);
            to[i] = color_rich(c[0], c[1], c[2]);
        }
    }
    for (int y = 1; y < h; y++) /* the letters' shadows on what was painted before */
        for (int x = 1; x < w; x++) {
            const int i = y * w + x, by = i - w - 1;
            if (sort[i] != NOT_OURS || sort[by] != INKED || list[piece[by]].bottom - list[piece[by]].top >= LETTER_H) continue;
            const Color c = from[i];
            to[i] = (Color)(COLOR_RICH | (c >> 10 & 31) * 5 / 16 << 10 | (c >> 5 & 31) * 5 / 16 << 5 | (c & 31) * 5 / 16);
        }
}

void rich_page(Color *dots, int w, int h, int stride, RichBack back) {
    static Color from[DOTS], now[DOTS], to[DOTS];
    static int kept_w, kept_h, kept_back;
    for (int y = 0; y < h; y++) memcpy(now + y * w, dots + y * stride, (size_t)w * sizeof *now);
    const size_t size = (size_t)(w * h) * sizeof *now;
    if (w != kept_w || h != kept_h || (int)back != kept_back || memcmp(now, from, size)) { /* most stand still */
        memcpy(from, now, size);
        kept_w = w, kept_h = h, kept_back = (int)back;
        paint_page(from, w, h, back, to);
    }
    for (int y = 0; y < h; y++) memcpy(dots + y * stride, to + y * w, (size_t)w * sizeof *to);
}

void rich_beside(RichBack back, WidePicture *picture) {
    const int left = (picture->w - VIEW_W) / 2;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < picture->w; x++) {
            if (x == left) x += VIEW_W;
            if (x >= picture->w) break;
            float c[3];
            back_color(back, x - left + VIEW_W, y, VIEW_H, c);
            picture->dot[y][x] = dithered(c, x - left + VIEW_W, y);
        }
}
