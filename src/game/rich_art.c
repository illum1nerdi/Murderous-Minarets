#include "rich_art.h"

#include "item_art.h"
#include "ramps.h"

#include <math.h>
#include <string.h>

enum { MOST = RICH_WINDOW_MOST, COLORS_MOST = 15, FAMILIES = 7, INK = 0x0F };

/* The picture being painted. What a mask or a number has for a dot is at y * w + x. */
static int w, h;
static bool solid[MOST];
static float rgb[MOST][3];

typedef bool Mask[MOST];

static bool in(const bool *m, int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && m[y * w + x]; }

static const int8_t BESIDE[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

static bool at_edge(const bool *m, int x, int y) {
    return !in(m, x + 1, y) || !in(m, x - 1, y) || !in(m, x, y + 1) || !in(m, x, y - 1);
}

/* The dots that hang together with one, as numbers from 1; corners count or not. */
static int pieces(const bool *m, bool corners, int16_t *out) {
    static int16_t queue[MOST];
    int count = 0;
    memset(out, 0, (size_t)(w * h) * sizeof *out);
    for (int start = 0; start < w * h; start++) {
        if (!m[start] || out[start]) continue;
        int size = 1;
        queue[0] = (int16_t)start;
        out[start] = (int16_t)++count;
        for (int i = 0; i < size; i++)
            for (int n = 0; n < 9; n++) {
                const int dx = n % 3 - 1, dy = n / 3 - 1, x = queue[i] % w + dx, y = queue[i] / w + dy;
                if ((dx && dy && !corners) || !in(m, x, y) || out[y * w + x]) continue;
                out[y * w + x] = (int16_t)count;
                queue[size++] = (int16_t)(y * w + x);
            }
    }
    return count;
}

/* As paint_light: puffs the dots up like a cushion and lights them. */
static void puff(const bool *m, float *out) {
    static float height[2][(RICH_H + 2) * (RICH_W + 2)];
    int left = w, right = -1, top = h, bottom = -1;
    for (int i = 0; i < w * h; i++) {
        if (!m[i]) continue;
        const int x = i % w, y = i / w;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
    }
    if (right < 0) return;
    const int bw = right - left + 1, bh = bottom - top + 1, stride = bw + 2, size = 3 * (w > h ? w : h), rounds = size > 60 ? size : 60;
    memset(height[0], 0, (size_t)((bh + 2) * stride) * sizeof(float));
    memset(height[1], 0, (size_t)((bh + 2) * stride) * sizeof(float));
    for (int i = 0; i < rounds; i++) {
        const float *from = height[i & 1];
        float *to = height[~i & 1];
        for (int y = 0; y < bh; y++)
            for (int x = 0; x < bw; x++) {
                const int at = (y + 1) * stride + x + 1;
                if (m[(top + y) * w + left + x]) to[at] = (from[at - 1] + from[at + 1] + from[at - stride] + from[at + stride]) / 4 + .25f;
            }
    }
    const float *done = height[rounds & 1];
    for (int y = 0; y < bh; y++)
        for (int x = 0; x < bw; x++) {
            if (!m[(top + y) * w + left + x]) continue;
            const int at = (y + 1) * stride + x + 1;
            const float across = (sqrtf(done[at + 1] * 2) - sqrtf(done[at - 1] * 2)) / 2, down = (sqrtf(done[at + stride] * 2) - sqrtf(done[at - stride] * 2)) / 2;
            out[(top + y) * w + left + x] = (across * .55f + down * .62f + .56f) / sqrtf(across * across + down * down + 1);
        }
}

/* The outer edge leans to the color beside it, a little more where light falls. */
static void outline(const bool *dark, float lean) {
    static float before[MOST][3];
    memcpy(before, rgb, (size_t)(w * h) * sizeof *rgb);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const int at = y * w + x;
            if (!solid[at] || !dark[at] || !at_edge(solid, x, y)) continue;
            float sum[3] = { 0 };
            int count = 0;
            for (int n = 0; n < 25; n++) {
                const int nx = x + n % 5 - 2, ny = y + n / 5 - 2;
                if (!in(solid, nx, ny) || dark[ny * w + nx]) continue;
                for (int k = 0; k < 3; k++) sum[k] += before[ny * w + nx][k];
                count++;
            }
            if (!count) continue;
            const bool lit = (!in(solid, x, y - 1) || !in(solid, x - 1, y)) && in(solid, x + 1, y) && in(solid, x, y + 1);
            for (int k = 0; k < 3; k++) rgb[at][k] = sum[k] / (float)count * (lit ? lean : lean * .6f) + ramp_ink[k] * .55f;
        }
}

