#include "game.h"

/* Tables in the original's code bank. A boss's plan is a list of phases, each of which
 * picks 16 steps from a list of moves. */
enum { MOVES = 0xC832, MOVES_ALL = 0xCD0C, PHASE_LENGTH = 16 };
enum { OUT = 0xF0, LEFT_EDGE = 0x10, RIGHT_EDGE = 0xC8 };

static uint8_t table(const Rom *rom, int at, int i) {
    return rom_byte(rom, 0, (unsigned)(at + i));
}

bool is_boss(int type) {
    return type == 0x2D || type == 0x31 || type == 0x33 || type == 0x35 || type == 0x37 || type == 0x38 ||
           type == 0x43 || type == 0x44 || type == 0x45 || type == 0x54;
}

bool is_boss_shot(int type) { return type == 0x32 || type == 0x34 || type == 0x36 || type == 0x39; }

void boss_enter(Game *g) {
    g->boss = (Boss){ .swing_x = 40, .swing_y = 40 };
    for (int i = 0; i < BOSS_PARTS; i++) {
        g->boss.home_x[i] = g->enemy[i].x;
        g->boss.home_y[i] = g->enemy[i].y;
    }
}

static void circle(Boss *b, int slowness) {
    b->swing_x = (int8_t)(b->swing_x - (b->swing_y >> slowness));
    b->swing_y = (int8_t)(b->swing_y + (b->swing_x >> slowness));
}

static void show(Game *g, const Rom *rom, int first, int count, int frames) {
    for (int i = 0; i < count; i++) g->enemy[first + i].frame = table(rom, frames, i);
}

static void step(Boss *b) {
    if (++b->step < PHASE_LENGTH) return;
    b->step = 0;
    b->phase++;
}

static int plan(const Game *g, const Rom *rom, int phases, int phase, int moves) {
    return table(rom, moves, table(rom, phases, phase) + g->boss.step);
}

static void shift(Boss *b, int first, int count, int dx, int dy) {
    for (int i = first; i < first + count && i < BOSS_PARTS; i++) {
        b->home_x[i] += (uint8_t)dx;
        b->home_y[i] += (uint8_t)dy;
    }
}

static void put_home(Game *g, int first, int end) {
    for (int i = first; i < end; i++) {
        g->enemy[i].x = g->boss.home_x[i];
        g->enemy[i].y = g->boss.home_y[i];
    }
}

static void put_circling(Game *g, int count) {
    for (int i = 0; i < count; i++) {
        g->enemy[i].x = (uint8_t)(g->boss.home_x[i] + g->boss.swing_x);
        g->enemy[i].y = (uint8_t)(g->boss.home_y[i] + g->boss.swing_y);
    }
}

/* Each part takes the place of the one before it. */
static void trail(Game *g, int last) {
    for (int i = last; i > 0; i--) {
        g->enemy[i].x = g->enemy[i - 1].x;
        g->enemy[i].y = g->enemy[i - 1].y;
    }
}

/* Its timer turns the creature around between two lines. */
static void turn(Enemy *e, int left, int right) {
    if (e->x < left) e->timer = 0;
    else if (e->x >= right) e->timer = 1;
}

/* Swings around as a whole. */
static void move_swinger(Game *g, const Rom *rom) {
    static const int8_t dx[5] = { 0, 1, -1, 0, 0 }, dy[5] = { 0, 0, 0, -1, 1 };
    enum { PARTS = 9 };
    Boss *b = &g->boss;
    circle(b, 4);
    show(g, rom, 0, PARTS, g->clock & 4 ? 0xC809 : 0xC800);
    if ((g->clock & 1) == 0) step(b);
    const int way = plan(g, rom, 0xC812, b->phase & 0x1F, MOVES);
    if (way < 5) shift(b, 0, PARTS, dx[way], dy[way]);
    put_circling(g, PARTS);
}

/* A body that paces, and one part that circles it. */
static void move_juggler(Game *g, const Rom *rom) {
    static const int8_t dx[3] = { 0, 1, -1 };
    enum { PARTS = 10 };
    Boss *b = &g->boss;
    circle(b, 4);
    show(g, rom, 0, PARTS, g->clock & 0x10 ? 0xCC02 : 0xCBF8);
    if ((g->clock & 1) == 0) step(b);
    const int way = plan(g, rom, 0xCC0C, b->phase & 0x3F, MOVES);
    if (way < 3) shift(b, 0, PARTS, dx[way], 0);
    put_circling(g, 1);
    put_home(g, 1, PARTS);
}

/* These two use the same list of moves: right, left, up, down, none. */
static const int8_t ALL_X[5] = { 1, -1, 0, 0, 0 }, ALL_Y[5] = { 0, 0, -1, 1, 0 };

static void move_two_fists(Game *g, const Rom *rom) {
    enum { PARTS = 8 };
    Boss *b = &g->boss;
    circle(b, 4);
    static const uint16_t frames[4] = { 0xCCF4, 0xCCFC, 0xCCEC, 0xCCFC };
    show(g, rom, 0, PARTS, frames[g->clock >> 2 & 3]);
    step(b);
    const int way = plan(g, rom, 0xCD04, (b->phase & 0x1F) >> 2, MOVES_ALL);
    if (way < 5) shift(b, 0, PARTS, ALL_X[way], ALL_Y[way]);
    put_circling(g, 2);
    put_home(g, 2, PARTS);
}

