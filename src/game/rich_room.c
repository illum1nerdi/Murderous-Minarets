#include "rich_room.h"

#include "ramps.h"

#include <math.h>
#include <string.h>

enum { DOTS = RICH_ROOM_MOST, ROOM_DOTS_WIDE = 8 * 256, RAMPS = 4 + MATTER_COUNT, COLD = 0, WARM = 2, GLASS = 3, FAR = 128 };

static bool is_furniture(uint8_t matter) { return matter >= MATTER_PLAIN; }
static bool shines(uint8_t matter) { return matter == MATTER_GLASS || matter == MATTER_FIRE || matter == MATTER_HOLY_FIRE; }

/* A number from -.5 to .5 that looks like chance but is always the same. */
static float chance(uint32_t n) {
    n = (n ^ n >> 15) * 0x2C1B3C6Du;
    n = (n ^ n >> 12) * 0x297A2D39u;
    return (float)((n ^ n >> 15) & 0xFFFF) / 65535 - .5f;
}

/* The grain of the stone: chance, but a little like the dots beside it. */
static float grain(int x, int y) {
    enum { SIZE = 128 };
    static float kept[SIZE][SIZE];
    static bool made;
    if (!made) {
        for (int i = 0; i < SIZE * SIZE; i++) {
            const int gx = i % SIZE, gy = i / SIZE, left = (gx + SIZE - 1) % SIZE, up = (gy + SIZE - 1) % SIZE;
            kept[gy][gx] = (chance((uint32_t)i) + chance((uint32_t)(gy * SIZE + left)) + chance((uint32_t)(up * SIZE + gx)) * .6f) / 2.6f;
        }
        made = true;
    }
    return kept[y % SIZE][x % SIZE];
}

/* The ramps of the four palettes, then one for each matter that has its own. */
static void choose_ramps(const RichRoom *r, Ramp ramp[RAMPS]) {
    static const int8_t own[MATTER_COUNT] = {
        [MATTER_STONE] = -1, [MATTER_CLIFF] = RAMP_ROCK, [MATTER_GRASS] = RAMP_LEAVES, [MATTER_WATER] = RAMP_WATER, [MATTER_PLAIN] = -1, [MATTER_DOOR] = -1, [MATTER_GLASS] = RAMP_GLASS,
        [MATTER_FIRE] = RAMP_FIRE, [MATTER_HOLY_FIRE] = RAMP_GOLD, [MATTER_MARBLE] = RAMP_MARBLE, [MATTER_WOOD] = RAMP_WOOD, [MATTER_IRON] = RAMP_IRON, [MATTER_BONE] = RAMP_BONE,
        [MATTER_BUSH] = RAMP_LEAVES, [MATTER_BOULDER] = RAMP_MOSS, [MATTER_MASONRY] = RAMP_STONE, [MATTER_HOLE] = -1,
    };
    for (int i = 0; i < 4; i++) ramp_from_nes(r->colors[i] + 1, .82f, &ramp[i]);
    const Ramp *stone = &ramps[RAMP_STONE];
    switch (r->look) {
    case LOOK_STONE:
        ramp[COLD] = *stone;
        ramp[GLASS] = ramps[RAMP_GLASS];
        break;
    case LOOK_LEDGE:
        ramp_mix(stone, .85f, &ramp[0], .1f, 16, 8, 4, &ramp[1]);
        ramp[2] = ramps[RAMP_MOSS];
        ramp[3] = ramps[RAMP_WOOD];
        break;
    case LOOK_YARD:
        ramp[0] = *stone;
        ramp[1] = ramps[RAMP_LEAVES];
        ramp[2] = ramps[RAMP_ROCK];
        ramp[3] = ramps[RAMP_GOLD];
        break;
    case LOOK_HALL:
        ramp[0] = ramps[RAMP_HALL];
        ramp_mix(&ramps[RAMP_GREEN], .75f, stone, .2f, 0, 0, 0, &ramp[1]);
        ramp[2] = ramps[RAMP_WATER];
        ramp[3] = *stone;
        break;
    }
    for (int i = 0; i < MATTER_COUNT; i++) if (own[i] >= 0) ramp[4 + i] = ramps[own[i]];
    if (r->look == LOOK_STONE) ramp_mix(&ramp[WARM], .45f, stone, .42f, 14, 8, 0, &ramp[4 + MATTER_DOOR]);
}