/* The level as one of so many steps. */
static float stepped(float level, int steps) {
    const int i = (int)(level * (float)steps);
    return (float)(i < 0 ? 0 : i >= steps ? steps - 1 : i) / (float)(steps - 1);
}

/* ---- at most 15 colors ---- */

typedef struct { float c[3]; float count; } Spot;

static int widest(const Spot *spot, int count, float *width) {
    int best = 0;
    *width = -1;
    for (int k = 0; k < 3; k++) {
        float low = 99, high = -1;
        for (int i = 0; i < count; i++) {
            if (spot[i].c[k] < low) low = spot[i].c[k];
            if (spot[i].c[k] > high) high = spot[i].c[k];
        }
        if (high - low > *width) *width = high - low, best = k;
    }
    return best;
}

/* Splits the colors in use into 15 groups along their longest sides, then moves each group's
 * middle to where its colors are. */
static void limit_colors(RichPicture *p) {
    static Spot spot[RICH_W * RICH_H];
    int count = 0;
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) {
            const Color c = p->dot[y][x];
            if (!c) continue;
            const float v[3] = { (float)(c >> 10 & 31), (float)(c >> 5 & 31), (float)(c & 31) };
            int i = 0;
            while (i < count && memcmp(spot[i].c, v, sizeof v)) i++;
            if (i == count) memcpy(spot[count].c, v, sizeof v), spot[count++].count = 0;
            spot[i].count++;
        }
    if (count <= COLORS_MOST) return;
    int first[COLORS_MOST + 1] = { 0, count }, groups = 1;
    while (groups < COLORS_MOST) {
        int pick = -1, side = 0;
        float most = -1;
        for (int i = 0; i < groups; i++) {
            float width, total = 0;
            if (first[i + 1] - first[i] < 2) continue;
            const int k = widest(spot + first[i], first[i + 1] - first[i], &width);
            for (int n = first[i]; n < first[i + 1]; n++) total += spot[n].count;
            if (width * sqrtf(total) > most) most = width * sqrtf(total), pick = i, side = k;
        }
        if (pick < 0) break;
        const int from = first[pick], to = first[pick + 1];
        float total = 0, sum = 0;
        for (int i = from + 1; i < to; i++) /* few enough for a simple sort */
            for (int n = i; n > from && spot[n].c[side] < spot[n - 1].c[side]; n--) {
                const Spot swap = spot[n];
                spot[n] = spot[n - 1];
                spot[n - 1] = swap;
            }
        for (int i = from; i < to; i++) total += spot[i].count;
        int cut = from;
        while (cut < to && sum + spot[cut].count < total / 2) sum += spot[cut++].count;
        if (cut <= from) cut = from + 1;
        if (cut >= to) cut = to - 1;
        memmove(first + pick + 2, first + pick + 1, (size_t)(groups - pick) * sizeof *first);
        first[pick + 1] = cut;
        groups++;
    }
    float middle[COLORS_MOST][3], sum[COLORS_MOST][4] = { { 0 } };
    for (int i = 0; i < groups; i++)
        for (int n = first[i]; n < first[i + 1]; n++) {
            for (int k = 0; k < 3; k++) sum[i][k] += spot[n].c[k] * spot[n].count;
            sum[i][3] += spot[n].count;
        }
    enum { ROUNDS = 12 };
    for (int round = 0; round <= ROUNDS; round++) {
        for (int i = 0; i < groups; i++)
            for (int k = 0; k < 3 && sum[i][3] > 0; k++) middle[i][k] = sum[i][k] / sum[i][3];
        if (round == ROUNDS) break;
        memset(sum, 0, sizeof sum);
        for (int n = 0; n < count; n++) {
            int best = 0;
            float least = 1e9f;
            for (int i = 0; i < groups; i++) {
                float d = 0;
                for (int k = 0; k < 3; k++) d += (spot[n].c[k] - middle[i][k]) * (spot[n].c[k] - middle[i][k]);
                if (d < least) least = d, best = i;
            }
            for (int k = 0; k < 3; k++) sum[best][k] += spot[n].c[k] * spot[n].count;
            sum[best][3] += spot[n].count;
        }
    }
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) {
            const Color c = p->dot[y][x];
            if (!c) continue;
            int best = 0;
            float least = 1e9f;
            for (int i = 0; i < groups; i++) {
                float d = 0;
                for (int k = 0; k < 3; k++) {
                    const float off = (float)(c >> (10 - k * 5) & 31) - rintf(middle[i][k]);
                    d += off * off;
                }
                if (d < least) least = d, best = i;
            }
            p->dot[y][x] = (Color)(COLOR_RICH | (int)rintf(middle[best][0]) << 10 | (int)rintf(middle[best][1]) << 5 | (int)rintf(middle[best][2]));
        }
}

