#include "enemy_paint.h"

#include <math.h>
#include <string.h>

/* The original's colors: its palettes 0-3, each with a main color, white and tan. */
enum {
    COLOR_0 = 1, WHITE_0, TAN_0, COLOR_1 = 5, WHITE_1, TAN_1, COLOR_2 = 9, WHITE_2, TAN_2, ORANGE_3 = 13, WHITE_3, TAN_3, AREAS = 16
};

/* How to paint what had one color: the new colors from dark to light, how much light to
 * add, and a texture. */
typedef struct { const char *colors; double light; Texture texture; } Area;

typedef struct {
    uint8_t kinds[8];
    double whole;        /* how far the light follows the whole creature, not each area */
    uint8_t rim;         /* the color of the lower right outline, or 0, */
    uint16_t rim_colors; /* where it had one of these */
    uint8_t small;       /* areas up to this size, such as eyes, stay one color */
    uint8_t palette[2][3];
    Area area[AREAS];
} Recipe;

static const Recipe recipes[] = {
/* recipes */
    { .kinds = { 0x00, 0x10, 0x1B, 0x1C, 0x11, 0x53, 0x05, 0x3F }, .whole = .5, .rim = 1, .rim_colors = 0xFFFF, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "123", -.14, T_NONE }, [WHITE_1] = { "56", .3, T_NONE }, [TAN_1] = { "455", 0, T_NONE } } },
    { .kinds = { 0x01 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "23", 0, T_NONE }, [WHITE_1] = { "56", .3, T_NONE }, [TAN_1] = { "455", 0, T_NONE } } },
    { .kinds = { 0x03, 0x14 }, .whole = .3, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "123", -.02, T_NONE }, [WHITE_1] = { "56", .3, T_NONE }, [TAN_1] = { "455", 0, T_NONE } } },
    { .kinds = { 0x09, 0x45 }, .whole = .6, .rim = 1, .rim_colors = 0xFFFF, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "123", -.14, T_NONE }, [WHITE_1] = { "56", .3, T_NONE }, [TAN_1] = { "455", 0, T_NONE } } },
    { .kinds = { 0x4C }, .whole = .7, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "123", -.14, T_NONE }, [WHITE_1] = { "36", .2, T_NONE }, [TAN_1] = { "455", 0, T_NONE } } },
    { .kinds = { 0x0F, 0x2E }, .whole = .6, .rim = 1, .rim_colors = 0xFFFF, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "123", -.14, T_NONE }, [WHITE_1] = { "56", .3, T_NONE }, [TAN_1] = { "45", .1, T_NONE } } },
    { .kinds = { 0x29 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "123", -.14, T_NONE }, [WHITE_1] = { "56", .3, T_NONE }, [TAN_1] = { "995", .1, T_NONE } } },
    { .kinds = { 0x04, 0x0A, 0x0E, 0x1F, 0x23, 0x2F }, .whole = .4, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", .05, T_NONE }, [WHITE_2] = { "56", .2, T_NONE }, [TAN_2] = { "4", 0, T_NONE } } },
    { .kinds = { 0x02, 0x15, 0x20, 0x07, 0x21, 0x32 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [ORANGE_3] = { "455", .2, T_NONE }, [WHITE_3] = { "566", .4, T_NONE }, [TAN_3] = { "4", 0, T_NONE } } },
    { .kinds = { 0x08, 0x52 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [ORANGE_3] = { "4556", 0, T_NONE }, [WHITE_3] = { "6", 0, T_NONE }, [TAN_3] = { "9", .1, T_NONE } } },
    { .kinds = { 0x12 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 0,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [ORANGE_3] = { "5", 0, T_NONE }, [WHITE_3] = { "56", .25, T_NONE }, [TAN_3] = { "4", 0, T_NONE } } },
    { .kinds = { 0x0B, 0x46 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", -.02, T_NONE }, [WHITE_2] = { "56", .15, T_NONE }, [TAN_2] = { "995", .05, T_NONE },
               [ORANGE_3] = { "56", .2, T_NONE }, [WHITE_3] = { "6", 0, T_NONE }, [TAN_3] = { "995", .05, T_NONE } } },
    { .kinds = { 0x06 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [WHITE_1] = { "56", .2, T_NONE }, [WHITE_2] = { "56", .2, T_NONE }, [ORANGE_3] = { "45", 0, T_NONE },
               [WHITE_3] = { "56", .2, T_NONE }, [TAN_3] = { "4", 0, T_NONE } } },
    { .kinds = { 0x0C, 0x26, 0x27, 0x47, 0x48, 0x4A, 0x51 }, .whole = .45, .rim = 7, .rim_colors = 0x800, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", -.02, T_FOLD }, [WHITE_2] = { "566", .2, T_NONE }, [TAN_2] = { "9995", -.02, T_PLEAT } } },
    { .kinds = { 0x49 }, .whole = .4, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", -.02, T_HAIR }, [WHITE_2] = { "5566", .12, T_NONE }, [TAN_2] = { "995", 0, T_NONE } } },
    { .kinds = { 0x24 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", -.02, T_NONE }, [WHITE_2] = { "566", .1, T_BAND }, [TAN_2] = { "995", .1, T_NONE } } },
    { .kinds = { 0x3D }, .whole = .4, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", .05, T_NONE }, [WHITE_2] = { "56", .15, T_NONE }, [TAN_2] = { "995", .1, T_NONE } } },
    { .kinds = { 0x0D }, .whole = .7, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_0] = { "778", .05, T_NONE }, [WHITE_0] = { "56", .3, T_NONE } } },
    { .kinds = { 0x42 }, .whole = .6, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_0] = { "778", .05, T_NONE }, [WHITE_0] = { "236", .15, T_NONE }, [COLOR_2] = { "778", -.02, T_NONE },
               [WHITE_2] = { "236", .15, T_NONE }, [TAN_2] = { "995", .1, T_NONE } } },
    { .kinds = { 0x4E }, .whole = .7, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x0C, 0x1C, 0x2C }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_0] = { "7", 0, T_NONE }, [WHITE_0] = { "56", .3, T_NONE }, [TAN_0] = { "123", -.05, T_NONE } } },
    { .kinds = { 0x1D, 0x25, 0x1E }, .whole = .7, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", 0, T_NONE }, [WHITE_2] = { "6", 0, T_NONE }, [TAN_2] = { "45", .15, T_NONE } } },
    { .kinds = { 0x28 }, .whole = .6, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", -.02, T_NONE }, [WHITE_2] = { "56", .15, T_NONE }, [TAN_2] = { "79995", .1, T_SCALE } } },
    { .kinds = { 0x2B }, .whole = .6, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x03, 0x13 } },
      .area = { [COLOR_2] = { "7789", -.05, T_FOLD }, [WHITE_2] = { "56", .15, T_NONE }, [TAN_2] = { "45", .1, T_NONE } } },
    { .kinds = { 0x30 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", -.02, T_FOLD }, [WHITE_2] = { "566", .2, T_NONE }, [TAN_2] = { "9995", -.02, T_PLEAT } } },
    { .kinds = { 0x44 }, .whole = .6, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x01, 0x11, 0x21 }, { 0x0F, 0x31, 0x30 } },
      .area = { [COLOR_1] = { "12338", .02, T_FUR }, [WHITE_1] = { "89", .3, T_NONE }, [TAN_1] = { "712", 0, T_NONE },
               [COLOR_2] = { "12338", .02, T_FUR }, [WHITE_2] = { "89", .3, T_NONE }, [TAN_2] = { "712", 0, T_NONE } } },
    { .kinds = { 0x33 }, .whole = .7, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x01, 0x11, 0x21 }, { 0x0F, 0x31, 0x30 } },
      .area = { [COLOR_1] = { "12338", .02, T_NONE }, [WHITE_1] = { "89", .3, T_NONE }, [TAN_1] = { "712", 0, T_NONE },
               [COLOR_2] = { "12338", .02, T_NONE }, [WHITE_2] = { "89", .3, T_NONE }, [TAN_2] = { "712", 0, T_NONE } } },
    { .kinds = { 0x31 }, .whole = .35, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x06, 0x16, 0x27 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "112223", -.04, T_NONE }, [WHITE_1] = { "6", 0, T_NONE }, [TAN_1] = { "4556", -.02, T_NONE },
               [COLOR_2] = { "112223", -.04, T_NONE }, [WHITE_2] = { "6", 0, T_NONE }, [TAN_2] = { "4556", -.02, T_NONE } } },
    { .kinds = { 0x37 }, .whole = .6, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x0A, 0x1A, 0x2A }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "71223", .05, T_FUR }, [WHITE_1] = { "56", .3, T_NONE }, [TAN_1] = { "74", .2, T_NONE },
               [COLOR_2] = { "71223", .05, T_FUR }, [WHITE_2] = { "56", .3, T_NONE }, [TAN_2] = { "74", .2, T_NONE } } },
    { .kinds = { 0x2D }, .whole = .6, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x08, 0x18, 0x28 }, { 0x0F, 0x07, 0x17 } },
      .area = { [COLOR_1] = { "1233", -.05, T_NONE }, [WHITE_1] = { "56", .3, T_NONE }, [TAN_1] = { "89", .1, T_NONE },
               [COLOR_2] = { "1233", -.05, T_NONE }, [WHITE_2] = { "56", .3, T_NONE }, [TAN_2] = { "89", .1, T_NONE } } },
    { .kinds = { 0x35 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x00, 0x10, 0x30 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_2] = { "778", .05, T_NONE }, [WHITE_2] = { "1233", .15, T_FOLD }, [TAN_2] = { "895", .1, T_NONE },
               [ORANGE_3] = { "45", .2, T_NONE }, [WHITE_3] = { "56", .4, T_NONE }, [TAN_3] = { "4", 0, T_NONE } } },
    { .kinds = { 0x38 }, .whole = .65, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x07, 0x17, 0x27 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "71223", .03, T_FUR }, [WHITE_1] = { "56", .25, T_NONE }, [TAN_1] = { "71", .1, T_FUR },
               [COLOR_2] = { "71223", .03, T_FUR }, [WHITE_2] = { "56", .25, T_NONE }, [TAN_2] = { "71", .1, T_FUR } } },
    { .kinds = { 0x54 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x07, 0x17, 0x27 }, { 0x0F, 0x03, 0x13 } },
      .area = { [COLOR_2] = { "77788", 0, T_FUR }, [WHITE_2] = { "56", .3, T_NONE }, [TAN_2] = { "123", .1, T_NONE } } },
    { .kinds = { 0x43 }, .whole = .5, .rim = 0, .rim_colors = 0x0, .small = 5,
      .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_1] = { "123", -.14, T_NONE }, [WHITE_1] = { "56", .3, T_NONE }, [TAN_1] = { "455", 0, T_NONE },
               [COLOR_2] = { "778", -.02, T_FOLD }, [WHITE_2] = { "566", .2, T_NONE }, [TAN_2] = { "995", .05, T_NONE } } },
