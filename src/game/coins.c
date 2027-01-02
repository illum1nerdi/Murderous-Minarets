#include "coins.h"

#include "camera.h"
#include "enemies.h"
#include "game.h"
#include "render.h"

#include <stdlib.h>

const uint8_t coin_value[COIN_VALUES] = { 1, 5, 10, 25, 50 };
/* By an enemy's full health: how likely each coin is, and a heart, two and three, both in
 * percent. The first coin that isn't 0 is the least it can leave. */
const DropClass drop_class[DROP_CLASSES] = {
    { .health = 0, .coins = { 80, 15, 4, 1, 0 }, .hearts = { 94, 5, 1 } },
    { .health = 20, .coins = { 50, 38, 9, 2, 1 }, .hearts = { 85, 12, 3 } },
    { .health = 40, .coins = { 0, 75, 19, 5, 1 }, .hearts = { 70, 23, 7 } },
    { .health = 60, .coins = { 0, 0, 75, 20, 5 }, .hearts = { 55, 30, 15 } },
    { .health = 100, .coins = { 0, 0, 50, 35, 15 }, .hearts = { 35, 40, 25 } },
    { .health = 150, .coins = { 0, 0, 0, 70, 30 }, .hearts = { 20, 40, 40 } },
};
/* With at least this much of his most health left, in percent, they leave hearts this often. */
static const struct { uint8_t left, chance; } heart_need[] = { { 75, 25 }, { 50, 30 }, { 25, 40 }, { 0, 55 } };
const Shower boss_shower = { .odds = { 0, 0, 1, 1, 1 }, .fewest = 5, .most = 10 };
const Shower chest_shower = { .odds = { 0, 60, 25, 12, 3 }, .fewest = 5, .most = SHOWER_MOST, .alike = true };

int coin_index(int value) {
    int i = COIN_VALUES - 1;
    while (i > 0 && coin_value[i] > value) i--;
    return i;
}

enum { FLIGHT = 48, LAST_STEPS = 240, VERY_FAR = 1 << 20 };

static unsigned next(uint32_t *seed) {
    *seed = *seed * 1103515245u + 12345u;
    return *seed >> 16;
}

/* Where he can walk to from where he is, by the tile of his lower half's upper left corner:
 * he stands on the four tiles that begin 8 pixels below. */
enum { GROUND_COLS = WIDE_MOST / 8 + 1 };
typedef struct {
    int left; /* the column in at[row][0]: a wide picture begins left of 0 */
    bool at[SCREEN_ROWS][GROUND_COLS];
} Ground;

static bool is_ground(const Ground *ground, int row, int col) {
    const int i = col - ground->left;
    return row >= 0 && row < SCREEN_ROWS && i >= 0 && i < GROUND_COLS && ground->at[row][i];
}

/* A doorway too, which he can walk through. */
static bool is_floor(const Game *g, int row, int col) {
    for (int i = 0; i < 4; i++) {
        const Cell at = game_cell(g, (col + (i & 1)) * 8, (row + 1 + (i >> 1)) * 8);
        const int t = g->room.terrain[g->room.tile[at.row][at.col]];
        if (t != TERRAIN_FLOOR && t != TERRAIN_SLOW && t != TERRAIN_DOORWAY) return false;
    }
    return true;
}

/* Whether what lies there has all of its picture on the floor. In a view that is scrolled by part of a
 * tile it reaches into a third column or row, which is_floor doesn't see. */
static bool fits(const Game *g, int row, int col) {
    for (int i = 0; i < 9; i++) {
        const Cell at = game_cell(g, col * 8 + (i % 3 * 15 + 1) / 2, (row + 1) * 8 + (i / 3 * 15 + 1) / 2);
        const int t = g->room.terrain[g->room.tile[at.row][at.col]];
        if (t != TERRAIN_FLOOR && t != TERRAIN_SLOW) return false;
    }
    return true;
}

