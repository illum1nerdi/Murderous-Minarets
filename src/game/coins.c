#include "coins.h"

#include "game.h"

const uint8_t coin_value[COIN_VALUES] = { 1, 5, 10, 25, 50 };
const CoinOdds boss_coins = { 0, 0, 1, 1, 1 };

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

/* A coin of a shower: x and y are its place in the air, */
enum { FLIGHT = 48, ALL_COINS = 10, FEWEST = 5, FIRST_SLOT = 1, LAST_STEPS = 240 };
/* heading and timer the place it comes down at, and stage the steps until then. */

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

static bool is_taken(const Game *g, int slot, int x, int y) {
    for (int i = FIRST_SLOT; i < slot; i++) {
        const int dx = g->enemy[i].heading - x, dy = g->enemy[i].timer - y;
        if (dx > -16 && dx < 16 && dy > -16 && dy < 16) return true;
    }
    return false;
}

/* Near the place they fly from if there is room, else anywhere. */
static void pick_ground(Game *g, const Ground *ground, int slot, int x, int y, uint32_t *seed) {
    enum { TRIES = 200, NEAR_TRIES = 60, REACH = 16 };
    Enemy *e = &g->enemy[slot];
    e->heading = g->x;
    e->timer = g->y;
    for (int i = 0; i < TRIES; i++) {
        int col = (int)(next(seed) % SCREEN_COLS), row = (int)(next(seed) % (STATUS_TOP / 8));
        if (i < NEAR_TRIES) {
            col = x / 8 + col % REACH - REACH / 2;
            row = y / 8 + row % REACH - REACH / 2;
        }
        if (col < 0 || col >= SCREEN_COLS || row < 0 || row >= SCREEN_ROWS || !(ground->row[row] >> col & 1)) continue;
        e->heading = (uint8_t)(col * 8);
        e->timer = (uint8_t)(row * 8);
        if (!is_taken(g, slot, e->heading, e->timer)) return;
    }
}

void coins_shower(Game *g, int x, int y, const CoinOdds odds) {
    uint32_t seed = g->roll | (uint32_t)g->clock << 8 | (uint32_t)g->x << 16 | (uint32_t)g->y << 24;
    const Ground ground = find_ground(g);
    const int count = FEWEST + (int)(next(&seed) % (ALL_COINS - FEWEST + 1));
    int all = 0;
    for (int i = 0; i < COIN_VALUES; i++) all += odds[i];
    for (int i = FIRST_SLOT; i < ENEMY_MAX; i++) g->enemy[i].built = false;
    for (int slot = FIRST_SLOT; slot < FIRST_SLOT + count; slot++) {
        int value = 0;
        for (int pick = (int)(next(&seed) % (unsigned)all); pick >= odds[value]; value++) pick -= odds[value];
        g->enemy[slot] = (Enemy){ .type = KIND_COIN, .built = true, .slain = true, .drop = coin_value[value], .stage = FLIGHT,
                                  .x = (uint8_t)x, .y = (uint8_t)y, .view_x = (uint8_t)x, .view_y = (uint8_t)y, .twin = -1, .body = -1 };
        pick_ground(g, &ground, slot, x, y, &seed);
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
    if (count) coins_shower(g, x / count, y / count, boss_coins);
    else coins_shower(g, g->x, g->y, boss_coins);
}

void coins_step(Game *g, int slot) {
    Enemy *e = &g->enemy[slot];
    if (e->stage) {
        const int left = e->stage--, ground = e->y + height(left);
        const int next_ground = ground + (e->timer - ground) / left, y = next_ground - height(left - 1);
        e->x = (uint8_t)(e->x + (e->heading - e->x) / left);
        e->y = (uint8_t)(y > 0 ? y : 0);
        if (!e->stage) e->y = e->timer;
    } else if (g->room.id >= ROOM_LAST_BOSSES && g->room.id <= ROOM_LAST && (g->clock & 1) && ++e->remains == LAST_STEPS) {
        e->built = false;
    }
}

bool coins_lie_about(const Game *g) {
    for (int i = 0; i < ENEMY_MAX; i++)
        if (g->enemy[i].built && g->enemy[i].type == KIND_COIN && !g->enemy[i].gone) return true;
    return false;
}