/* end of recipes */
    /* The fire that falls in the ending, whose whites and tans are one each. */
    { .kinds = { PAINT_FALLING_FIRE }, .whole = .35, .small = 2, .palette = { { 0x02, 0x12, 0x21 }, { 0x0F, 0x0C, 0x17 } },
      .area = { [COLOR_0] = { "12", 0, T_NONE }, [COLOR_1] = { "223", .12, T_NONE }, [WHITE_0] = { "56", .35, T_NONE }, [TAN_0] = { "455", .2, T_NONE } } },
};

/* For colors a recipe doesn't name. */
static const Area others[AREAS] = {
    [COLOR_0] = { "78", 0, T_NONE }, [COLOR_1] = { "78", 0, T_NONE }, [COLOR_2] = { "78", 0, T_NONE }, [ORANGE_3] = { "45", .1, T_NONE },
    [WHITE_0] = { "56", .3, T_NONE }, [WHITE_1] = { "56", .3, T_NONE }, [WHITE_2] = { "56", .3, T_NONE }, [WHITE_3] = { "56", .3, T_NONE },
    [TAN_0] = { "89", 0, T_NONE }, [TAN_1] = { "89", 0, T_NONE }, [TAN_2] = { "89", 0, T_NONE }, [TAN_3] = { "4", 0, T_NONE },
};