static void finish(RichPicture *p) {
    p->w = w;
    p->h = h;
    for (int i = 0; i < w * h; i++) p->dot[i / w][i % w] = solid[i] ? color_rich(rgb[i][0], rgb[i][1], rgb[i][2]) : 0;
    limit_colors(p);
}

/* ---- pictures that are kept ---- */

typedef struct { uint64_t mark; RichPicture picture; } Kept;

static uint64_t mark_bytes(uint64_t mark, const void *data, size_t size) {
    const uint8_t *byte = data;
    for (size_t i = 0; i < size; i++) mark = (mark ^ byte[i]) * 0x100000001B3u;
    return mark;
}

/* The place for a picture with this mark; done if it is there. */
static RichPicture *keep(uint64_t mark, bool *done) {
    enum { KEPT = 256 };
    static Kept kept[KEPT];
    Kept *k = &kept[(size_t)(mark >> 32) % KEPT];
    *done = k->mark == mark;
    k->mark = mark;
    return &k->picture;
}

static uint64_t mark_start(int what, int more) {
    const int start[2] = { what, more };
    return mark_bytes(0xCBF29CE484222325u, start, sizeof start);
}

/* ---- things in NES colors ---- */

static const uint8_t FAMILY[FAMILIES] = { RAMP_RED, RAMP_GOLD, RAMP_SILVER, RAMP_BLUE, RAMP_GREEN, RAMP_TEAL, RAMP_VIOLET };

/* Paints NES colors, whose place among the lights and darks each keeps. Cream joins the
 * ramp of what is beside it. */
static void paint_thing(const uint8_t *dots, RichThing as, float depth) {
    static int8_t family[MOST];
    static float level[MOST];
    static Mask dark, area;
    static int16_t piece[MOST];
    static float light[MOST];
    static bool here[FAMILIES];
    bool loose = false;
    memset(here, 0, sizeof here);
    for (int i = 0; i < w * h; i++) {
        solid[i] = dots[i] != ART_CLEAR;
        const int c = dots[i] & 63;
        dark[i] = solid[i] && c == INK;
        family[i] = -1;
        level[i] = 0;
        if (!solid[i] || dark[i]) continue;
        const Ramp *r = ramp_of(c, &level[i]);
        for (int f = 0; r && f < FAMILIES && c != 0x37; f++)
            if (r == &ramps[FAMILY[f]]) family[i] = (int8_t)f;
        loose |= family[i] < 0;
    }
    for (int round = 0; round < 8 && loose; round++) {
        static int8_t next[MOST];
        memcpy(next, family, (size_t)(w * h));
        loose = false;
        for (int i = 0; i < w * h; i++) {
            if (!solid[i] || dark[i] || family[i] >= 0) continue;
            int count[FAMILIES] = { 0 }, best = 0;
            for (int n = 0; n < 9; n++) {
                const int dx = n % 3 - 1, dy = n / 3 - 1, x = i % w + dx, y = i / w + dy;
                if (n != 4 && in(solid, x, y) && family[y * w + x] >= 0) count[family[y * w + x]] += dx == 0 || dy == 0 ? 2 : 1;
            }
            for (int f = 1; f < FAMILIES; f++) if (count[f] > count[best]) best = f;
            if (count[best]) next[i] = (int8_t)best;
            else loose = true;
        }
        memcpy(family, next, (size_t)(w * h));
    }
    for (int i = 0; i < w * h; i++) {
        if (solid[i] && !dark[i] && family[i] < 0) family[i] = 1;
        for (int k = 0; k < 3; k++) rgb[i][k] = dark[i] ? ramp_ink[k] * .7f : 0;
        if (family[i] >= 0) here[family[i]] = true;
    }
    for (int f = 0; f < FAMILIES; f++) {
        if (!here[f]) continue;
        for (int i = 0; i < w * h; i++) area[i] = family[i] == f;
        int size[256] = { 0 };
        if (depth > 0) {
            static Mask one;
            const int count = pieces(area, false, piece);
            for (int i = 0; i < w * h; i++) if (piece[i] && piece[i] < 256) size[piece[i]]++;
            for (int n = 1; n <= count && n < 256; n++) {
                if (size[n] <= 5) continue;
                for (int i = 0; i < w * h; i++) one[i] = piece[i] == n;
                puff(one, light);
            }
        }
        for (int i = 0; i < w * h; i++) {
            if (!area[i]) continue;
            static const float near[5] = { 1, 2, 3, 2, 1 };
            float sum = 0, share = 0;
            for (int n = 0; n < 25; n++) {
                const int x = i % w + n % 5 - 2, y = i / w + n / 5 - 2;
                if (!in(area, x, y)) continue;
                sum += level[y * w + x] * near[n % 5] * near[n / 5];
                share += near[n % 5] * near[n / 5];
            }
            float l = level[i] * .72f + sum / share * .28f;
            if (depth > 0 && piece[i] < 256 && size[piece[i]] > 5) {
                const float more = depth * (light[i] - .45f);
                if (more > 0 || as != RICH_BADGE || FAMILY[f] != RAMP_RED) l += more;
            }
            ramp_at(&ramps[as == RICH_FLAME ? RAMP_FIRE : FAMILY[f]], stepped(l, 7), rgb[i]);
        }
    }
    outline(dark, .34f);
}

