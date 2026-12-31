/* The large pictures of rich_page.h. The title's and the world map's follow the shapes of
 * tools/art/title.py and tools/art/worldmap.py, which draw them for the 8-bit graphics. */
#include "rich_page.h"

#include "ramps.h"
#include "rich_art.h"
#include "rich_room.h"
#include "worldmap_art.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static float limit(float v, float low, float high) { return v < low ? low : v > high ? high : v; }
static float mix(float a, float b, float t) { return a + (b - a) * t; }

static float chance(int x, int y) {
    uint32_t n = (uint32_t)(y * 7919 + x) + 0x51EDu;
    n = (n ^ n >> 15) * 0x2C1B3C6Du;
    n = (n ^ n >> 12) * 0x297A2D39u;
    return (float)((n ^ n >> 15) & 0xFFFF) / 65535;
}

/* Chance without edges: smooth between whole numbers, in three sizes. */
static float cloudy(float x, float y) {
    float sum = 0, share = .57f;
    for (int i = 0; i < 3; i++, x *= 2, y *= 2, share /= 2) {
        const int ix = (int)floorf(x), iy = (int)floorf(y);
        float fx = x - (float)ix, fy = y - (float)iy;
        fx *= fx * (3 - 2 * fx), fy *= fy * (3 - 2 * fy);
        sum += share * mix(mix(chance(ix, iy), chance(ix + 1, iy), fx), mix(chance(ix, iy + 1), chance(ix + 1, iy + 1), fx), fy);
    }
    return sum;
}

typedef float Rgb[3];
/* Its first column is at -left, for what goes on beside an NES's picture. */
typedef struct { int w, h, left; Rgb *dot; } Canvas;

static void put(Canvas *a, int x, int y, const Rgb c) {
    x += a->left;
    if (x >= 0 && y >= 0 && x < a->w && y < a->h) memcpy(a->dot[y * a->w + x], c, sizeof(Rgb));
}

static void put_ramp(Canvas *a, int x, int y, int ramp, float level) {
    Rgb c;
    ramp_at(&ramps[ramp], limit(level, 0, 1), c);
    put(a, x, y, c);
}

static Color dithered(const Rgb c, int x, int y) {
    static const int8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    const float by = ((float)bayer[y & 3][x & 3] - 7.5f) * .5f;
    return color_rich(c[0] + by, c[1] + by, c[2] + by);
}

/* ---- the sky ---- */

typedef struct { float x, y, r; } Moon;

/* From night above to the last light over the ground, with thin clouds that the moon lights. */
static void paint_sky(Canvas *a, int ground, const Moon *moon) {
    static const Rgb band[5] = { { 6, 8, 30 }, { 14, 18, 60 }, { 38, 32, 96 }, { 84, 52, 122 }, { 140, 82, 124 } };
    for (int y = 0; y < ground; y++)
        for (int x = -a->left; x < a->w - a->left; x++) {
            const float at = (float)y / (float)ground * 4, d = hypotf((float)x + .5f - moon->x, (float)y + .5f - moon->y) - moon->r;
            const int i = at >= 3 ? 3 : (int)at;
            const float halo = expf(-limit(d, 0, 999) / (moon->r * .9f)), cloud = limit((cloudy((float)x * .018f, (float)y * .075f) - .5f) * 4, 0, 1) * limit((float)y / 40, 0, 1);
            Rgb c;
            for (int k = 0; k < 3; k++) {
                static const Rgb glow = { 118, 92, 74 }, veil = { 30, 24, 44 };
                c[k] = mix(band[i][k], band[i + 1][k], at - (float)i) + glow[k] * halo + veil[k] * cloud * (.6f + 1.6f * halo);
            }
            const float star = chance(x, y);
            if (star > .9962f && d > 6 && cloud < .3f) for (int k = 0; k < 3; k++) c[k] += (60 + 130 * (star - .9962f) / .0038f) * (1 - (float)y / (float)ground);
            put(a, x, y, c);
        }
}

static void paint_moon(Canvas *a, const Moon *m) {
    static const float crater[][3] = { { -.59f, -.31f, .19f }, { .56f, -.44f, .16f }, { -.69f, .25f, .13f }, { .66f, .19f, .16f }, { -.47f, -.72f, .09f }, { .1f, -.62f, .1f }, { .28f, .6f, .13f }, { -.2f, .5f, .08f } };
    for (int y = (int)(m->y - m->r); y <= (int)(m->y + m->r); y++)
        for (int x = (int)(m->x - m->r); x <= (int)(m->x + m->r); x++) {
            const float u = ((float)x + .5f - m->x) / m->r, v = ((float)y + .5f - m->y) / m->r, d = u * u + v * v;
            if (d >= 1) continue;
            float level = .60f + .34f * (sqrtf(1 - d) - .3f) - .13f * (u + v) - .24f * limit((cloudy(u * 2.6f + 9, v * 2.6f + 4) - .46f) * 3, 0, 1);
            for (size_t i = 0; i < sizeof crater / sizeof *crater; i++) {
                const float cu = u - crater[i][0], cv = (v - crater[i][1]) * 1.2f, cd = hypotf(cu, cv) / crater[i][2];
                if (cd < 1) level -= .13f - .12f * (cu + cv) / crater[i][2];
                else if (cd < 1.3f) level += .07f * (cu + cv) / crater[i][2];
            }
            put_ramp(a, x, y, RAMP_GOLD, limit(level, .45f, .97f));
        }
}