static const Recipe *recipe(int kind) {
    for (size_t i = 0; i < sizeof recipes / sizeof *recipes; i++)
        for (size_t k = 0; k < sizeof recipes[i].kinds && (k == 0 || recipes[i].kinds[k]); k++)
            if (recipes[i].kinds[k] == kind) return &recipes[i];
    return NULL;
}

bool enemy_has_paint(int kind) { return recipe(kind) != NULL; }

const uint8_t (*enemy_paint_colors(int kind))[3] { return recipe(kind)->palette; }

PaintArea enemy_area(int kind, int color) {
    const Recipe *r = recipe(kind);
    const Area *a = r->area[color].colors ? &r->area[color] : &others[color];
    return (PaintArea){ a->colors, a->light, r->whole, a->texture };
}

static int dot(const Picture *p, int x, int y) { return x >= 0 && x < p->w && y >= 0 && y < p->h ? p->dot[y][x] : 0; }

void paint_light(const Picture *p, int color, Light out) {
    static double height[2][PAINT_H + 2][PAINT_W + 2]; /* with a clear edge all around */
    bool in[PAINT_H][PAINT_W];
    memset(height, 0, sizeof height);
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) in[y][x] = color ? p->dot[y][x] == color : p->dot[y][x] != 0;
    const int size = 3 * ((p->w > p->h ? p->w : p->h)), rounds = size > 60 ? size : 60;
    for (int i = 0; i < rounds; i++) {
        double (*from)[PAINT_W + 2] = height[i & 1], (*to)[PAINT_W + 2] = height[~i & 1];
        for (int y = 1; y <= p->h; y++)
            for (int x = 1; x <= p->w; x++)
                if (in[y - 1][x - 1]) to[y][x] = (from[y - 1][x] + from[y + 1][x] + from[y][x - 1] + from[y][x + 1]) / 4 + .25;
    }
    double (*top)[PAINT_W + 2] = height[rounds & 1];
    for (int y = 1; y <= p->h; y++)
        for (int x = 1; x <= p->w; x++) {
            if (!in[y - 1][x - 1]) continue;
            const double across = (sqrt(top[y][x + 1] * 2) - sqrt(top[y][x - 1] * 2)) / 2, down = (sqrt(top[y + 1][x] * 2) - sqrt(top[y - 1][x] * 2)) / 2;
            out[y - 1][x - 1] = (across * .55 + down * .62 + .56) / sqrt(across * across + down * down + 1);
        }
}

