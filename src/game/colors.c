#include "colors.h"

#include "ramps.h"

#include <stddef.h>

const uint32_t nes_color[64] = {
    0x626262, 0x001FB2, 0x2404C8, 0x5200B2, 0x730076, 0x800024, 0x730B00, 0x522800, 0x244400, 0x005700, 0x005C00,
    0x005324, 0x003C76, 0x000000, 0x000000, 0x000000, 0xABABAB, 0x0D57FF, 0x4B30FF, 0x8A13FF, 0xBC08D6, 0xD21269,
    0xC72E00, 0x9D5400, 0x607B00, 0x209800, 0x00A300, 0x009942, 0x007DB4, 0x000000, 0x000000, 0x000000, 0xFFFFFF,
    0x53AEFF, 0x9085FF, 0xD365FF, 0xFF57FF, 0xFF5DCF, 0xFF7757, 0xFA9E00, 0xBDC700, 0x7AE700, 0x43F611, 0x26EF7E,
    0x2CD5F6, 0x4E4E4E, 0x000000, 0x000000, 0xFFFFFF, 0xB6E1FF, 0xCED1FF, 0xE9C3FF, 0xFFBCFF, 0xFFBDF4, 0xFFC6C3,
    0xFFD59A, 0xE9E681, 0xCEF481, 0xB6FB9A, 0xA9FAC3, 0xA9F0F4, 0xB8B8B8, 0x000000, 0x000000,
};

static int five(float value) {
    const int v = (int)(value / 255 * 31 + .5f);
    return value <= 0 ? 0 : v > 31 ? 31 : v;
}

Color color_rich(float red, float green, float blue) {
    return (Color)(COLOR_RICH | five(red) << 10 | five(green) << 5 | five(blue));
}

uint32_t color_rgb(Color c) {
    if (!(c & COLOR_RICH)) return nes_color[c & 63];
    uint32_t rgb = 0;
    for (int shift = 10; shift >= 0; shift -= 5) {
        const uint32_t v = c >> shift & 31u;
        rgb = rgb << 8 | v << 3 | v >> 2;
    }
    return rgb;
}

Color color_faded(Color c, int steps) {
    if (!steps) return c;
    if (!(c & COLOR_RICH)) return c >= steps * 16 ? (Color)(c - steps * 16) : COLOR_BLACK;
    if (steps >= FADE_WHOLE) return COLOR_BLACK;
    Color out = COLOR_RICH;
    for (int shift = 0; shift <= 10; shift += 5) out |= (Color)((c >> shift & 31) * (FADE_WHOLE - steps) / FADE_WHOLE << shift);
    return out;
}

bool color_dark(Color c) {
    enum { DARK = 7 };
    return c & COLOR_RICH ? (c >> 10 & 31) < DARK && (c >> 5 & 31) < DARK && (c & 31) < DARK : c == COLOR_BLACK;
}

void color_fill(Color *dots, Color color, int count) {
    for (int i = 0; i < count; i++) dots[i] = color;
}

Color color_enriched(Color color) {
    static Color table[64];
    if (color & COLOR_RICH) return color;
    if (!table[0])
        for (int i = 63; i >= 0; i--) { /* the first is last, as it says that all are done */
            float level, rgb[3];
            const Ramp *r = ramp_of(i, &level);
            if (r) ramp_at(r, level, rgb);
            else ramp_tone((uint8_t)i, .84f, rgb);
            table[i] = (i & 15) > 13 || i == 0x0D || i == 0x1D ? color_rich(0, 0, 0) : color_rich(rgb[0], rgb[1], rgb[2]);
        }
    return table[color & 63];
}

/* ---- ramps ---- */

void ramp_at(const Ramp *r, float level, float out[3]) {
    const float at = (level < 0 ? 0 : level > 1 ? 1 : level) * (float)(r->count - 1);
    const int i = (int)at < r->count - 2 ? (int)at : r->count - 2;
    for (int k = 0; k < 3; k++) out[k] = r->color[i][k] + (r->color[i + 1][k] - r->color[i][k]) * (at - (float)i);
}

void ramp_tone(uint8_t nes, float strength, float out[3]) {
    const uint32_t c = nes_color[nes & 63];
    const float rgb[3] = { (float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255) }, gray = brightness(rgb);
    for (int k = 0; k < 3; k++) {
        const float v = gray + (rgb[k] - gray) * strength;
        out[k] = v < 0 ? 0 : v > 255 ? 255 : v;
    }
}