/* ---- the towers ---- */

typedef struct { int x, eave, foot, half, roof_w, roof_h; float light; /* 1 from the right, -1 from the left */ float far; } Tower;

/* How a round wall catches the light: 0 to 1 from its dark side, with a little thrown back. */
static float round_light(float u) { return u < .12f ? .16f : .05f + .80f * powf(u, 1.25f) - (u > .93f ? .10f : 0); }

/* Farther things take on the color of the air. */
static void put_far(Canvas *a, int x, int y, int ramp, float level, float far) {
    static const Rgb air = { 66, 50, 116 };
    Rgb c;
    ramp_at(&ramps[ramp], limit(level, 0, 1), c);
    for (int k = 0; k < 3; k++) c[k] = mix(c[k], air[k], far);
    put(a, x, y, c);
}

static float side_of(const Tower *t, int x, int half) {
    const float u = ((float)(x + half) + .5f) / (float)(2 * half);
    return t->light > 0 ? u : 1 - u;
}

static void paint_bell(Canvas *a, int x, int y) {
    static const char bell[6][7] = { "..67..", ".5785.", ".4783.", ".4773.", "457742", "..23.." };
    for (int j = 0; j < 6; j++)
        for (int i = 0; i < 6; i++) if (bell[j][i] != '.') put_ramp(a, x + i, y + j, RAMP_GOLD, (float)(bell[j][i] - '0') / 8.5f);
}

static void paint_tower(Canvas *a, const Tower *t) {
    const int cx = t->x, eave = t->eave;
    for (int y = 0; y < t->roof_h; y++) { /* tiles, each row over the one below */
        int half = (int)((float)t->roof_w * powf((float)(y + 1) / (float)t->roof_h, 1.2f) + .5f);
        if (half < 1) half = 1;
        for (int x = -half; x < half; x++) {
            const int row = y % 4, joint = (x + 64 + y / 4 % 2 * 2) % 4;
            float level = .10f + round_light(side_of(t, x, half)) * .82f + (row == 0 ? .07f : row == 3 ? -.13f : 0) - (joint == 0 && row > 0 ? .07f : 0);
            level += (chance(cx + (x + 64 + y / 4 % 2 * 2) / 4, eave + y / 4) - .5f) * .10f;
            put_far(a, cx + x, eave - t->roof_h + y, RAMP_RED, level, t->far);
        }
    }
    for (int y = 0; y < 8; y++) /* the finial */
        for (int x = -1; x < 1; x++) put_far(a, cx + x, eave - t->roof_h - 7 + y, RAMP_GOLD, (x == 0) == (t->light > 0) ? .8f : .42f, t->far);
    for (int x = -2; x < 2; x++) put_far(a, cx + x, eave - t->roof_h - 4, RAMP_GOLD, .7f, t->far);
    const int bell_room = 14, ledge = t->half + 2;
    for (int part = 0; part < 2; part++) /* the eave, and the ledge under the bell */
        for (int y = 0; y < 3; y++)
            for (int x = -ledge + y; x < ledge - y; x++)
                put_far(a, cx + x, eave + part * bell_room + y, RAMP_STONE, .08f + round_light(side_of(t, x, ledge)) * (y == 0 ? 1 : y == 1 ? .66f : .34f), t->far);
    for (int y = 3; y < bell_room; y++)
        for (int x = -t->half; x < t->half; x++) put_far(a, cx + x, eave + y, RAMP_TAN, .06f + round_light(side_of(t, x, t->half)) * .62f, t->far);
    for (int y = 3; y < bell_room; y++) { /* a lamp burns behind the bell */
        const int half = y > 5 ? 5 : y;
        for (int x = -half; x < half; x++) {
            const float d = hypotf((float)x + .5f, (float)y - 9) / 7;
            put_ramp(a, cx + x, eave + y, RAMP_FIRE, .62f - .52f * d);
        }
    }
    paint_bell(a, cx - 3, eave + 6);
    for (int y = eave + bell_room + 3; y < t->foot; y++) {
        const int course = (y - eave) / 4, row = (y - eave) % 4;
        for (int x = -t->half; x < t->half; x++) {
            const int at = x + 64 + course % 2 * 4, joint = at % 8;
            float level = .06f + round_light(side_of(t, x, t->half)) * .78f + (chance(cx * 9 + at / 8, course) - .5f) * .12f;
            if (row == 3 || joint == 0) level *= .55f;
            else if (row == 0 || joint == 1) level += .06f;
            level *= 1 - .3f * limit((float)(y - eave - 17) / 60, 0, 1);
            if (y < eave + bell_room + 6) level *= .7f; /* under the ledge */
            put_far(a, cx + x, y, RAMP_STONE, level, t->far);
        }
    }
}

static void paint_arch(Canvas *a, int cx, int top, int half, int bottom) {
    for (int y = top; y < bottom; y++) {
        const int in = y == top ? half - 2 : y == top + 1 ? half - 1 : half;
        for (int x = -in - 1; x < in + 1; x++) {
            if (x < -in || x >= in) put_ramp(a, cx + x, y, RAMP_STONE, x < 0 ? .72f : .5f);
            else put_ramp(a, cx + x, y, RAMP_FIRE, .12f + .22f * (float)(y - top) / (float)(bottom - top));
        }
    }
}