const RichPicture *rich_thing(const uint8_t *dots, int width, int height, int stride, RichThing as) {
    static uint8_t copy[RICH_W * RICH_H];
    for (int i = 0; i < width * height; i++) copy[i] = dots[i / width * stride + i % width];
    bool done;
    RichPicture *p = keep(mark_bytes(mark_start(0x1000 + (int)as, width << 8 | height), copy, (size_t)(width * height)), &done);
    if (done) return p;
    w = width, h = height;
    paint_thing(copy, as, as == RICH_BADGE ? .16f : .34f);
    finish(p);
    return p;
}

/* ---- people ---- */

const RichPicture *rich_prince(const char *letters) {
    enum { W = 16, H = 32 };
    static Mask black, teal, gold, area;
    static float all[MOST], light[MOST];
    static int16_t piece[MOST];
    bool done;
    RichPicture *p = keep(mark_bytes(mark_start(0x2000, 0), letters, W * H), &done);
    if (done) return p;
    w = W, h = H;
    bool red = false;
    for (int i = 0; i < W * H; i++) {
        const char c = letters[i];
        solid[i] = c != '.';
        black[i] = c == 'k';
        teal[i] = c == 'b' || c == 'l';
        gold[i] = solid[i] && !black[i] && !teal[i] && c != 'r';
        red |= c == 'r';
        for (int k = 0; k < 3; k++) rgb[i][k] = black[i] ? ramp_ink[k] * .75f : 0;
    }
    puff(solid, all);
    for (int metal = 0; metal < 2; metal++) { /* the armor, then what is gold, skin or cream */
        const int count = pieces(metal ? gold : teal, false, piece);
        for (int n = 1; n <= count; n++) {
            int size = 0, left = W, right = 0, top = H, bottom = 0, sum_x = 0, sum_y = 0;
            for (int i = 0; i < W * H; i++) {
                area[i] = piece[i] == n;
                if (!area[i]) continue;
                const int x = i % W, y = i / W;
                size++, sum_x += x, sum_y += y;
                if (x < left) left = x;
                if (x > right) right = x;
                if (y < top) top = y;
                if (y > bottom) bottom = y;
            }
            puff(area, light);
            const float mid_x = (float)sum_x / (float)size, mid_y = (float)sum_y / (float)size;
            const float half_x = right - left > 2 ? (float)(right - left) / 2 : 1, half_y = bottom - top > 2 ? (float)(bottom - top) / 2 : 1;
            const int plume = top <= 3, ramp = !metal ? RAMP_TEAL : plume ? RAMP_BONE : size > 5 && mid_y > 4 ? RAMP_SKIN : RAMP_GOLD;
            for (int i = 0; i < W * H; i++) {
                if (!area[i]) continue;
                float l;
                if (metal) {
                    l = letters[i] == 'c' ? .72f : .45f;
                    if (size > 3) l += .22f * (light[i] - .5f);
                    if (plume) l += .1f;
                } else {
                    const float base = letters[i] == 'l' ? .76f : .42f, u = ((float)(i % W) - mid_x) / half_x, v = ((float)(i / W) - mid_y) / half_y;
                    l = .55f * base + .45f * fminf(fmaxf(light[i], 0), 1) + .16f * (all[i] - .5f);
                    if (size > 14) l += .22f * expf(-((u + .4f) * (u + .4f) + (v + .45f) * (v + .45f)) * 5) - .10f * fminf(fmaxf(u + v, 0), 2);
                    else if (size <= 3) l = base;
                    l *= 1.12f;
                }
                ramp_at(&ramps[ramp], stepped(l, 7), rgb[i]);
            }
        }
    }
    if (red) {
        for (int i = 0; i < W * H; i++) area[i] = letters[i] == 'r';
        puff(area, light);
        for (int i = 0; i < W * H; i++) if (area[i]) ramp_at(&ramps[RAMP_RED], stepped(.5f + .25f * (light[i] - .5f), 6), rgb[i]);
    }
    for (int i = 0; i < W * H; i++) { /* lines inside the armor are not quite black */
        const int x = i % W, y = i / W;
        if (!black[i] || at_edge(solid, x, y) || !(in(teal, x, y + 1) || in(teal, x, y - 1)) || !(in(teal, x + 1, y) || in(teal, x - 1, y))) continue;
        for (int k = 0; k < 3; k++) rgb[i][k] = ramps[RAMP_TEAL].color[0][k] * .9f + 4;
    }
    outline(black, .18f);
    finish(p);
    return p;
}