void ramp_from_nes(const uint8_t nes[3], float strength, Ramp *out) {
    static const float pale[3] = { 255, 246, 214 }, white[3] = { 255, 250, 226 };
    float a[3], b[3], c[3];
    ramp_tone(nes[0], strength, a);
    ramp_tone(nes[1], strength, b);
    ramp_tone(nes[2], strength, c);
    const bool flat = brightness(a) > brightness(b) * .8f, dull = brightness(c) < brightness(b) * 1.15f;
    out->count = 8;
    for (int k = 0; k < 3; k++) {
        if (flat) a[k] = b[k] * .5f;
        if (dull) c[k] = b[k] * .6f + 255 * .4f;
        const float ink = ramp_ink[k], ramp[8] = { ink * .55f, a[k] * .45f + ink * .55f, a[k] * .75f + ink * .25f, a[k] * .45f + b[k] * .5f, b[k] * .92f,
                                                   b[k] * .45f + c[k] * .55f, c[k] * .8f + pale[k] * .2f, c[k] * .35f + white[k] * .65f };
        for (int i = 0; i < 8; i++) out->color[i][k] = ramp[i];
    }
}

void ramp_mix(const Ramp *a, float share, const Ramp *b, float share_b, float red, float green, float blue, Ramp *out) {
    const float more[3] = { red, green, blue };
    Ramp mixed = { .count = a->count < b->count ? a->count : b->count };
    for (int i = 0; i < mixed.count; i++)
        for (int k = 0; k < 3; k++) mixed.color[i][k] = a->color[i][k] * share + b->color[i][k] * share_b + more[k];
    *out = mixed;
}

const float ramp_ink[3] = { 22, 18, 44 };

#define C(rgb) { (float)(0x##rgb >> 16), (float)(0x##rgb >> 8 & 255), (float)(0x##rgb & 255) }
#define SEVEN(a, b, c, d, e, f, g) { 7, { C(a), C(b), C(c), C(d), C(e), C(f), C(g) } }
const Ramp ramps[RAMP_COUNT] = {
    [RAMP_STONE] = { 8, { C(0c0c1c), C(1c2036), C(303850), C(485468), C(687484), C(8c98a0), C(b4bcb8), C(e0e0d0) } },
    [RAMP_GLASS] = SEVEN(0c1030, 1c2c64, 2c54a0, 4488cc, 74b8e8, b0e0f8, f4fcff),
    [RAMP_FIRE] = SEVEN(501010, a02010, e04818, f88828, fcc848, fcec98, fff8d0),
    [RAMP_WOOD] = SEVEN(180c10, 301818, 502c1c, 784428, a06838, c89454, e8c484),
    [RAMP_BONE] = SEVEN(241c2c, 4c4048, 80706c, b09c88, d8c8a8, f4ecd0, ffffff),
    [RAMP_IRON] = SEVEN(0c0c18, 24242f, 40444f, 646c78, 90989f, c0c8cc, f0f4f4),
    [RAMP_MARBLE] = SEVEN(14142c, 444870, 646c98, 949cc0, c0c4d8, e4e4e8, fffcf0),
    [RAMP_LEAVES] = SEVEN(0c2028, 143c38, 1c5c3c, 308444, 58a848, 90c858, d0e888),
    [RAMP_ROCK] = SEVEN(140c1c, 2c1c24, 4c3430, 705040, 947050, b89468, dcc090),
    [RAMP_MOSS] = SEVEN(101c24, 1c3434, 305044, 4c7050, 749460, a0b878, d0dca0),
    [RAMP_GOLD] = SEVEN(301018, 68281c, a85420, d88c28, f4bc40, fce480, fffcdc),
    [RAMP_TAN] = SEVEN(341420, 682c28, a05034, cc8048, ecb070, fcd8a4, fff4d8),
    [RAMP_WHITE] = SEVEN(342c44, 645c74, 948c98, c4b8b4, e8dccc, fcf8e8, ffffff),
    [RAMP_BLACK] = SEVEN(08081c, 14183c, 242c5c, 384880, 5470a8, 88a4d0, c8dcf0),
    [RAMP_SKIN] = SEVEN(401c24, 80402c, b8704c, e09c6c, fcc894, ffe8c4, fff8e8),
    [RAMP_RED] = SEVEN(280814, 581020, 901c24, cc3428, f06440, fca478, ffe0c0),
    [RAMP_TEAL] = SEVEN(081c38, 0c3858, 106080, 1c8cac, 40bcd0, 8ce8e8, e8ffff),
    [RAMP_VIOLET] = SEVEN(180c34, 341c60, 583090, 8450c0, b07ce0, d8b0f8, f8ecff),
    [RAMP_WATER] = SEVEN(081038, 101c60, 183490, 2458b8, 4088dc, 80c0f4, e0f8ff),
    [RAMP_SILVER] = SEVEN(1c1c34, 3c4058, 646c84, 98a0b0, c4ccd4, e8f0f0, ffffff),
    [RAMP_GREEN] = SEVEN(08241c, 10482c, 1c7434, 3ca444, 78cc54, bcec84, f4ffd0),
    [RAMP_BLUE] = SEVEN(0c0c40, 182070, 2440b0, 3870e0, 60a4f8, a4d4fc, f0fcff),
    [RAMP_HALL] = SEVEN(081420, 0c2434, 143c48, 1c5c5c, 2c8070, 50a484, 98d0a8),
    [RAMP_ICE] = SEVEN(0c1440, 1c3480, 3064c0, 5094e8, 88c4fc, c0e8ff, f4ffff),
    [RAMP_FROST] = { 6, { C(304878), C(5880b0), C(88b4dc), C(b8dcf4), C(e4f8ff), C(ffffff) } },
    [RAMP_SLIME] = SEVEN(0c2418, 184828, 2c7c30, 50b03c, 8cd850, c8f088, f8ffd8),
    [RAMP_BLAZE] = SEVEN(300c1c, 701820, b82c18, e85c20, f89c38, fcd868, fffcd0),
    [RAMP_HIDE] = SEVEN(1c0c14, 40201c, 703c20, a0602c, cc8c40, ecbc70, fce8b0),
    [RAMP_BRASS] = SEVEN(241c10, 504014, 88701c, c0a42c, e8d450, f8f090, fffce0),
    [RAMP_ASH] = SEVEN(241c38, 484068, 747098, a4a4c0, d0d4e0, f0f4f4, ffffff),
};

