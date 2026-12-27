#include "coins.h"

#include "game.h"

const uint8_t coin_value[COIN_VALUES] = { 1, 5, 10, 25, 50 };
const Shower boss_shower = { .odds = { 0, 0, 1, 1, 1 }, .fewest = 5, .most = 10 };
const Shower chest_shower = { .odds = { 0, 60, 25, 12, 3 }, .fewest = 5, .most = SHOWER_MOST, .alike = true };

int coin_index(int value) {
    int i = COIN_VALUES - 1;
    while (i > 0 && coin_value[i] > value) i--;
    return i;
}

/* Health and damage together say how strong a kind is. Each class leaves one value or,
 * half as often, the next. */
uint8_t coin_of_enemy(const Game *g, const Rom *rom, int slot, bool dear) {
    static const uint8_t class_from[COIN_VALUES - 2] = { 60, 100, 160 };
    enum { BANK = 2, KIND_DAMAGE = 0xDFA2, KIND_HP = 0xDFF7, KINDS = 0x55 };
    const Enemy *e = &g->enemy[slot];
    const unsigned kind = e->type;
    int class = 0;
    /* Only one part of a large creature is worth more. */
    const bool first = (e->body < 0 || e->body == slot) && (e->twin < 0 || e->twin > slot);
    if (first && kind < KINDS) {
        const int strength = rom_byte(rom, BANK, KIND_DAMAGE + kind) + rom_byte(rom, BANK, KIND_HP + kind);
        while (class < COIN_VALUES - 2 && strength >= class_from[class]) class++;
    }
    return coin_value[class + dear];
}

enum { FLIGHT = 48, LAST_STEPS = 240, VERY_FAR = 1 << 20 };

static unsigned next(uint32_t *seed) {
    *seed = *seed * 1103515245u + 12345u;
    return *seed >> 16;
}

/* Where he can walk to from where he is, by the tile of his lower half's upper left corner:
 * he stands on the four tiles that begin 8 pixels below. */
typedef struct { uint32_t row[SCREEN_ROWS]; } Ground;

static bool is_floor(const Game *g, int row, int col, bool or_doorway) {
    for (int i = 0; i < 4; i++) {
        const Cell at = game_cell(g, (col + (i & 1)) * 8, (row + 1 + (i >> 1)) * 8);
        const int t = g->room.terrain[g->room.tile[at.row][at.col]];
        if (t != TERRAIN_FLOOR && t != TERRAIN_SLOW && !(or_doorway && t == TERRAIN_DOORWAY)) return false;
    }
    return true;
}

static Ground find_ground(const Game *g) {
    enum { TOP = 4, BOTTOM = STATUS_TOP / 8 - 2, LEFT = 1, RIGHT = SCREEN_COLS - 3 };
    uint32_t floor[SCREEN_ROWS] = { 0 };
    Ground ground = { { 0 } };
    for (int row = TOP; row < BOTTOM; row++)
        for (int col = LEFT; col <= RIGHT; col++)
            if (is_floor(g, row, col, true)) floor[row] |= 1u << col;
    for (int row = g->y / 8 - 1; row <= g->y / 8 + 1; row++)
        for (int col = g->x / 8 - 1; col <= g->x / 8 + 1; col++)
            if (row >= TOP && row < BOTTOM && col >= LEFT && col <= RIGHT) ground.row[row] |= floor[row] & 1u << col;
    for (bool more = true; more;) {
        more = false;
        for (int row = TOP; row < BOTTOM; row++) {
            const uint32_t old = ground.row[row];
            ground.row[row] |= floor[row] & (old << 1 | old >> 1 | ground.row[row - 1] | ground.row[row + 1]);
            more |= ground.row[row] != old;
        }
    }
    for (int row = TOP; row < BOTTOM; row++)
        for (int col = LEFT; col <= RIGHT; col++)
            if (!is_floor(g, row, col, false)) ground.row[row] &= ~(1u << col);
    return ground;
}

static int height(int left) { return left * (FLIGHT - left) / 9; }

static bool is_taken(const Game *g, int count, int x, int y) {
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
        if (col < 0 || col >= SCREEN_COLS || row < 0 || row >= SCREEN_ROWS || !(ground->row[row] >> col & 1)) continue;
        c->to_x = (uint8_t)(col * 8);
        c->to_y = (uint8_t)(row * 8);
        if (!is_taken(g, i, c->to_x, c->to_y)) return;
    }
}

void coins_ground(const Game *g, int *x, int *y) {
    const Ground ground = find_ground(g);
    int best = VERY_FAR, to_x = g->x, to_y = g->y;
    for (int row = 0; row < SCREEN_ROWS; row++)
        for (int col = 0; col < SCREEN_COLS; col++) {
            const int dx = col * 8 - *x, dy = row * 8 - *y, far = dx * dx + dy * dy;
            if (!(ground.row[row] >> col & 1) || far >= best) continue;
            best = far;
            to_x = col * 8;
            to_y = row * 8;
        }
    *x = to_x;
    *y = to_y;
}

static uint8_t roll_value(const Shower *shower, uint32_t *seed) {
    unsigned all = 0;
    for (int i = 0; i < COIN_VALUES; i++) all += shower->odds[i];
    unsigned pick = next(seed) % all;
    int i = 0;
    while (pick >= shower->odds[i]) pick -= shower->odds[i++];
    return coin_value[i];
}

void coins_shower(Game *g, int x, int y, const Shower *shower) {
    uint32_t seed = g->roll | (uint32_t)g->clock << 8 | (uint32_t)g->x << 16 | (uint32_t)g->y << 24;
    const Ground ground = find_ground(g);
    const int count = shower->fewest + (int)(next(&seed) % (unsigned)(shower->most - shower->fewest + 1));
    const uint8_t value = roll_value(shower, &seed);
    for (int i = 0; i < SHOWER_MOST; i++) g->coin[i].value = 0;
    for (int i = 0; i < count; i++) {
        g->coin[i] = (Coin){ .value = shower->alike ? value : roll_value(shower, &seed), .x = (uint8_t)x, .y = (uint8_t)y, .flight = FLIGHT };
        pick_ground(g, &ground, i, x, y, &seed);
    }
}

void coins_from_boss(Game *g) {
    int x = 0, y = 0, count = 0;
    for (int i = 0; i < BOSS_PARTS; i++) {
        const Enemy *e = &g->enemy[i];
        if (!e->built || e->hidden || is_boss_shot(e->type)) continue;
        x += e->view_x;
        y += e->view_y;
        count++;
    }
    for (int i = 1; i < ENEMY_MAX; i++) g->enemy[i].built = false;
    if (count) coins_shower(g, x / count, y / count, &boss_shower);
    else coins_shower(g, g->x, g->y, &boss_shower);
}

void coins_gain(Game *g, int value) {
    g->coins = (uint16_t)(g->coins + value < coins_most(g) ? g->coins + value : coins_most(g));
}

void coins_touch(Game *g) {
    enum { TOUCH = 12 };
    if (g->hurt) return;
    for (int i = 0; i < SHOWER_MOST; i++) {
        Coin *c = &g->coin[i];
        const int dx = c->x - g->x, dy = c->y - g->y;
        if (!c->value || dx <= -TOUCH || dx >= TOUCH || dy <= -TOUCH || dy >= TOUCH) continue;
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