/* ---- the title ---- */

enum { SHORE = 184, FRAMES = 4 };
static const Moon title_moon = { 128, 137, 32 };

static int crag_top(int x) {
    static const float at[9] = { 0, 20, 38, 58, 72, 90, 104, 122, 128 }, high[9] = { 168, 168, 168, 168, 172, 173, 177, 178, 179 };
    const float u = fabsf((float)x - 127.5f);
    int i = 0;
    while (i < 7 && at[i + 1] < u) i++;
    return (int)(mix(high[i], high[i + 1], limit((u - at[i]) / (at[i + 1] - at[i]), 0, 1)) + (x / 5 % 3 == 0 && u > 40 ? 1 : 0));
}

static void paint_hills(Canvas *a) {
    static const struct { float base, high, wide, seed, far; } range[2] = { { 158, 26, .021f, 3, .62f }, { 167, 20, .034f, 40, .38f } };
    for (int n = 0; n < 2; n++)
        for (int x = -a->left; x < a->w - a->left; x++) {
            const float here = cloudy((float)x * range[n].wide + range[n].seed, range[n].seed), next = cloudy((float)(x + 2) * range[n].wide + range[n].seed, range[n].seed);
            const float top = range[n].base - (here - .45f) * range[n].high * 2.4f, slope = (next - here) * 14;
            for (int y = (int)top; y < SHORE; y++) {
                const float toward = x < 128 ? -slope : slope;
                put_far(a, x, y, RAMP_BLACK, .22f + .10f * toward + (y == (int)top ? .16f : 0) + .05f * cloudy((float)x * .3f, (float)y * .3f), range[n].far);
            }
        }
}

/* Ribs that run down and outward. */
static void paint_crag(Canvas *a) {
    for (int x = -a->left; x < a->w - a->left; x++) {
        const float o = (float)x - 127.5f;
        const int top = crag_top(x);
        for (int y = top; y < SHORE; y++) {
            const float v = (float)(y - top), u = fabsf(o) - v * .55f + 3 * sinf(v * .35f + fabsf(o) * .05f) + 150;
            const float rib = fmodf(u, 15) / 15, crack = fmodf(u + v * 1.5f, 7) / 7;
            float level = rib < .3f ? .62f - .5f * rib : rib < .62f ? .36f - .25f * (rib - .3f) - (crack > .7f ? .14f : 0) : .16f + (rib > .9f ? .12f : 0);
            level += (cloudy((float)x * .35f, (float)y * .35f) - .5f) * .22f;
            if (v < 2) level = v < 1 ? .74f : .55f;
            level *= 1 - .32f * v / 16;
            put_ramp(a, x, y, RAMP_STONE, limit(level, .05f, 1));
        }
    }
}

static void paint_wall(Canvas *a) {
    static const uint8_t tower_x[6] = { 16, 48, 80, 176, 208, 240 };
    for (int x = 14; x < 242; x++) {
        bool hidden = abs(x - 128) < 12;
        for (int i = 0; i < 6; i++) hidden |= abs(x - tower_x[i]) < 8;
        if (hidden) continue;
        const int top = crag_top(x) - 8 + (x % 6 < 3 ? 0 : 2), bottom = crag_top(x) + 2;
        for (int y = top; y < bottom; y++) {
            const bool joint = y % 3 == 0 || (x + y / 3 % 2 * 3) % 6 == 0;
            put_ramp(a, x, y, RAMP_STONE, y == top ? .72f : (joint ? .22f : .42f) + (chance(x / 6, y / 3) - .5f) * .1f);
        }
    }
}