static int ramp_index(const RichRoom *r, int i) {
    const int matter = r->matter[i];
    if (matter == MATTER_STONE || matter == MATTER_PLAIN || matter == MATTER_HOLE || (matter == MATTER_DOOR && r->look != LOOK_STONE)) return r->palette[i];
    return 4 + matter;
}

/* Gives the dots of each stone one number, by which they get their own tint. */
static void number_stones(const RichRoom *r, int32_t *stone) {
    static int32_t queue[DOTS];
    const int dots = r->w * r->h;
    memset(stone, -1, (size_t)dots * sizeof *stone);
    for (int start = 0; start < dots; start++) {
        if (stone[start] >= 0 || !r->art[start] || is_furniture(r->matter[start])) continue;
        int size = 1;
        queue[0] = start;
        stone[start] = start;
        for (int n = 0; n < size; n++) {
            const int at = queue[n], x = at % r->w;
            const int beside[4] = { x ? at - 1 : -1, x < r->w - 1 ? at + 1 : -1, at - r->w, at + r->w };
            for (int k = 0; k < 4; k++) {
                const int to = beside[k];
                if (to < 0 || to >= dots || stone[to] >= 0 || !r->art[to] || is_furniture(r->matter[to])) continue;
                stone[to] = start;
                queue[size++] = to;
            }
        }
    }
}

/* One pass of a running sum over 2 * reach + 1 dots, whose ends repeat: along the rows, or
 * down all columns side by side, which is much faster than one after the other. */
static void slide_across(const float *from, float *to, int w, int h, int reach) {
    for (int y = 0; y < h; y++, from += w, to += w) {
        float sum = from[0] * (float)(reach + 1);
        for (int i = 0; i < reach; i++) sum += from[i];
        for (int i = 0; i < w; i++) {
            sum += from[i + reach < w ? i + reach : w - 1];
            to[i] = sum;
            sum -= from[i - reach > 0 ? i - reach : 0];
        }
    }
}

static void slide_down(const float *from, float *to, int w, int h, int reach) {
    static float sum[ROOM_DOTS_WIDE];
    for (int x = 0; x < w; x++) sum[x] = from[x] * (float)(reach + 1);
    for (int i = 0; i < reach; i++)
        for (int x = 0; x < w; x++) sum[x] += from[i * w + x];
    for (int i = 0; i < h; i++) {
        const float *in = from + (i + reach < h ? i + reach : h - 1) * w, *gone = from + (i - reach > 0 ? i - reach : 0) * w;
        for (int x = 0; x < w; x++) {
            sum[x] += in[x];
            to[i * w + x] = sum[x];
            sum[x] -= gone[x];
        }
    }
}

static void spread(float *plane, int w, int h, int reach) {
    static float other[DOTS];
    slide_across(plane, other, w, h, reach);
    slide_across(other, plane, w, h, reach);
    slide_down(plane, other, w, h, reach);
    slide_down(other, plane, w, h, reach);
}

enum { REGIONS = 4 };
static int region_of(uint8_t kind) {
    switch (kind) {
    case WALL: case LEFT: case RIGHT: case ROUGH: case BUTTRESS: return 0;
    case FLOOR: case STAIRS: case STAIRS_EDGE: case WATER: return 1;
    case FRONT: case FRONT_LEFT: case FRONT_RIGHT: case LOW_WALL: return 2;
    default: return 3;
    }
}

/* The shades taken off, whole and half ones, become a smooth measure of the dark. */
static void smooth_shadows(const RichRoom *r, float *dark) {
    static float sum[DOTS], share[DOTS];
    static const int reach[REGIONS] = { 6, 3, 3, 3 };
    const int dots = r->w * r->h;
    for (int part = 0; part < REGIONS; part++) {
        bool any = false;
        for (int i = 0; i < dots; i++) {
            const bool here = region_of(r->kind[i]) == part && !is_furniture(r->matter[i]);
            sum[i] = here ? r->dims[i] : 0;
            share[i] = here;
            any |= here;
        }
        if (any) spread(sum, r->w, r->h, reach[part]), spread(share, r->w, r->h, reach[part]);
        for (int i = 0; i < dots; i++)
            if (region_of(r->kind[i]) == part) dark[i] = any && share[i] > .5f ? sum[i] / share[i] : 0;
    }
}