const RichPicture *rich_merchant(const uint8_t *dots) {
    enum { W = 16, H = 32, BLACK = 1, ROBE_DARK, ROBE, BEARD, SKIN_DARK };
    static Mask black, part, area;
    static float all[MOST], light[MOST];
    static int16_t piece[MOST];
    bool done;
    RichPicture *p = keep(mark_bytes(mark_start(0x3000, 0), dots, W * H), &done);
    if (done) return p;
    w = W, h = H;
    for (int i = 0; i < W * H; i++) {
        solid[i] = dots[i] != 0;
        black[i] = dots[i] == BLACK;
        for (int k = 0; k < 3; k++) rgb[i][k] = black[i] ? ramp_ink[k] * .7f : 0;
    }
    puff(solid, all);
    for (int kind = 0; kind < 3; kind++) { /* his robe, his beard, and his skin or gold */
        for (int i = 0; i < W * H; i++) part[i] = dots[i] > BLACK && (dots[i] < BEARD ? 0 : dots[i] == BEARD ? 1 : 2) == kind;
        const int count = pieces(part, false, piece);
        for (int n = 1; n <= count; n++) {
            int size = 0, left = W, right = 0, sum = 0;
            for (int i = 0; i < W * H; i++) {
                area[i] = piece[i] == n;
                if (!area[i]) continue;
                size++, sum += i / W;
                if (i % W < left) left = i % W;
                if (i % W > right) right = i % W;
            }
            puff(area, light);
            const int ramp = kind == 0 ? RAMP_VIOLET : kind == 1 ? RAMP_RED : sum > 14 * size && right - left < 3 ? RAMP_GOLD : RAMP_SKIN;
            for (int i = 0; i < W * H; i++) {
                if (!area[i]) continue;
                float l = dots[i] == ROBE_DARK ? .34f : dots[i] == ROBE ? .60f : dots[i] == BEARD ? .55f : dots[i] == SKIN_DARK ? .46f : .72f;
                if (size > 5) l += .30f * (light[i] - .45f);
                l += .18f * (all[i] - .5f);
                if (kind == 0 && size > 12) l += (float)paint_folds(i % W, i / W, W) * .35f;
                ramp_at(&ramps[ramp], stepped(l, 7), rgb[i]);
            }
        }
    }
    outline(black, .34f);
    finish(p);
    return p;
}