/* The middle tower, dark before the moon, with a golden edge on both sides. */
static void paint_keep(Canvas *a) {
    enum { X = 128, EAVE = 128, ROOF = 28, GATE = 160, GATE_TOP = 164, GATE_END = 180 };
    for (int y = 0; y < ROOF; y++) {
        int half = (int)(14 * powf((float)(y + 1) / ROOF, 1.25f) + .5f);
        if (half < 1) half = 1;
        for (int x = -half; x < half; x++) {
            const int edge = x < 0 ? x + half : half - 1 - x;
            if (edge == 0 && y > 2) put_ramp(a, X + x, EAVE - ROOF + y, RAMP_GOLD, .52f);
            else put_ramp(a, X + x, EAVE - ROOF + y, RAMP_VIOLET, (edge == 1 ? .30f : .12f) + (y % 4 == 3 ? -.06f : .03f) + ((x + 64 + y / 4 % 2 * 2) % 4 == 0 ? -.03f : 0));
        }
    }
    for (int y = EAVE - ROOF - 6; y < EAVE - ROOF + 1; y++) for (int x = -1; x < 1; x++) put_ramp(a, X + x, y, RAMP_VIOLET, .14f);
    for (int y = EAVE; y < GATE; y++) {
        const int half = y < EAVE + 2 ? 14 : 10, course = y / 4;
        for (int x = -half; x < half; x++) {
            const int edge = x < 0 ? x + half : half - 1 - x;
            const bool joint = y % 4 == 3 || (x + 64 + course % 2 * 4) % 8 == 0;
            if (y == EAVE || edge == 0) put_ramp(a, X + x, y, RAMP_GOLD, .46f);
            else put_ramp(a, X + x, y, RAMP_STONE, (joint ? .07f : .15f) + (edge < 3 ? .10f : 0) + .04f * chance(x / 8, course));
        }
    }
    for (int y = EAVE + 3; y < EAVE + 16; y++) {
        const int half = 1 + (y - EAVE - 3) * 2 < 6 ? 1 + (y - EAVE - 3) * 2 : 6;
        for (int x = -half; x < half; x++) put_ramp(a, X + x, y, RAMP_GOLD, .92f - .05f * hypotf((float)x, (float)(y - EAVE - 8)));
    }
    static const char bell[8][9] = { "...11...", "..1121..", "..1121..", "..1121..", "..1121..", ".111221.", "11112211", "...11..." };
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) if (bell[j][i] != '.') put_ramp(a, X - 4 + i, EAVE + 6 + j, RAMP_VIOLET, bell[j][i] == '2' ? .3f : .08f);
    for (int y = GATE; y < crag_top(X) + 12 && y < SHORE; y++) {
        const int half = y < GATE + 2 ? 13 : 11, course = y / 4;
        for (int x = -half; x < half; x++) {
            const float u = fabsf((float)x + .5f) / (float)half;
            const bool joint = y % 4 == 3 || (x + 64 + course % 2 * 4) % 8 == 0;
            put_ramp(a, X + x, y, RAMP_STONE, y == GATE ? .75f : (.14f + .42f * u) * (joint ? .6f : 1));
        }
    }
    for (int y = GATE_TOP; y < GATE_END; y++) { /* light falls through the bars */
        const int half = 2 + (y - GATE_TOP) * 2 < 6 ? 2 + (y - GATE_TOP) * 2 : 6;
        for (int x = -half - 2; x < half + 2; x++) {
            const bool frame = x < -half || x >= half, bar = x % 3 == 0 || (y - GATE_TOP) % 4 == 3;
            if (frame) put_ramp(a, X + x, y, RAMP_STONE, y % 4 == 3 ? .4f : .66f);
            else if (bar) put_ramp(a, X + x, y, RAMP_IRON, .2f);
            else put_ramp(a, X + x, y, RAMP_FIRE, .74f - .035f * hypotf((float)x, (float)(y - GATE_TOP - 9)));
        }
    }
}

/* The lake shows the picture upside down, and the moon as a path of light. The four pictures
 * run into each other. */
static void paint_lake(Canvas *a, const Canvas *shore, int frame) {
    enum { FADE = 62 };
    const float turn = (float)frame * 1.5707963f;
    for (int y = SHORE; y < a->h; y++) {
        const float k = (float)(y - SHORE), amp = 1 + k * .09f;
        const int from = SHORE - 1 - (int)(k * 2.2f);
        const float deep = powf(1 - limit(k / FADE, 0, .93f), 1.1f);
        for (int x = -a->left; x < a->w - a->left; x++) {
            const float wave = sinf(k * 1.1f + turn + sinf((float)x * .05f)), crest = sinf(k * 2.1f + turn + 3 * cloudy((float)x * .06f, k * .5f));
            const int sx = (x + a->left + (int)lrintf(amp * wave) + a->w) % a->w;
            const float *mirrored = shore->dot[(from < 60 ? 60 : from) * a->w + sx];
            static const Rgb through = { .50f, .56f, .74f }, water = { 6, 14, 48 };
            Rgb c;
            for (int i = 0; i < 3; i++) c[i] = (mirrored[i] * through[i] + water[i]) * (1 + .16f * crest);
            const float wide = (7 + k * .62f) * (.72f + .28f * sinf(k * 2.3f + turn)), off = fabsf((float)x + .5f - 128 + 3 * sinf(k * 1.7f + turn));
            if (off < wide && (int)k % 3 != 2) {
                static const Rgb gleam = { 255, 214, 128 };
                const float share = limit((1 - off / wide) * 1.9f, 0, .92f);
                for (int i = 0; i < 3; i++) c[i] = mix(c[i], gleam[i], share);
            } else if (crest > .93f) {
                for (int i = 0; i < 3; i++) c[i] += 20;
            }
            for (int i = 0; i < 3; i++) c[i] *= deep;
            put(a, x, y, c);
        }
    }
    for (int x = -a->left; x < a->w - a->left; x++) put_ramp(a, x, SHORE, RAMP_STONE, .06f);
}

/* The near shore, where he stands. */
static void paint_bank(Canvas *a) {
    for (int x = -a->left; x < 128; x++) {
        const float out = x > 58 ? (float)(x - 58) : 0, end = x > 78 ? (float)(x - 78) : 0;
        const int top = (int)(203 + powf(out, 1.5f) * .045f + end * end * .03f + (float)((x + a->left) % 7 == 0) + 1.2f * sinf((float)x * .5f));
        for (int y = top; y < a->h; y++) {
            const float v = (float)(y - top);
            float level = v < 1 ? .5f : v < 3 ? .36f : .26f + (cloudy((float)x * .3f, (float)y * .4f) - .5f) * .3f;
            level *= 1 - limit(v / 34, 0, .85f);
            put_ramp(a, x, y, v < 3 ? RAMP_MOSS : RAMP_ROCK, level);
        }
    }
}

/* As wide as any screen is, painted once. */
static Color title_kept[FRAMES][VIEW_H][WIDE_MOST];
enum { WATER_CLOCK = 11, TITLE_LEFT = (WIDE_MOST - VIEW_W) / 2 };