static void move_pendulum(Game *g, const Rom *rom) {
    enum { PARTS = 10, HANGS = 0x21 };
    Boss *b = &g->boss;
    circle(b, 3);
    show(g, rom, 0, PARTS, 0xCF43 + (g->clock & 0x20 ? 0 : PARTS));
    step(b);
    const int way = plan(g, rom, 0xCF57, b->phase & 0x3F, MOVES_ALL);
    if (way < 5) shift(b, 0, PARTS, ALL_X[way], ALL_Y[way]);
    g->enemy[0].x = (uint8_t)(b->home_x[0] + b->swing_x);
    g->enemy[0].y = (uint8_t)(b->home_y[0] + HANGS);
    put_home(g, 1, PARTS + !change_on(g, CHANGE_PENDULUM)); /* there the first shot, too, so that it never leaves the corner */
}

/* Paces from side to side in one piece. */
static void move_block(Game *g, const Rom *rom) {
    static const int8_t dx[3] = { 0, 1, -1 };
    static const uint8_t frames[4] = { 0, 18, 9, 18 };
    enum { PARTS = 9 };
    Boss *b = &g->boss;
    circle(b, 4);
    show(g, rom, 0, PARTS, 0xCE06 + frames[g->clock >> 5 & 3]);
    step(b);
    const int way = plan(g, rom, 0xCE21, (b->phase & 0x0F) >> 2, MOVES);
    if (way < 3) shift(b, 0, PARTS, dx[way], 0);
    put_home(g, 0, PARTS);
}

/* Keeps above the prince. */
static void move_stalker(Game *g, const Rom *rom) {
    enum { PARTS = 12 };
    show(g, rom, 0, PARTS, g->clock & 8 ? 0xCEC7 : 0xCEBB);
    if ((g->clock & 3) == 0) {
        const uint8_t x = g->enemy[0].view_x;
        if (x < g->x && x < 0xC0) shift(&g->boss, 0, PARTS, 1, 0);
        if (x > g->x && x >= 0x18) shift(&g->boss, 0, PARTS, -1, 0);
    }
    put_home(g, 0, PARTS);
}

/* A snake: the head leads, and the rest follows in its track. */
static void move_snake(Game *g, const Rom *rom, bool slow) {
    static const int8_t dy[3] = { 0, -1, 1 };
    enum { PARTS = 10 };
    Boss *b = &g->boss;
    Enemy *head = &g->enemy[0];
    circle(b, 4);
    show(g, rom, 0, PARTS, 0xD050 + (g->clock & 0x20 ? 0 : PARTS));
    step(b);
    const int way = plan(g, rom, 0xD064, b->phase & 0x3F, MOVES);
    if (way < 3) shift(b, 0, PARTS, 0, dy[way]);
    head->y = (uint8_t)(b->home_y[0] + (slow ? 0 : b->swing_y));
    turn(head, 0x08, 0xE8);
    b->home_x[0] += head->timer ? -1 : 1;
    head->x = b->home_x[0];
    if ((g->clock & (slow ? 7 : 3)) == 0) trail(g, PARTS);
}

/* Two figures of nine parts that mirror each other. */
static void move_pair(Game *g, const Rom *rom) {
    static const int8_t dy[3] = { 0, -1, 1 };
    enum { PARTS = 9, FRAMES = 0xD2DD, EYES = 0xD4CE, WINK = 0xD500, WINK_LENGTH = 16, FIRST_EYE = 7, FIRST_WINK = 4 };
    Boss *b = &g->boss;
    Enemy *e = g->enemy;
    if ((g->clock & 1) == 0) circle(b, 4);
    const int frames = FRAMES + (g->clock & 0x20 ? 0 : PARTS);
    step(b);
    static const uint16_t plans[2] = { 0xD408, 0xD2EF };
    for (int half = 0; half < 2; half++) {
        const int first = half * PARTS;
        show(g, rom, first, PARTS, frames);
        const int way = plan(g, rom, plans[half], b->phase & 0x3F, MOVES);
        if (way < 3) shift(b, first, PARTS, 0, dy[way]);
        for (int i = first; i < first + PARTS; i++) {
            e[i].x = (uint8_t)(b->home_x[i] + (half ? -b->swing_x : b->swing_x));
            e[i].y = b->home_y[i];
        }
        turn(&e[first], LEFT_EDGE, RIGHT_EDGE);
        shift(b, first, PARTS, e[first].timer ? -1 : 1, 0);
    }
    e[FIRST_EYE].frame = e[FIRST_EYE + PARTS].frame = table(rom, EYES, g->clock >> 5 & 3);
    if (b->twinkle == 0) {
        if ((g->roll & 0x7F) == 0) b->twinkle = 1;
    } else if (b->twinkle == WINK_LENGTH) {
        b->twinkle = 0;
    } else {
        e[FIRST_WINK].frame = e[FIRST_WINK + PARTS].frame = table(rom, WINK, b->twinkle++);
    }
}