static void find_ground(const Game *g, Ground *ground) {
    enum { TOP = 4, BOTTOM = STATUS_TOP / 8 - 2 };
    /* All the columns in sight but the outermost, for something two columns wide. */
    const int begin = (sight_left(g) + 7) >> 3, count = (sight_right(g) >> 3) - begin - 1;
    bool floor[SCREEN_ROWS][GROUND_COLS] = { { false } };
    *ground = (Ground){ .left = begin };
    for (int row = TOP; row < BOTTOM; row++)
        for (int i = 1; i < count - 1; i++) {
            floor[row][i] = is_floor(g, row, begin + i);
            const int down = row - g->y / 8, right = begin + i - g->x / 8;
            ground->at[row][i] = floor[row][i] && down >= -1 && down <= 1 && right >= -1 && right <= 1;
        }
    for (bool more = true; more;) {
        more = false;
        for (int row = TOP; row < BOTTOM; row++)
            for (int i = 1; i < count - 1; i++) {
                bool (*at)[GROUND_COLS] = ground->at;
                if (at[row][i] || !floor[row][i] || !(at[row][i - 1] || at[row][i + 1] || at[row - 1][i] || at[row + 1][i])) continue;
                at[row][i] = more = true;
            }
    }
    for (int row = TOP; row < BOTTOM; row++)
        for (int i = 1; i < count - 1; i++) ground->at[row][i] &= fits(g, row, begin + i);
}

static int height(int left) { return left * (FLIGHT - left) / 9; }

static bool is_taken(const Game *g, int count, int x, int y) {
    for (int i = HEART_SLOT; i <= SHOT_SLOT; i++) { /* a dungeon's or a boss's */
        const Enemy *heart = &g->enemy[i];
        if (heart->built && heart->type == KIND_HEART && abs(heart->x - x) < 16 && abs(heart->y - y) < 16) return true;
    }
    for (int i = 0; i < count; i++) {
        const int dx = g->coin[i].to_x - x, dy = g->coin[i].to_y - y;
        if (dx > -16 && dx < 16 && dy > -16 && dy < 16) return true;
    }
    return false;
}

/* Near the place they fly from if there is room, else anywhere. */
static void pick_ground(Game *g, const Ground *ground, int i, int x, int y, uint32_t *seed) {
    enum { TRIES = 400, NEAR_TRIES = 100, REACH = 16 };
    Coin *c = &g->coin[i];
    c->to_x = g->x;
    c->to_y = g->y;
    for (int n = 0; n < TRIES; n++) {
        int col = (int)(next(seed) % SCREEN_COLS), row = (int)(next(seed) % (STATUS_TOP / 8));
        if (n < NEAR_TRIES) {
            col = x / 8 + col % REACH - REACH / 2;
            row = y / 8 + row % REACH - REACH / 2;
        }
        if (col < 0 || col >= SCREEN_COLS || row < 0 || row >= SCREEN_ROWS || !is_ground(ground, row, col)) continue;
        c->to_x = (uint8_t)(col * 8);
        c->to_y = (uint8_t)(row * 8);
        if (!is_taken(g, i, c->to_x, c->to_y)) return;
    }
}

void coins_ground(const Game *g, int *x, int *y) {
    Ground ground;
    find_ground(g, &ground);
    int best = VERY_FAR, to_x = g->x, to_y = g->y;
    for (int row = 0; row < SCREEN_ROWS; row++)
        for (int col = ground.left; col < ground.left + GROUND_COLS; col++) {
            const int dx = col * 8 - *x, dy = row * 8 - *y, far = dx * dx + dy * dy;
            if (!is_ground(&ground, row, col) || far >= best) continue;
            best = far;
            to_x = col * 8;
            to_y = row * 8;
        }
    *x = to_x;
    *y = to_y;
}

/* Which of these it is, each as likely as its number says against the others. */
static int roll(const uint8_t odds[], int count, uint32_t *seed) {
    unsigned all = 0;
    for (int i = 0; i < count; i++) all += odds[i];
    unsigned pick = next(seed) % all;
    int i = 0;
    while (pick >= odds[i]) pick -= odds[i++];
    return i;
}

static uint8_t roll_value(const Shower *shower, uint32_t *seed) {
    return coin_value[roll(shower->odds, COIN_VALUES, seed)];
}

static const DropClass *roll_class(const Game *g, int slot, int health, uint32_t *seed) {
    int class = DROP_CLASSES - 1;
    while (health < drop_class[class].health) class--;
    *seed = g->seed + (uint32_t)slot * 0x9E3779B9u + g->clock;
    next(seed);
    return &drop_class[class];
}

uint8_t coin_of_enemy(const Game *g, int slot, int health) {
    uint32_t seed;
    const DropClass *class = roll_class(g, slot, health, &seed);
    return coin_value[roll(class->coins, COIN_VALUES, &seed)];
}