const Ramp *ramp_of(int nes, float *level) {
    static const struct { uint8_t nes, ramp; float level; } places[] = {
        { 0x06, RAMP_RED, .24f }, { 0x16, RAMP_RED, .5f }, { 0x07, RAMP_GOLD, .16f }, { 0x17, RAMP_GOLD, .34f }, { 0x27, RAMP_GOLD, .56f }, { 0x37, RAMP_GOLD, .82f },
        { 0x38, RAMP_GOLD, .84f }, { 0x28, RAMP_GOLD, .6f }, { 0x00, RAMP_SILVER, .3f }, { 0x10, RAMP_SILVER, .55f }, { 0x30, RAMP_SILVER, .84f },
        { 0x11, RAMP_BLUE, .32f }, { 0x21, RAMP_BLUE, .56f }, { 0x31, RAMP_BLUE, .82f }, { 0x02, RAMP_BLUE, .25f }, { 0x12, RAMP_BLUE, .4f }, { 0x22, RAMP_BLUE, .6f },
        { 0x0A, RAMP_GREEN, .25f }, { 0x1A, RAMP_GREEN, .5f }, { 0x3A, RAMP_GREEN, .84f }, { 0x2A, RAMP_GREEN, .66f },
        { 0x0C, RAMP_TEAL, .16f }, { 0x1C, RAMP_TEAL, .38f }, { 0x2C, RAMP_TEAL, .62f }, { 0x3C, RAMP_TEAL, .84f },
        { 0x03, RAMP_VIOLET, .2f }, { 0x13, RAMP_VIOLET, .36f }, { 0x23, RAMP_VIOLET, .6f }, { 0x33, RAMP_VIOLET, .85f },
        { 0x26, RAMP_SKIN, .58f }, { 0x36, RAMP_SKIN, .84f },
    };
    for (size_t i = 0; i < sizeof places / sizeof *places; i++)
        if (places[i].nes == nes) return *level = places[i].level, &ramps[places[i].ramp];
    return NULL;
}