/* The last one: he comes after the prince, with a trail of nothing circling around him. */
static void move_lord(Game *g, const Rom *rom) {
    enum { PARTS = 14, BODY = 10, CORNER = 13, STILL = 0, UP, DOWN, RIGHT, LEFT };
    static const uint8_t frames[4] = { PARTS, PARTS * 2, 0, PARTS * 2 };
    Boss *b = &g->boss;
    Enemy *e = g->enemy;
    circle(b, 3);
    show(g, rom, 0, PARTS, 0xD176 + frames[g->clock >> 4 & 3]);
    const uint8_t x = e[BODY].x;
    if (e->timer == UP) shift(b, 0, 16, 0, -1);
    if (e->timer == DOWN) shift(b, 0, 16, 0, 1);
    if (e->timer == RIGHT && x < 0xB0) shift(b, 0, 16, 1, 0);
    if (e->timer == LEFT && x >= 0x20) shift(b, 0, 16, -1, 0);
    put_circling(g, 1);
    if ((g->clock & 0x1F) == 0) e->timer = e[CORNER].x == g->x ? STILL : e[CORNER].x > g->x ? LEFT : RIGHT;
    if ((g->clock & 0x1F) == 0x0F) e->timer = e[CORNER].y == g->y ? STILL : e[CORNER].y > g->y ? UP : DOWN;
    if ((g->clock & 7) == 0) trail(g, BODY);
    put_home(g, BODY, PARTS);
}

void boss_move(Game *g, const Rom *rom) {
    switch (g->enemy[0].type) {
    case 0x31: move_swinger(g, rom); break;
    case 0x33: move_juggler(g, rom); break;
    case 0x35: move_two_fists(g, rom); break;
    case 0x37: move_block(g, rom); break;
    case 0x38: move_stalker(g, rom); break;
    case 0x44: move_pendulum(g, rom); break;
    case 0x2D: move_snake(g, rom, false); break;
    case 0x45: move_snake(g, rom, true); break;
    case 0x54: move_pair(g, rom); break;
    case 0x43: move_lord(g, rom); break;
    default: break;
    }
}

/* It waits its turn, starts from the boss, and rises and falls in one of 16 arcs. */
void boss_shot_move(Game *g, const Rom *rom, int slot) {
    enum { WAITING, READY, THROWN, SHOT_HP = 16 };
    enum { ARCS = 0xCA59, HIGH = 0xCB40, LOW = 0xCB50, FRAMES = 0xCB1C };
    /* How each arc drifts to the side: which way, and for how long. */
    static const struct { int8_t way; uint8_t until; } drift[16] = {
        { 1, 0x30 }, { 1, 0x20 }, { 1, 0x10 }, { 0, 0 }, { -1, 0x10 }, { -1, 0x20 }, { -1, 0x30 }, { 0, 0 },
        { 1, 0x40 }, { -1, 0x40 }, { 1, 0x50 }, { -1, 0x50 }, { 1, 0x68 }, { -1, 0x68 }, { 0, 0 }, { 0, 0 },
    };
    Enemy *e = &g->enemy[slot];
    if (g->enemy[0].slain) return;
    if (e->slain && change_on(g, CHANGE_BOSS_SHOTS)) { /* there it flies on, and can't be struck again */
        if (!e->gone) return;
        e->slain = e->gone = false;
        e->hp = SHOT_HP;
        e->worn = 0;
        e->heading = WAITING;
    }
    const bool quick = e->type == 0x36 || e->type == 0x39, high = e->type == 0x36;
    if (e->heading == WAITING && ((slot + 2 + g->roll) & 0x3F) == 0) e->heading = READY;
    if (e->heading == WAITING || e->screen || e->above) {
        e->screen = e->above = e->timer = e->heading = 0;
        e->x = e->y = OUT;
        return;
    }
    if (e->heading == READY) {
        const Enemy *from = &g->enemy[e->type == 0x34 ? 1 : 0];
        e->timer = table(rom, ARCS, g->roll & (quick ? 15 : 7));
        e->x = from->view_x;
        e->y = from->view_y;
        e->heading = THROWN;
        if (change_on(g, CHANGE_SHOT_PICTURE)) e->frame = table(rom, FRAMES, 0);
        return;
    }
    e->heading++;
    if (quick || (g->clock & 1)) {
        const int arc = e->timer & 15;
        if (e->heading < drift[arc].until) {
            e->x += (uint8_t)drift[arc].way;
            if (e->x == (drift[arc].way > 0 ? 0 : 0xFF)) e->screen = (e->screen + drift[arc].way) & (ROOM_SCREENS - 1);
        }
        const uint8_t fall = table(rom, high ? HIGH : LOW, e->heading), before = e->y;
        if (e->heading < (high ? 0x19 : 0x09)) {
            e->y -= fall;
            if (e->y > before) e->above++;
        } else {
            e->y += fall;
            if (e->y < before) e->above--;
        }
    }
    e->frame = table(rom, FRAMES, g->clock >> 1 & 3);
}