uint8_t heart_of_enemy(const Game *g, int slot, int health) {
    static const uint8_t drops[HEARTS_MOST] = { DROP_HEART, DROP_TWO_HEARTS, DROP_THREE_HEARTS };
    uint32_t seed;
    const DropClass *class = roll_class(g, slot, health, &seed);
    return drops[roll(class->hearts, HEARTS_MOST, &seed)];
}

int heart_chance(const Game *g) {
    int i = 0;
    while (g->hp * 100 < heart_need[i].left * g->hp_max) i++;
    return heart_need[i].chance;
}

bool leaves_heart(const Game *g, int slot) {
    /* Mixed well, so that it says nothing about which coin or how many hearts come next. */
    uint32_t mix = g->seed + (uint32_t)slot * 0x9E3779B9u;
    mix = (mix ^ mix >> 16) * 0x85EBCA6Bu;
    mix = (mix ^ mix >> 13) * 0xC2B2AE35u;
    mix ^= mix >> 16;
    return (int)(mix % 100) < heart_chance(g);
}

void coins_shower(Game *g, int x, int y, const Shower *shower) {
    uint32_t seed = g->roll | (uint32_t)g->clock << 8 | (uint32_t)g->x << 16 | (uint32_t)g->y << 24;
    Ground ground;
    find_ground(g, &ground);
    const int count = shower->fewest + (int)(next(&seed) % (unsigned)(shower->most - shower->fewest + 1));
    const uint8_t value = roll_value(shower, &seed);
    for (int i = 0; i < SHOWER_MOST; i++) g->coin[i].value = 0;
    for (int i = 0; i < count; i++) {
        g->coin[i] = (Coin){ .value = shower->alike ? value : roll_value(shower, &seed), .x = (uint8_t)x, .y = (uint8_t)y, .flight = FLIGHT };
        pick_ground(g, &ground, i, x, y, &seed);
    }
}

bool coins_boss_place(const Game *g, int *x, int *y) {
    int count = 0, sum_x = 0, sum_y = 0;
    for (int i = 0; i < BOSS_PARTS; i++) {
        const Enemy *e = &g->enemy[i];
        if (!e->built || e->hidden || is_boss_shot(e->type)) continue;
        sum_x += e->view_x;
        sum_y += e->view_y;
        count++;
    }
    if (!count) return false;
    *x = sum_x / count;
    *y = sum_y / count;
    return true;
}

void coins_from_boss(Game *g) {
    int x = g->x, y = g->y;
    coins_boss_place(g, &x, &y);
    for (int i = 1; i < ENEMY_MAX; i++) g->enemy[i].built = false;
    coins_shower(g, x, y, &boss_shower);
}

void coins_gain(Game *g, int value) {
    g->coins = (uint16_t)(g->coins + value < coins_most(g) ? g->coins + value : coins_most(g));
    if (change_on(g, CHANGE_COIN_SOUND)) g->coins_heard++;
    else g->effect = SOUND_COIN;
}

void coins_touch(Game *g) {
    enum { TOUCH = 12 };
    if (g->hurt) return;
    for (int i = 0; i < SHOWER_MOST; i++) {
        Coin *c = &g->coin[i];
        const int dx = c->x - g->x, dy = c->y - g->y;
        if (!c->value || c->flight || dx <= -TOUCH || dx >= TOUCH || dy <= -TOUCH || dy >= TOUCH) continue;
        coins_gain(g, c->value);
        c->value = 0;
    }
}

void coins_move(Game *g) {
    const bool leads_on = g->room.id >= ROOM_LAST_BOSSES && g->room.id <= ROOM_LAST;
    for (int i = 0; i < SHOWER_MOST; i++) {
        Coin *c = &g->coin[i];
        if (!c->value) continue;
        if (c->flight) {
            const int left = c->flight--, ground = c->y + height(left);
            const int y = ground + (c->to_y - ground) / left - height(left - 1);
            c->x = (uint8_t)(c->x + (c->to_x - c->x) / left);
            c->y = c->flight ? (uint8_t)(y > 0 ? y : 0) : c->to_y;
        } else if (leads_on && (g->clock & 1) && ++c->age == LAST_STEPS) {
            c->value = 0;
        }
    }
}

bool coins_lie_about(const Game *g) {
    for (int i = 0; i < SHOWER_MOST; i++) if (g->coin[i].value) return true;
    return false;
}