double paint_texture(Texture kind, int x, int y, int w) {
    switch (kind) {
    case T_FOLD: {
        const double s = sin(x * 1.35 + sin(y * .21) * 1.4 + (x - (w - 1) / 2.0) * y * .006);
        return s > .55 ? .16 : s < -.5 ? -.24 : 0;
    }
    case T_PLEAT: {
        const double s = sin(x * 1.25 + y * .06);
        return s > .8 ? .22 : s < -.9 ? -.5 : 0;
    }
    case T_HAIR: {
        const double s = sin(x * 2.1 + y * .35);
        return s > .5 ? .25 : s < -.4 ? -.2 : 0;
    }
    case T_FUR: { /* tufts here and there, dark below and light above */
        const int row = y / 5, at = x + row * 5 + row * row % 4, u = at % 9, v = y % 5, off = u > 3 ? u - 3 : 3 - u;
        if ((row * 7 + at / 9 * 5) % 3 == 0 || off >= 3) return 0;
        return v == 4 - off ? -.2 : v == 3 - off && u < 4 ? .13 : 0;
    }
    case T_SCALE: {
        const int u = (x + y / 3 % 2 * 2) % 4;
        return y % 3 == 2 || u == 3 ? -.2 : y % 3 == 0 && u == 1 ? .14 : 0;
    }
    case T_BAND: return y % 4 == 3 ? -.26 : y % 4 == 0 ? .12 : 0;
    default: return 0;
    }
}

typedef struct { uint8_t x, y; } Dot;

/* Finds the dots of one color that hang together, corners included, from one of them. */
static int take_piece(const Picture *p, bool done[PAINT_H][PAINT_W], int x, int y, Dot piece[PAINT_H * PAINT_W]) {
    const int color = p->dot[y][x];
    int count = 1;
    piece[0] = (Dot){ (uint8_t)x, (uint8_t)y };
    done[y][x] = true;
    for (int i = 0; i < count; i++)
        for (int n = 0; n < 9; n++) {
            const int nx = piece[i].x + n % 3 - 1, ny = piece[i].y + n / 3 - 1;
            if (dot(p, nx, ny) != color || done[ny][nx]) continue;
            done[ny][nx] = true;
            piece[count++] = (Dot){ (uint8_t)nx, (uint8_t)ny };
        }
    return count;
}