/* How much light of the torches reaches each dot. */
static void light_up(const RichRoom *r, float *torch) {
    enum { REACH = 92, HOLY_REACH = 100, BELOW = 10 };
    memset(torch, 0, (size_t)(r->w * r->h) * sizeof *torch);
    if (r->look == LOOK_YARD) {
        float sum_x = 0, sum_y = 0;
        int count = 0;
        for (int i = 0; i < r->w * r->h; i++) if (r->matter[i] == MATTER_HOLY_FIRE) sum_x += (float)(i % r->w), sum_y += (float)(i / r->w), count++;
        if (!count) return;
        /* from its middle to the nearest whole tile, so that the light is steady while it flickers */
        const float fx = rintf(sum_x / (float)count / 8) * 8, fy = rintf(sum_y / (float)count / 8) * 8;
        for (int i = 0; i < r->w * r->h; i++) {
            const float dx = (float)(i % r->w) - fx, dy = (float)(i / r->w) - fy, near = 1 - sqrtf(dx * dx + dy * dy * 1.3f) / HOLY_REACH;
            if (near > 0) torch[i] = near * sqrtf(near) * .75f;
        }
        return;
    }
    for (int f = 0; f < r->fires->count; f++) {
        const int fx = r->fires->x[f], fy = r->fires->y[f];
        for (int y = fy - REACH; y <= fy + REACH; y++) {
            if (y < 0 || y >= r->h || y < r->fires->top[f] || y >= r->fires->bottom[f] + BELOW) continue;
            for (int x = fx - REACH; x <= fx + REACH; x++) {
                if (x < 0 || x >= r->w) continue;
                const float dx = (float)(x - fx), dy = (float)(y - fy) * 1.08f, near = 1 - sqrtf(dx * dx + dy * dy) / REACH;
                float *at = &torch[y * r->w + x];
                if (near <= 0) continue;
                const float light = powf(near, 1.35f);
                if (light > *at) *at = light;
            }
        }
    }
}

/* The shade in the middle of its stone, a mean with those near it of the same matter and kind. */
static float soft_shade(const RichRoom *r, const uint16_t *group, int x, int y) {
    static const float near[5] = { 1, 2, 3, 2, 1 };
    float sum = 0, share = 0;
    const uint16_t own = group[y * r->w + x];
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++) {
            const int nx = x + dx, ny = y + dy, at = ny * r->w + nx;
            if (nx < 0 || ny < 0 || nx >= r->w || ny >= r->h || group[at] != own) continue;
            const float weight = near[dx + 2] * near[dy + 2];
            sum += (float)r->art[at] * weight;
            share += weight;
        }
    return sum / share;
}

static float limit(float v, float low, float high) { return v < low ? low : v > high ? high : v; }

/* Marks the dots whose surroundings are not what they were in the picture before, and keeps
 * these planes for the next. */
static void find_changed(const RichRoom *r, bool again, uint16_t *group, bool *changed) {
    enum { REACH = 2 /* of soft_shade */ };
    static uint8_t art[DOTS];
    memset(changed, !again, (size_t)(r->w * r->h) * sizeof *changed);
    for (int i = 0; i < r->w * r->h; i++) {
        const uint16_t now = (uint16_t)(r->kind[i] * RAMPS + ramp_index(r, i));
        if (again && (now != group[i] || r->art[i] != art[i])) {
            const int x = i % r->w, y = i / r->w;
            for (int ny = y > REACH ? y - REACH : 0; ny <= y + REACH && ny < r->h; ny++)
                for (int nx = x > REACH ? x - REACH : 0; nx <= x + REACH && nx < r->w; nx++) changed[ny * r->w + nx] = true;
        }
        group[i] = now;
        art[i] = r->art[i];
    }
}