static void paint_title(void) {
    enum { TOWERS = 6, CHOICES_TOP = 200 };
    static const uint8_t place[TOWERS][2] = { { 48, 136 }, { 208, 136 }, { 16, 152 }, { 240, 152 }, { 80, 144 }, { 176, 144 } };
    static Rgb scene[VIEW_H * WIDE_MOST], whole[VIEW_H * WIDE_MOST];
    static bool made;
    if (made) return;
    made = true;
    Canvas a = { WIDE_MOST, VIEW_H, TITLE_LEFT, scene }, b = { WIDE_MOST, VIEW_H, TITLE_LEFT, whole };
    paint_sky(&a, SHORE, &title_moon);
    paint_moon(&a, &title_moon);
    paint_hills(&a);
    paint_crag(&a);
    for (int i = 0; i < TOWERS; i++) {
        const int x = place[i][0];
        const Tower t = { x, place[i][1], crag_top(x) + 5, 8, 10, 24, x < 128 ? 1.f : -1.f, i < 2 ? .10f : 0 };
        paint_tower(&a, &t);
    }
    paint_wall(&a);
    paint_keep(&a);
    for (int frame = 0; frame < FRAMES; frame++) {
        memcpy(whole, scene, sizeof whole);
        paint_lake(&b, &a, frame);
        paint_bank(&b);
        for (int y = 0; y < VIEW_H; y++) {
            const float shade = 1 - .68f * limit((float)(y - CHOICES_TOP) / 12, 0, 1); /* what he can choose is written there */
            for (int x = 0; x < WIDE_MOST; x++) {
                float *c = whole[y * WIDE_MOST + x];
                for (int k = 0; k < 3; k++) c[k] *= shade;
                title_kept[frame][y][x] = dithered(c, x, y);
            }
        }
    }
}

void rich_title(unsigned clock, Color out[VIEW_H][VIEW_W]) {
    paint_title();
    for (int y = 0; y < VIEW_H; y++) memcpy(out[y], title_kept[clock / WATER_CLOCK % FRAMES][y] + TITLE_LEFT, sizeof out[y]);
}

void rich_title_beside(unsigned clock, int up, WidePicture *picture) {
    const int side = (picture->w - VIEW_W) / 2;
    paint_title();
    for (int y = 0; y < VIEW_H - up; y++) {
        const Color *from = title_kept[clock / WATER_CLOCK % FRAMES][y + up] + TITLE_LEFT - side;
        memcpy(picture->dot[y], from, (size_t)side * sizeof *from);
        memcpy(picture->dot[y] + side + VIEW_W, from + side + VIEW_W, (size_t)side * sizeof *from);
    }
}

void rich_logo(const uint8_t logo[VIEW_H][VIEW_W], Color out[VIEW_H][VIEW_W]) {
    enum { CLEAR = 3, FACE = 1, RIM = 2 };
    int top = VIEW_H, bottom = 0;
    for (int y = 0; y < VIEW_H; y++) for (int x = 0; x < VIEW_W; x++) if (logo[y][x]) top = y < top ? y : top, bottom = y;
    for (int y = CLEAR; y < VIEW_H - CLEAR; y++)
        for (int x = CLEAR; x < VIEW_W - CLEAR; x++) {
            const int c = logo[y][x];
            Rgb rgb;
            if (!c) { /* a dark edge that fades away, longer below as a shadow */
                float near = 0;
                for (int dy = -CLEAR; dy <= 2; dy++)
                    for (int dx = -CLEAR; dx <= 2; dx++) {
                        const float share = 1.2f - .28f * hypotf((float)dx + .4f, (float)dy + .4f);
                        if (logo[y + dy][x + dx] && share > near) near = share;
                    }
                if (near <= 0) continue;
                const Color under = out[y][x];
                const float left = 1 - limit(near, 0, .95f);
                out[y][x] = color_rich((float)(under >> 10 & 31) * 8 * left, (float)(under >> 5 & 31) * 8 * left, (float)(under & 31) * 8 * left);
                continue;
            }
            /* polished: light sky above, the dark of the ground in the middle, and light again */
            const float line = (float)(y - top) / (float)(bottom - top + 1), wave = fmodf(line * 2, 1);
            const bool edge_up = logo[y - 1][x] != c || logo[y][x - 1] != c, edge_down = logo[y + 1][x] != c || logo[y][x + 1] != c;
            if (c == RIM) ramp_at(&ramps[RAMP_GOLD], limit(.80f - .38f * wave + .10f * sinf((float)(x + y) * .13f), 0, 1), rgb);
            else ramp_at(&ramps[RAMP_BLUE], limit((wave < .52f ? .80f - .75f * wave : .30f + .55f * (wave - .52f)) + (edge_up ? .24f : edge_down ? -.17f : 0), .1f, .97f), rgb);
            out[y][x] = color_rich(rgb[0], rgb[1], rgb[2]);
        }
}

/* ---- the merchant's shop ---- */

enum { WALL_H = 128, COUNTER_H = 44, DOOR_LEFT = 96, DOOR_RIGHT = 160, DOOR_TOP = 58, TORCHES = 4 };
static const uint8_t torch_x[TORCHES] = { 32, 72, 184, 224 };