/* ---- creatures ---- */

static bool only(const uint8_t *colors, int count, const char *of, int of_count) {
    for (int i = 0; i < count; i++) if (!memchr(of, colors[i], (size_t)of_count)) return false;
    return true;
}
#define ONLY(of) only(worn, worn_count, of, (int)sizeof of - 1)

/* The ramp for an area that has these NES colors, from its first. */
static Ramp creature_ramp(int kind, int color, const uint8_t *worn, int worn_count, const uint8_t main[3], bool changed) {
    enum { MAIN, WHITE, TAN }; /* what the original's color is for */
    const int role = (color - 1) % 4, own = changed ? -1 : kind;
    Ramp r;
    if (worn[0] == INK && ONLY("\x0F\x0C\x1C")) return ramps[RAMP_BLACK];
    if (worn[0] == INK && memchr(worn, 0x0C, (size_t)worn_count)) return ramp_mix(&ramps[RAMP_BLACK], .6f, &ramps[RAMP_VIOLET], .4f, 0, 0, 0, &r), r;
    if (own == 0x37 && role == TAN) return ramps[RAMP_RED];
    if ((own == 0x1D || own == 0x1E || own == 0x25) && role == TAN) return ramps[RAMP_FIRE];
    if (ONLY("\x27\x37")) return ramps[own == 0x49 ? RAMP_SKIN : RAMP_WHITE];
    if (ONLY("\x30\x31")) return ramps[RAMP_FROST];
    if (ONLY("\x16\x27\x37")) return ramps[role == TAN && kind != 0x31 && color < 12 ? RAMP_TAN : RAMP_FIRE];
    if (worn[0] == 0x17 || worn[0] == 0x07 || (worn[0] == INK && memchr(worn, 0x17, (size_t)worn_count))) return ramps[RAMP_TAN];
    if (worn[0] == INK && memchr(worn, 0x03, (size_t)worn_count)) return ramps[RAMP_VIOLET];
    switch (own) {
    case 0x44: case 0x33: return ramps[RAMP_ICE];
    case 0x37: return ramps[RAMP_SLIME];
    case 0x31: return ramps[RAMP_BLAZE];
    case 0x38: case 0x54: return ramps[RAMP_HIDE];
    case 0x2D: return ramps[RAMP_BRASS];
    case 0x35: return ramps[RAMP_ASH];
    default: ramp_from_nes(main, main[1] == 0x12 ? 1 : .88f, &r); return r;
    }
}

/* The power that makes an area as bright on average as the 8-bit graphics have it. */
static float fit_brightness(const Ramp *ramp, const float *level, const bool *area, float want) {
    enum { BINS = 128, ROUNDS = 14 };
    int bin[BINS] = { 0 }, count = 0;
    for (int i = 0; i < w * h; i++) if (area[i]) bin[(int)(level[i] * (BINS - 1) + .5f)]++, count++;
    float low = .45f, high = 5;
    for (int round = 0; round < ROUNDS; round++) {
        const float power = (low + high) / 2;
        float sum = 0, c[3];
        for (int i = 0; i < BINS; i++) {
            if (!bin[i]) continue;
            ramp_at(ramp, powf((float)i / (BINS - 1), power), c);
            sum += brightness(c) * (float)bin[i];
        }
        if (sum / (float)count > want) low = power;
        else high = power;
    }
    return (low + high) / 2;
}

/* No single dots that differ from all beside them. */
static void tidy(const bool *area, float *level) {
    static float before[MOST];
    for (int round = 0; round < 2; round++) {
        memcpy(before, level, (size_t)(w * h) * sizeof *level);
        for (int i = 0; i < w * h; i++) {
            if (!area[i]) continue;
            int count = 0;
            bool alone = true;
            float sum = 0;
            for (int n = 0; n < 4; n++) {
                const int x = i % w + BESIDE[n][0], y = i / w + BESIDE[n][1];
                if (!in(area, x, y)) continue;
                count++;
                sum += before[y * w + x];
                alone = alone && before[y * w + x] != before[i];
            }
            if (alone && count > 2) level[i] = sum / (float)count;
        }
    }
}