static const int8_t NEXT[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

/* A dot unlike all four beside it takes their middle shade. */
static void smooth(const Picture *p, int color, int shades, uint8_t shade[PAINT_H][PAINT_W]) {
    static uint8_t before[PAINT_H][PAINT_W];
    for (int i = 0; i < shades * 2; i++) {
        memcpy(before, shade, sizeof before);
        for (int y = 0; y < p->h; y++)
            for (int x = 0; x < p->w; x++) {
                if (p->dot[y][x] != color || before[y][x] != i % shades) continue;
                int count = 0, sum = 0;
                bool alone = true;
                for (int n = 0; n < 4; n++) {
                    const int nx = x + NEXT[n][0], ny = y + NEXT[n][1];
                    if (dot(p, nx, ny) != color) continue;
                    count++;
                    sum += before[ny][nx];
                    alone = alone && before[ny][nx] != before[y][x];
                }
                if (alone && count > 1) shade[y][x] = (uint8_t)rint((double)sum / count);
            }
    }
}

static void paint_area(const Picture *p, const Recipe *r, int color, const Area *a, Light all, Picture *to) {
    static Light own;
    static uint8_t shade[PAINT_H][PAINT_W];
    static bool done[PAINT_H][PAINT_W], tiny[PAINT_H][PAINT_W];
    static Dot piece[PAINT_H * PAINT_W];
    const int shades = (int)strlen(a->colors);
    const bool dark = a->colors[0] == '7';
    int total = 0;
    paint_light(p, color, own);
    memset(done, 0, sizeof done);
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) {
            if (p->dot[y][x] != color) continue;
            total++;
            const int above = dot(p, x, y - 1), left = dot(p, x - 1, y);
            const bool shaded = (above && above != color) || (left && left != color);
            const double light = r->whole * all[y][x] + (1 - r->whole) * own[y][x] + a->light + paint_texture(a->texture, x, y, p->w) - (shaded ? .13 : 0);
            const int s = (int)(light * 1.15 * shades);
            shade[y][x] = (uint8_t)(s < 0 ? 0 : s >= shades ? shades - 1 : s);
        }
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) {
            if (p->dot[y][x] != color || done[y][x]) continue;
            const int size = take_piece(p, done, x, y, piece);
            const bool is_small = size <= r->small, inside = a->texture == T_FUR && dark && size < total * .2; /* such as a mouth */
            for (int i = 0; i < size; i++) {
                tiny[piece[i].y][piece[i].x] = is_small;
                if (is_small || inside) shade[piece[i].y][piece[i].x] = (uint8_t)(dark ? 0 : shades - 1);
            }
        }
    if (a->texture == T_NONE) smooth(p, color, shades, shade);
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) {
            if (p->dot[y][x] != color) continue;
            const bool edge = !dot(p, x + 1, y) || !dot(p, x, y + 1);
            const bool rim = edge && shades > 1 && !tiny[y][x] && r->rim && r->rim_colors >> color & 1;
            to->dot[y][x] = rim ? r->rim : (uint8_t)(a->colors[shade[y][x]] - '0');
        }
}

void enemy_paint(int kind, bool dungeon, const Picture *from, Picture *to) {
    static Light all;
    const Recipe *r = recipe(kind);
    bool used[AREAS] = { false };
    memset(to, 0, sizeof *to);
    to->w = from->w;
    to->h = from->h;
    for (int y = 0; y < from->h; y++)
        for (int x = 0; x < from->w; x++) used[from->dot[y][x]] = true;
    paint_light(from, 0, all);
    for (int color = 1; color < AREAS; color++) {
        if (!used[color]) continue;
        Area a = r->area[color].colors ? r->area[color] : others[color];
        if (dungeon && r->area[COLOR_2].colors) {
            if (color == COLOR_2) a = (Area){ "1223", -.06, a.texture };
            if (color == TAN_2) a = (Area){ "899", .1, a.texture };
        }
        paint_area(from, r, color, &a, all, to);
    }
}