void rich_room(const RichRoom *r, bool again, Color *out) {
    static int32_t stone[DOTS];
    static uint16_t group[DOTS]; /* the ramp and the kind in one */
    static bool changed[DOTS];
    static float dark[DOTS], torch[DOTS];
    static const float tint[3] = { .16f, .02f, -.16f }, cool[3] = { -.10f, 0, .26f }, glow[3] = { .42f, .20f, -.10f }, night[3] = { .86f, .95f, 1.25f };
    Ramp ramp[RAMPS];
    choose_ramps(r, ramp);
    find_changed(r, again, group, changed);
    if (!again) {
        number_stones(r, stone);
        smooth_shadows(r, dark);
        light_up(r, torch);
    }
    const bool lit_walls = r->fires->count && r->look != LOOK_HALL, inside = r->look == LOOK_STONE || r->look == LOOK_HALL;
    const int w = r->w, h = r->h;
    float dimmed[256];
    for (int i = 0; i < 256; i++) dimmed[i] = powf(.6f, (float)i / 32);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const int i = y * w + x;
            if (!changed[i]) continue;
            const int base = ramp_index(r, i), kind = r->kind[i], matter = r->matter[i], art = r->art[i];
            if (kind == VOID && !art) { out[i] = color_rich(0, 0, 0); continue; }
            const bool furniture = is_furniture((uint8_t)matter), wall = region_of((uint8_t)kind) == 0, stones = !furniture && art && matter != MATTER_GRASS && matter != MATTER_WATER;
            if (matter == MATTER_HOLE && !art) { out[i] = color_rich(8, 8, 8); continue; }
            /* the shade, from 0 to 1 */
            float shade = (float)art, hue = 0;
            shade += (soft_shade(r, group, x, y) - shade) * (furniture ? .22f : .38f);
            if (stones) {
                shade += (y && !r->art[i - w] ? .30f : 0) + (x && !r->art[i - 1] ? .16f : 0) - (y < h - 1 && !r->art[i + w] ? .30f : 0) - (x < w - 1 && !r->art[i + 1] ? .16f : 0);
                shade += grain(x, y) * (kind == FLOOR ? .5f : 1) + chance((uint32_t)stone[i]) * (kind == FLOOR ? .42f : .62f);
                hue = chance((uint32_t)stone[i] + 0x5BD1E995u);
            } else if (matter == MATTER_GRASS) shade += grain(x, y) * .8f;
            shade = limit(shade / 3.35f + .06f, 0, 1);
            if (kind == FLOOR && !furniture && r->look != LOOK_YARD) shade *= .9f;
            float c[3], light[3];
            ramp_at(&ramp[base], shade, c);
            for (int k = 0; k < 3; k++) c[k] *= 1 + hue * tint[k];
            if (furniture && !art) c[0] = 14, c[1] = 12, c[2] = 32; /* the dark in windows and doors, and lines */

            /* the light on it */
            const float gloom = furniture ? 1 - .10f * dark[i] : dimmed[(int)limit(dark[i] * 32, 0, 255)];
            for (int k = 0; k < 3; k++) light[k] = gloom * (1 + limit(dark[i], 0, 2) / 2 * cool[k]);
            if (lit_walls && wall) {
                const float warmth = limit(torch[i] * 2.1f, 0, 1);
                if (!furniture) {
                    if (base == COLD || base == WARM) { /* cold and colored stone meet softly */
                        float cold[3], warm[3];
                        ramp_at(&ramp[COLD], shade, cold);
                        ramp_at(&ramp[WARM], limit(shade * 1.04f, 0, 1), warm);
                        for (int k = 0; k < 3; k++) c[k] = (cold[k] * (1 - warmth) + (warm[k] * .8f + cold[k] * .2f) * warmth) * (1 + hue * tint[k]);
                    }
                    const float around = .52f * limit((float)y / 60, .45f, 1);
                    for (int k = 0; k < 3; k++) light[k] = around * night[k] * (1 - warmth) + warmth;
                } else if (!shines((uint8_t)matter)) {
                    for (int k = 0; k < 3; k++) light[k] *= .62f + .45f * warmth;
                }
                if (kind == LEFT && !furniture) for (int k = 0; k < 3; k++) light[k] *= .82f;
            }
            float all = 1;
            if (r->look == LOOK_LEDGE && wall && !furniture) all *= .82f;
            if (inside && kind == FLOOR && !furniture) { /* brightest in the middle, darker toward the viewer; a wide room is all middle */
                const float side = w > 2 * FAR ? .35f : fabsf((float)(x - FAR)) / FAR;
                all *= 1.05f - .30f * side - .16f * limit((float)(y % 240 - 150) / 60, 0, 1);
            }
            if (r->look == LOOK_YARD && kind == WALL && !furniture) all *= .72f + .28f * limit((float)y / 90, 0, 1);
            for (int k = 0; k < 3; k++) {
                c[k] *= light[k] * all * (shines((uint8_t)matter) ? 1 : 1 + torch[i] * glow[k]);
                if (!art && !furniture) c[k] = (c[k] > 60 ? 60 : c[k]) * .9f + ramp_ink[k] * .12f; /* joints */
            }
            out[i] = color_rich(c[0], c[1], c[2]);
        }
}