static void paint_creature(int kind, const Picture *from, const Picture *painted, const uint8_t layers[3][3], bool dyed, bool changed) {
    enum { AREAS = 16, DARK_AREA = 9 };
    static Light all, own;
    static Mask area, dark;
    static float level[MOST];
    static int16_t piece[MOST];
    static int size[MOST + 1];
    bool used[AREAS] = { false };
    memset(dark, 0, (size_t)(w * h));
    for (int i = 0; i < w * h; i++) {
        const int c = from->dot[i / w][i % w];
        solid[i] = c != 0;
        used[c] = true;
        memset(rgb[i], 0, sizeof rgb[i]);
    }
    paint_light(from, 0, all);
    for (int color = 1; color < AREAS; color++) {
        if (!used[color]) continue;
        PaintArea a = enemy_area(kind, color);
        float lift = (float)a.light, want = 0;
        const float whole = (float)a.whole;
        uint8_t worn[8];
        int worn_count = 0, in_layer[3] = { 0 }, main = -1, total = 0;
        for (const char *c = a.colors; *c; c++) {
            const uint8_t nes = layers[(*c - '1') / 3][(*c - '1') % 3];
            in_layer[(*c - '1') / 3]++;
            if (!memchr(worn, nes, (size_t)worn_count) && worn_count < 8) worn[worn_count++] = nes;
        }
        for (const char *c = a.colors; *c; c++) if (main < 0 || in_layer[(*c - '1') / 3] > in_layer[main]) main = (*c - '1') / 3;
        Ramp ramp;
        if (dyed && color == DARK_AREA) ramp_from_nes(layers[0], .86f, &ramp), lift -= .04f;
        else ramp = creature_ramp(kind, color, worn, worn_count, layers[main], changed);
        const bool black = memcmp(&ramp, &ramps[RAMP_BLACK], sizeof ramp) == 0, white = memcmp(&ramp, &ramps[RAMP_WHITE], sizeof ramp) == 0;
        if (black) lift += .06f;
        if (white) lift += .02f;

        paint_light(from, color, own);
        for (int i = 0; i < w * h; i++) {
            const int x = i % w, y = i / w;
            area[i] = from->dot[y][x] == color;
            if (!area[i]) continue;
            total++;
            float l = whole * (float)all[y][x] + (1 - whole) * (float)own[y][x] + lift * .75f + (float)paint_texture(a.texture, x, y, w) * .8f;
            const bool over = (in(solid, x, y - 1) && from->dot[y - 1][x] != color) || (in(solid, x - 1, y) && from->dot[y][x - 1] != color);
            const bool under = (in(solid, x, y + 1) && from->dot[y + 1][x] != color) || (in(solid, x + 1, y) && from->dot[y][x + 1] != color);
            level[i] = l - (over ? .11f : 0) + (under ? .07f : 0);
            const int code = painted->dot[y][x] - 1;
            float now[3];
            ramp_tone(layers[code / 3][code % 3], 1, now);
            want += brightness(now);
        }
        pieces(area, true, piece);
        memset(size, 0, (size_t)(w * h + 1) * sizeof *size);
        for (int i = 0; i < w * h; i++) size[piece[i]]++;
        for (int i = 0; i < w * h; i++) {
            if (!area[i]) continue;
            if (size[piece[i]] <= 5) level[i] = black ? .12f : .8f;
            else if (white && level[i] < .3f) level[i] = .3f;
            level[i] = fminf(fmaxf(level[i] * 1.08f, .01f), .995f);
        }
        want = fmaxf(want / (float)total * 1.04f + 4, 30);
        const float power = fit_brightness(&ramp, level, area, want), steps = total > 60 ? 6 : 4;
        for (int i = 0; i < w * h; i++) if (area[i]) level[i] = rintf(powf(level[i], power) * steps) / steps;
        tidy(area, level);
        for (int i = 0; i < w * h; i++) {
            if (!area[i]) continue;
            ramp_at(&ramp, level[i], rgb[i]);
            if (black && level[i] < .2f) dark[i] = true;
        }
    }
    for (int i = 0; i < w * h; i++) { /* light thrown back along the lower right */
        const int x = i % w, y = i / w;
        if (!solid[i] || (in(solid, x + 1, y) && in(solid, x, y + 1)) || !in(solid, x - 1, y) || !in(solid, x, y - 1)) continue;
        static const float back[3] = { 40, 44, 92 };
        for (int k = 0; k < 3; k++) rgb[i][k] = rgb[i][k] * .62f + back[k] * .38f;
    }
    outline(dark, .34f);
}