static void paint_shop_wall(Color *out) {
    enum { FIRE_Y = 66, COURSE = 8, STONE_W = 16 };
    static uint8_t kind[WALL_H * VIEW_W], palette[WALL_H * VIEW_W], art[WALL_H * VIEW_W], dims[WALL_H * VIEW_W], matter[WALL_H * VIEW_W];
    static const uint8_t colors[4][4] = { { 0x0F, 0x0C, 0x1C, 0x2C }, { 0x0F, 0x17, 0x27, 0x37 }, { 0x0F, 0x17, 0x27, 0x37 }, { 0x0F, 0x11, 0x21, 0x31 } };
    Fires fires = { .count = TORCHES };
    for (int i = 0; i < TORCHES; i++) fires.x[i] = torch_x[i], fires.y[i] = FIRE_Y, fires.top[i] = 0, fires.bottom[i] = WALL_H;
    for (int y = 0; y < WALL_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            const int i = y * VIEW_W + x, row = y % COURSE, along = (x + y / COURSE % 2 * COURSE) % STONE_W;
            kind[i] = WALL, palette[i] = 2, matter[i] = MATTER_STONE;
            art[i] = row == COURSE - 1 || along == STONE_W - 1 ? 0 : row == 0 || along == 0 ? 3 : row == COURSE - 2 || along == STONE_W - 2 ? 1 : 2;
            dims[i] = x > DOOR_LEFT - 6 && x < DOOR_RIGHT + 6 && y > DOOR_TOP - 6;
        }
    rich_room(&(RichRoom){ VIEW_W, WALL_H, LOOK_STONE, kind, palette, art, dims, matter, colors, &fires }, false, out);
}

/* A wooden frame, a red curtain, and the dark room he came from. */
static void paint_shop_door(Canvas *a) {
    enum { CURTAIN = 20, LINTEL = 6 };
    for (int y = DOOR_TOP; y < WALL_H; y++)
        for (int x = DOOR_LEFT; x < DOOR_RIGHT; x++) {
            const int edge = x - DOOR_LEFT < DOOR_RIGHT - 1 - x ? x - DOOR_LEFT : DOOR_RIGHT - 1 - x, v = y - DOOR_TOP;
            const float grain = (cloudy((float)x * (v < LINTEL ? .08f : .9f), (float)y * (v < LINTEL ? .9f : .08f)) - .5f) * .3f;
            if (v < LINTEL) put_ramp(a, x, y, RAMP_WOOD, .78f - .11f * (float)v + grain);
            else if (edge < 4) put_ramp(a, x, y, RAMP_WOOD, (edge == 0 ? .3f : edge == 1 ? .74f : edge == 2 ? .58f : .34f) + grain);
            else {
                const int drape = v - LINTEL;
                const float hang = edge < 14 ? CURTAIN - (float)(edge - 4) * 1.1f : 8 + 1.5f * fabsf(sinf((float)x * .52f));
                if ((float)drape < hang) {
                    const float fold = .5f + .5f * sinf((float)x * 1.05f + (float)drape * .04f);
                    if ((float)drape > hang - 2) put_ramp(a, x, y, RAMP_GOLD, .45f + .35f * fold);
                    else put_ramp(a, x, y, RAMP_RED, .20f + .42f * fold - (drape < 3 ? .12f : 0));
                } else {
                    const float d = hypotf((float)x - 127.5f, ((float)y - 118) * .8f) / 40;
                    const Rgb c = { mix(56, 12, limit(d, 0, 1)), mix(32, 9, limit(d, 0, 1)), mix(44, 24, limit(d, 0, 1)) };
                    put(a, x, y, c);
                }
            }
        }
}

static void paint_brackets(Canvas *a) {
    enum { TOP = 72, H = 13 };
    static const uint8_t half[H] = { 6, 6, 5, 4, 3, 2, 2, 2, 2, 2, 3, 2, 1 };
    for (int i = 0; i < TORCHES; i++)
        for (int y = 0; y < H; y++)
            for (int x = -half[y] - 1; x <= half[y]; x++) {
                const bool line = x < -half[y] || x == half[y];
                const float u = ((float)(x + half[y]) + .5f) / (float)(2 * half[y] + 1);
                put_ramp(a, torch_x[i] + x, TOP + y, RAMP_BRASS, line ? .06f : y == 0 ? .92f : .78f - .55f * fabsf(u - .32f) * 1.5f - .02f * (float)y);
            }
}

static void paint_boards(Canvas *a, const uint8_t *slots, int count) {
    enum { TOP = 6, SLOT_W = 40, BOARD = 32 };
    for (int v = 0; v < COUNTER_H; v++)
        for (int x = 0; x < VIEW_W; x++) {
            const int y = WALL_H + v;
            int in = -1; /* how far inside a place for goods */
            for (int i = 0; i < count; i++) {
                const int from = x - slots[i], to = slots[i] + SLOT_W - 1 - x, down = v - 2, up = COUNTER_H - 2 - v;
                if (from < 0 || to < 0 || down < 0 || up < 0) continue;
                in = from < to ? from : to;
                if (down < in) in = down;
                if (up < in) in = up;
            }
            if (in == 0) put_ramp(a, x, y, RAMP_GOLD, v < COUNTER_H / 2 ? .72f : .5f);
            else if (in > 0) { /* a cushion of dark velvet */
                const float light = limit(1 - (float)(v - 3) / 40, 0, 1), soft = in == 1 ? .45f : in == 2 ? .8f : 1;
                const Rgb c = { (18 + 38 * light) * soft, (10 + 12 * light) * soft, (34 + 44 * light) * soft };
                put(a, x, y, c);
            } else if (v < TOP) {
                const float grain = (cloudy((float)x * .07f, (float)v * 1.1f) - .5f) * .28f;
                put_ramp(a, x, y, RAMP_WOOD, (v == 0 ? .95f : v < 3 ? .80f : v == 3 ? .62f : .42f) + grain);
            } else {
                const int along = x % BOARD;
                const float grain = (cloudy((float)x * .55f + (float)(x / BOARD) * 7, (float)y * .06f) - .5f) * .5f;
                const float level = along == 0 ? .10f : along == 1 ? .60f : along == BOARD - 1 ? .24f : .46f;
                put_ramp(a, x, y, RAMP_WOOD, (level + grain) * (v < TOP + 4 ? .30f + .16f * (float)(v - TOP) : 1) * (1 - .25f * (float)v / COUNTER_H));
            }
        }
}