const RichPicture *rich_creature(int kind, const Picture *from, const Picture *painted, const uint8_t layers[3][3], bool dyed, bool changed) {
    bool done;
    uint64_t mark = mark_start(0x4000 + kind, dyed | changed << 1 | from->w << 8 | from->h << 16);
    mark = mark_bytes(mark, layers, 9);
    for (int y = 0; y < from->h; y++) mark = mark_bytes(mark, from->dot[y], (size_t)from->w);
    RichPicture *p = keep(mark, &done);
    if (done) return p;
    w = from->w, h = from->h;
    paint_creature(kind, from, painted, layers, dyed, changed);
    finish(p);
    return p;
}

/* ---- on the screen ---- */

Color rich_blink(Color c, int blink) {
    static const uint8_t toward[4][3] = { { 0 }, { 31, 31, 31 }, { 31, 6, 4 }, { 4, 4, 14 } };
    const uint8_t *to = toward[blink & 3];
    if (!(blink & 3) || !(c & COLOR_RICH)) return c;
    return (Color)(COLOR_RICH | ((c >> 10 & 31) + to[0]) / 2 << 10 | ((c >> 5 & 31) + to[1]) / 2 << 5 | ((c & 31) + to[2]) / 2);
}

void rich_draw(const RichPicture *p, int blink, int left, int top, Color out[VIEW_H][VIEW_W]) {
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) {
            const int px = left + x, py = top + y;
            if (p->dot[y][x] && px >= 0 && px < VIEW_W && py >= 0 && py < VIEW_H) out[py][px] = rich_blink(p->dot[y][x], blink);
        }
}

void rich_shadow(int x, int y, Color out[VIEW_H][VIEW_W]) {
    static const uint8_t half[5] = { 3, 6, 7, 6, 3 };
    for (int row = 0; row < 5; row++)
        for (int i = -half[row]; i <= half[row]; i++) {
            const int px = x + i, py = y + row - 2;
            if (px < 0 || px >= VIEW_W || py < 0 || py >= VIEW_H || !(out[py][px] & COLOR_RICH)) continue;
            const Color c = out[py][px];
            out[py][px] = (Color)(COLOR_RICH | (c >> 10 & 31) * 9 / 16 << 10 | (c >> 5 & 31) * 9 / 16 << 5 | (c & 31) * 9 / 16);
        }
}

void rich_window(Color *dots, int width, int height, int stride) {
    enum { KEPT = 2 }; /* the status bar and the small map */
    static struct { int w, h; uint8_t from[MOST]; Color to[MOST]; } kept[KEPT];
    static uint8_t now[MOST];
    const int place = width != VIEW_W;
    for (int i = 0; i < width * height; i++) now[i] = (uint8_t)dots[i / width * stride + i % width];
    if (kept[place].w != width || kept[place].h != height || memcmp(kept[place].from, now, (size_t)(width * height))) {
        w = kept[place].w = width, h = kept[place].h = height;
        memcpy(kept[place].from, now, (size_t)(width * height));
        paint_thing(now, RICH_THING, 0);
        for (int y = 0; y < height; y++) {
            int first = width, last = -1; /* the panel is what lies between the frame's sides */
            for (int x = 0; x < width; x++) if (now[y * width + x] != INK) last = x, first = first < width ? first : x;
            for (int x = 0; x < width; x++) {
                static const float panel[3] = { 18, 20, 56 };
                const int i = y * width + x;
                const bool black = now[i] == INK, inside = x >= first && x < last;
                const float shine = black ? inside ? 1.25f - .9f * (float)y / (float)height : 0 : 1.12f - .24f * (float)(y % 8) / 7;
                const float *c = black ? panel : rgb[i];
                kept[place].to[i] = color_rich(c[0] * shine, c[1] * shine, c[2] * shine);
            }
        }
    }
    for (int i = 0; i < width * height; i++) dots[i / width * stride + i % width] = kept[place].to[i];
}

void rich_rest(Color *dots, int count) {
    for (int i = 0; i < count; i++) dots[i] = color_enriched(dots[i]);
}