int rich_counter(const uint8_t *slots, int count, Color out[VIEW_H][VIEW_W]) {
    enum { H = WALL_H + COUNTER_H };
    static Color kept[2][H * VIEW_W];
    static bool made[2];
    const int which = count > 3;
    if (!made[which]) {
        static Rgb dots[H * VIEW_W];
        Canvas a = { VIEW_W, H, 0, dots };
        for (int i = 0; i < H * VIEW_W; i++) dots[i][0] = -1;
        paint_shop_wall(kept[which]);
        paint_shop_door(&a);
        paint_brackets(&a);
        paint_boards(&a, slots, count);
        for (int i = 0; i < H * VIEW_W; i++) if (dots[i][0] >= 0) kept[which][i] = color_rich(dots[i][0], dots[i][1], dots[i][2]);
        made[which] = true;
    }
    memcpy(out[0], kept[which], sizeof kept[0]);
    return H;
}

void rich_flame(const uint8_t dots[16][16], int left, int top, Color out[VIEW_H][VIEW_W]) {
    static const uint8_t nes[4] = { 0, 0x16, 0x27, 0x37 };
    uint8_t picture[16 * 16];
    for (int i = 0; i < 16 * 16; i++) picture[i] = dots[i / 16][i % 16] ? nes[dots[i / 16][i % 16]] : 0xFF;
    rich_draw(rich_thing(picture, 16, 16, 16, RICH_FLAME), 0, left, top, out);
}

/* ---- the world map ---- */

enum { MAP_W = VIEW_W, MAP_DOTS = MAP_W * RICH_MAP_H, GROUND = 128, EARTH_TOP = 160 };

static void paint_map_sky(Canvas *a) {
    static const Moon moon = { 28, 30, 14 };
    static const int16_t peak[5][3] = { { 4, 96, 3 }, { 48, 104, 4 }, { 112, 98, 4 }, { 176, 104, 4 }, { 250, 92, 3 } }; /* the last is the slope, in quarters */
    paint_sky(a, GROUND, &moon);
    paint_moon(a, &moon);
    for (int x = 0; x < MAP_W; x++) {
        int top = GROUND, own = 0;
        for (int i = 0; i < 5; i++) {
            const int here = peak[i][1] + abs(x - peak[i][0]) * peak[i][2] / 4;
            if (here < top) top = here, own = i;
        }
        const bool lit = x <= peak[own][0];
        for (int y = top; y < GROUND; y++) {
            const int high = y - peak[own][1];
            const float rough = cloudy((float)x * .3f, (float)y * .3f) - .5f;
            const bool snow = (float)high + rough * 10 < 9;
            put_far(a, x, y, snow ? RAMP_FROST : RAMP_BLACK, (snow ? lit ? .6f : .2f : lit ? .42f : .2f) + rough * .3f, .42f);
        }
    }
    for (int x = 32; x < 32 * 6; x++) /* the bridge between two towers */
        for (int y = 104; y < 112; y++) put_ramp(a, x, y, RAMP_STONE, y == 104 ? .8f : y > 109 ? .22f : y >= 106 && y < 109 && x % 4 < 2 ? .1f : .5f);
    for (int back = 1; back >= 0; back--)
        for (int i = 0; i < 7; i++) {
            if ((i & 1) != back) continue;
            const int x = 32 + i * 32, eave = back ? 50 : 66;
            const Tower t = { x, eave, GROUND, back ? 9 : 11, 14, 18, -1, back ? .16f : 0 };
            paint_tower(a, &t);
            for (int y = eave + 26; y < GROUND - 14; y += 16) /* slits */
                for (int j = 0; j < 7; j++)
                    for (int s = -1; s < 2; s++) put_ramp(a, x + s, y + j, s ? RAMP_STONE : RAMP_FIRE, j == 6 ? .8f : s ? .3f : .5f - .05f * (float)j);
            paint_arch(a, x, GROUND - 10, 3, GROUND);
        }
}

static bool near_cave(int x, int y) {
    for (int i = 0; i < DUNGEON_COUNT; i++) if (hypotf((float)(x - worldmap_cave[i].x), (float)(y - worldmap_cave[i].y)) < 22) return true;
    return false;
}

/* The castle in cutaway, in the earth. The shapes are those of the 8-bit picture. */
static void paint_underground(const uint8_t *from, Canvas *a) {
    enum { FLOOR_Y = 352, FLOOR_H = 24, WALK = 24, LARGE = 60 };
    static bool earth[MAP_DOTS];
    static int32_t queue[MAP_DOTS];
    static bool seen[MAP_DOTS];
    memset(earth, 0, sizeof earth);
    memset(seen, 0, sizeof seen);
    #define AT(x, y) ((x) < 0 || (y) < GROUND || (x) >= MAP_W || (y) >= RICH_MAP_H ? 0 : from[(y) * MAP_W + (x)] & 3)
    for (int start = EARTH_TOP * MAP_W; start < MAP_DOTS; start++) { /* brown in large areas is earth, in small ones a window */
        if (seen[start] || (from[start] & 3) != 1) continue;
        int size = 1;
        queue[0] = start, seen[start] = true;
        for (int i = 0; i < size; i++)
            for (int n = 0; n < 9; n++) {
                const int x = queue[i] % MAP_W + n % 3 - 1, y = queue[i] / MAP_W + n / 3 - 1, to = y * MAP_W + x;
                if (x < 0 || x >= MAP_W || y < EARTH_TOP || y >= RICH_MAP_H || seen[to] || (from[to] & 3) != 1) continue;
                seen[to] = true;
                queue[size++] = to;
            }
        for (int i = 0; size > LARGE && i < size; i++) earth[queue[i]] = true;
    }
    for (int y = GROUND; y < RICH_MAP_H; y++)
        for (int x = 0; x < MAP_W; x++) {
            const int c = AT(x, y), down = y - GROUND;
            const bool up = AT(x, y - 1) == c, left = AT(x - 1, y) == c, right = AT(x + 1, y) == c, below = AT(x, y + 1) == c;
            const float bevel = (up ? 0 : .16f) + (left ? 0 : .10f) - (below ? 0 : .16f) - (right ? 0 : .10f);
            bool soil = c == 1 && earth[y * MAP_W + x];
            int crack = 0;
            for (int n = 0; c == 0 && y >= EARTH_TOP && n < 9; n++) {
                const int nx = x + n % 3 - 1, ny = y + n / 3 - 1;
                if (nx >= 0 && nx < MAP_W && ny < RICH_MAP_H) crack += earth[ny * MAP_W + nx];
            }
            if (soil || crack) {
                const float lumps = cloudy((float)x * .07f, (float)y * .1f), fine = cloudy((float)x * .45f, (float)y * .45f) - .5f;
                float level = .30f + (lumps - .5f) * .34f + fine * .22f + (soil ? bevel * .55f : -.12f);
                level *= 1 - .38f * (float)(y - EARTH_TOP) / (RICH_MAP_H - EARTH_TOP);
                put_ramp(a, x, y, chance(x / 3, y / 2) > .985f && soil ? RAMP_STONE : RAMP_ROCK, limit(level + (chance(x / 3, y / 2) > .985f ? .15f : 0), .05f, 1));
            } else if (down < WALK + 8 && c == 1) { /* the wall under the courtyard */
                const int course = down / 6, row = down % 6, along = (x + course % 2 * 8) % 16;
                float level = .40f + (chance((x + course % 2 * 8) / 16, course) - .5f) * .12f + (cloudy((float)x * .4f, (float)y * .4f) - .5f) * .16f;
                if (row == 5 || along == 15) level *= .6f;
                else if (row == 0 || along == 0) level += .10f;
                put_ramp(a, x, y, RAMP_STONE, level * (1 - .25f * (float)down / 32));
            } else if (c == 1) { /* a window */
                put_ramp(a, x, y, RAMP_GLASS, .42f + bevel * 1.2f);
            } else if (c == 2) {
                put_ramp(a, x, y, RAMP_GOLD, .52f + bevel + .05f * sinf((float)(x + y) * .12f));
            } else if (c == 3) {
                if (down < 1) put_ramp(a, x, y, RAMP_MARBLE, .85f);
                else put_ramp(a, x, y, RAMP_BONE, .80f + bevel * .8f);
            } else if (down < WALK + 8 || near_cave(x, y)) {
                const Rgb dark = { 16, 12, 34 };
                put(a, x, y, dark);
            } else { /* a room, dark toward its ceiling, with stones that hardly show */
                const int row = (y - FLOOR_Y + 40 * FLOOR_H) % FLOOR_H;
                const bool joint = row % 5 == 0 || (x + row / 5 % 2 * 5) % 10 == 0;
                const float t = (float)row / FLOOR_H * (joint ? .72f : 1);
                const Rgb c2 = { 24 + 46 * t, 18 + 22 * t, 38 + 14 * t };
                put(a, x, y, c2);
            }
        }
    #undef AT
}

const Color *rich_worldmap(const uint8_t *from) {
    static uint8_t kept[MAP_DOTS];
    static Color to[MAP_DOTS];
    static bool made;
    if (made && !memcmp(kept, from, sizeof kept)) return to;
    static Rgb dots[MAP_DOTS];
    Canvas a = { MAP_W, RICH_MAP_H, 0, dots };
    memcpy(kept, from, sizeof kept);
    if (!made) {
        paint_map_sky(&a);
        for (int i = 0; i < GROUND * MAP_W; i++) to[i] = dithered(dots[i], i % MAP_W, i / MAP_W);
    }
    paint_underground(from, &a);
    for (int i = GROUND * MAP_W; i < MAP_DOTS; i++) to[i] = color_rich(dots[i][0], dots[i][1], dots[i][2]);
    made = true;
    return to;
}
