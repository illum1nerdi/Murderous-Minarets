#include "game.h"
#include "world.h"

/* Tables in the original: a room's list of kinds and starting places, and each
 * kind's damage and health. */
enum {
    BANK_CODE = 0, BANK_PLACES = 1, BANK_KINDS = 2,
    ROOM_KINDS = 0xE0B3, KIND_DAMAGE = 0xDFA2, KIND_HP = 0xDFF7, ROOM_PLACES = 0xD15F,
    FIRST_FRAME = 0x17, KIND_NONE = 0x19, SWORD_STRENGTH = 0xD257, LIST_END = 0xFF, PLACES_END = 0x63
};

/* Motion paths and animation frames, all in the code bank. */
enum {
    WAVE = 0xA9A2, WAVE_LENGTH = 0x36, ARC = 0xAB6A, ARC_LENGTH = 0x40, DRIFT = 0xAC4E,
    TALL_LOWER = 0xB3EB, TALL_UPPER = 0xB3FB, SHOT_FRAMES = 0xBD1E,
    REMAINS = 0x9F67, DROP_ROLL = 0x9FA2, DROP_VALUE = 0x9FB2, DROP_FRAME = 0x9FB6
};

enum { KIND_WORM = 0x1C, WORM_LENGTH = 9 };
enum { OFF_SCREEN = 0xF0, STUN_LENGTH = 0x18, REMAINS_FADE = 0x10, REMAINS_END = 0xF0, HIT_SIZE = 16, COINS_MAX = 250 };
enum { SHOT_DAMAGE = 32, SHOT_ACROSS = 0xB3 /* of 256: how often one going aslant moves */ };
enum { HEART_FRAME = 0xCE, HEART_HP = 10, HEARTS_UNTIL_HP = 200, FIRST_HEART_ROOM = 0x27, LAST_HEART_ROOM = 0x2F };

typedef enum { GO_RIGHT, GO_LEFT, GO_UP, GO_DOWN } Move;

/* Slots 0 and 1 of the original are the swords, and its random rolls add the
 * slot number, so enemy i counts as i + 2. */
static int slot(const Game *g, const Enemy *e) {
    return (int)(e - g->enemy) + 2;
}

static uint8_t table(const Rom *rom, int at, int i) {
    return rom_byte(rom, BANK_CODE, (unsigned)(at + i));
}

static bool is_built(int type) {
    switch (type) {
    case 0x00: case 0x01: case 0x02: case 0x03: case 0x04: case 0x05: case 0x07:
    case 0x0B: case 0x14: case 0x21: case 0x22: case 0x3D: case 0x3F: case 0x46:
        return true;
    default:
        return false;
    }
}

/* These the dungeons have as well. Towers and ledges do too, but there the tall ones'
 * halves and the shot are not in place yet. */
static bool is_built_in_maze(int type) {
    switch (type) {
    case 0x0C: case 0x0E: case 0x0F: case 0x11: case 0x1C: case 0x1D: case 0x1E: case 0x24: case 0x26:
    case 0x27: case 0x2E: case 0x47: case 0x48: case 0x49: case 0x4A: case 0x51:
        return true;
    default:
        return is_built(type);
    }
}

/* Tall enemies are two: the upper half is MAZE_HELPERS_APART further on. */
static bool is_tall(int type) {
    switch (type) {
    case 0x0C: case 0x24: case 0x26: case 0x27: case 0x47: case 0x48: case 0x49: case 0x4A: case 0x51:
        return true;
    default:
        return false;
    }
}

static bool has_heart(const Game *g) {
    return g->room.id >= FIRST_HEART_ROOM && g->room.id <= LAST_HEART_ROOM && g->hp_max < HEARTS_UNTIL_HP
        && !(g->hearts_taken >> g->room.id & 1);
}

static void enter_maze_enemy(Game *g, const Rom *rom, int i, int type, int kind, Spot at) {
    g->enemy[i] = (Enemy){ .type = (uint8_t)type, .built = is_built_in_maze(kind), .x = at.x, .y = at.y, .view_x = at.x, .view_y = at.y,
                           .damage = rom_byte(rom, BANK_KINDS, KIND_DAMAGE + (unsigned)kind),
                           .hp = rom_byte(rom, BANK_KINDS, KIND_HP + (unsigned)kind) };
}

static void enter_maze(Game *g, const Rom *rom) {
    const MazeEnemies all = maze_enemies(rom, g->map.seed, g->map.cell);
    for (int i = 0; i < ENEMY_MAX; i++)
        g->enemy[i] = (Enemy){ .type = KIND_NONE, .frame = FIRST_FRAME, .screen = OFF_SCREEN, .view_y = OFF_SCREEN, .hidden = true };
    for (int i = 0; i < all.count; i++) enter_maze_enemy(g, rom, i, all.type, all.type, all.at[i]);
    for (int i = 0; i < all.helpers; i++)
        enter_maze_enemy(g, rom, (all.helpers_apart ? MAZE_HELPERS_APART : all.count) + i, KIND_PART, all.type, all.helper[i]);
    g->enemy[SHOT_SLOT].type = KIND_SHOT;
    g->enemy[SHOT_SLOT].damage = SHOT_DAMAGE;
    room_load_sprites(&g->room, rom, all.type);
    for (int i = 0; i < 3; i++) g->room.palette[16 + 5 + i] = g->room.palette[16 + 9 + i] = all.colors[i];
}

void enemies_enter(Game *g, const Rom *rom) {
    if (g->room.id == ROOM_MAZE) {
        enter_maze(g, rom);
        return;
    }
    const unsigned kinds = rom_word(rom, BANK_KINDS, ROOM_KINDS + (unsigned)g->room.id * 2);
    const unsigned places = rom_word(rom, BANK_PLACES, ROOM_PLACES + (unsigned)g->room.id * 2);
    bool more_kinds = true, more_places = true;
    for (int i = 0; i < ENEMY_MAX; i++) {
        Enemy *e = &g->enemy[i];
        *e = (Enemy){ .type = KIND_NONE, .frame = FIRST_FRAME, .screen = OFF_SCREEN, .view_y = OFF_SCREEN, .hidden = true };
        /* The list of kinds starts with the sword, and places with both slots of it. */
        const uint8_t type = more_kinds ? rom_byte(rom, BANK_KINDS, kinds + 1 + (unsigned)i) : LIST_END;
        const unsigned place = places + (unsigned)(i + 2) * 5;
        more_kinds = type != LIST_END;
        more_places = more_places && rom_byte(rom, BANK_PLACES, place) != PLACES_END;
        const bool heart = i == HEART_SLOT && has_heart(g);
        if (!more_places || !(more_kinds || heart)) continue;
        e->type = heart ? KIND_HEART : type;
        e->built = (heart || is_built(type)) && g->room.mode == MODE_WIDE; /* tall rooms place them differently */
        e->screen = rom_byte(rom, BANK_PLACES, place);
        e->x = rom_byte(rom, BANK_PLACES, place + 1);
        e->y = rom_byte(rom, BANK_PLACES, place + 3);
        e->timer = rom_byte(rom, BANK_PLACES, place + 4);
        if (heart) {
            e->built = e->timer == KIND_HEART;
            continue;
        }
        e->damage = rom_byte(rom, BANK_KINDS, KIND_DAMAGE + type);
        e->hp = rom_byte(rom, BANK_KINDS, KIND_HP + type);
    }
}

void enemies_clear(Game *g) {
    for (int i = 0; i < ENEMY_MAX; i++) g->enemy[i].built = false;
}

/* Whether two sprites are close enough to hit: within 8 pixels up or left, 7 down or right. */
static bool near(uint8_t a, uint8_t b) {
    return a >= (uint8_t)(b - HIT_SIZE / 2) && a < (uint8_t)(b + HIT_SIZE / 2);
}

static void remove(Enemy *e) {
    e->gone = true;
    e->screen = OFF_SCREEN;
    e->remains = 0;
    e->drop = DROP_NONE;
}

static void pick_up(Game *g, Enemy *e) {
    if (e->drop == DROP_HEART) {
        g->hp += 10;
        if (g->hp > g->hp_max) g->hp = g->hp_max;
    } else {
        g->coins = (uint8_t)(g->coins + e->drop < COINS_MAX ? g->coins + e->drop : COINS_MAX);
    }
    remove(e);
}

static void take_heart(Game *g, Enemy *e) {
    g->hp_max += HEART_HP;
    g->hearts_taken |= (uint64_t)1 << g->room.id;
    remove(e);
}

static void hurt(Game *g, int damage) {
    enum { NECKLACE = 8 };
    if (g->inv.spell[SPELL_BLUE_NECKLACE]) return;
    g->hurt = 1;
    g->hurt_buttons = g->buttons;
    /* (The original forgets that a weak hit may be less than what the necklace takes
     * off, and makes it a deadly one.) */
    if (g->inv.spell[SPELL_GREEN_NECKLACE]) damage = damage > NECKLACE ? damage - NECKLACE : 0;
    damage = damage && damage >= g->inv.defense ? damage - g->inv.defense : (g->clock & 3) + 1;
    g->hp = (uint16_t)(g->hp > damage ? g->hp - damage : 0);
}

void enemies_touch(Game *g) {
    if (g->hurt && ++g->hurt == HURT_LENGTH) g->hurt = 0;
    for (int i = 0; i < ENEMY_MAX; i++) {
        Enemy *e = &g->enemy[i];
        if (!e->built || e->hidden || !near(e->view_y, g->y) || !near(e->view_x, g->x) || g->hurt) continue;
        if (e->type == KIND_HEART) take_heart(g, e);
        else if (e->drop) pick_up(g, e);
        else hurt(g, e->damage);
    }
}

static void wound(Enemy *e, uint8_t strength) {
    if (e->hp < strength) e->slain = true;
    else e->stun = 1;
    e->hp -= strength;
}

/* A hit on any piece of the worm hurts the whole. */
static void wound_worm(Game *g, uint8_t strength) {
    Enemy *worm = &g->enemy[0];
    wound(worm, strength);
    for (int i = 1; i < WORM_LENGTH; i++) {
        g->enemy[i].slain = worm->slain;
        g->enemy[i].stun = worm->stun;
    }
}

/* The halves of a tall enemy die together. The original counts the hits on each
 * half apart, and a hit on the upper one doesn't stop the lower. */
static void wound_tall(const Game *g, Enemy *lower, bool hit_upper, uint8_t strength) {
    Enemy *upper = lower + MAZE_HELPERS_APART;
    if (g->original && hit_upper) {
        wound(upper, strength);
        lower->slain = upper->slain;
        return;
    }
    wound(lower, strength);
    upper->slain = lower->slain;
    if (lower->stun == 1) upper->stun = 1;
}

/* A blow to one enemy; true when that was all there is in the room. */
static bool strike(Game *g, Enemy *e, uint8_t strength) {
    if (g->enemy[0].type == KIND_WORM) {
        wound_worm(g, strength);
        return true;
    }
    if (is_tall(e->type)) wound_tall(g, e, false, strength);
    else if (e->type == KIND_PART) wound_tall(g, e - MAZE_HELPERS_APART, true, strength);
    else wound(e, strength);
    return false;
}

/* A sword hurts everything it touches. (The original means to as well, but after
 * the first hit it takes the damage from the wrong enemy.) */
static void sword_strikes(Game *g, Sword *sword, uint8_t strength) {
    if (!sword->active) return;
    const uint8_t x = sword->x, y = sword->y;
    for (int i = 0; i < ENEMY_MAX; i++) {
        Enemy *e = &g->enemy[i];
        if (!e->built || e->type == KIND_HEART || e->type == KIND_SHOT || e->slain || e->hidden || e->drop || !near(e->view_y, y) || !near(e->view_x, x)) continue;
        *sword = (Sword){ 0 };
        if (strike(g, e, strength)) return;
    }
}

/* The blue crystal deals a blow of the sword to four enemies in sight. (The original
 * has a routine for this but never calls it, so there the crystal does nothing.) */
static void crystal_strikes(Game *g, uint8_t strength) {
    enum { STRUCK = 4 };
    if (g->original || !g->inv.blue_crystal || !(g->buttons & BTN_B)) return;
    g->inv.blue_crystal = false;
    for (int i = 0, struck = 0; i < ENEMY_MAX && struck < STRUCK; i++) {
        Enemy *e = &g->enemy[i];
        if (!e->built || e->type == KIND_HEART || e->type == KIND_SHOT || e->type == KIND_PART || e->slain || e->hidden) continue;
        if (strike(g, e, strength)) return;
        struck++;
    }
}

void enemies_struck(Game *g, const Rom *rom) {
    const uint8_t strength = rom_byte(rom, BANK_PLACES, SWORD_STRENGTH + (unsigned)sword_kind(g));
    for (int i = 0; i < ENEMY_MAX; i++)
        if (g->enemy[i].stun && ++g->enemy[i].stun == STUN_LENGTH) g->enemy[i].stun = 0;
    sword_strikes(g, &g->sword, strength);
    sword_strikes(g, &g->second, strength);
    crystal_strikes(g, strength);
}

/* Flying: nothing is in the way. */
static void fly(Enemy *e, Move way, int pixels) {
    while (pixels-- > 0) {
        if (way == GO_RIGHT && ++e->x == 0) e->screen = (e->screen + 1) & (ROOM_SCREENS - 1);
        if (way == GO_LEFT && e->x-- == 0) e->screen = (e->screen - 1) & (ROOM_SCREENS - 1);
        if (way == GO_UP && e->y-- == 0) e->above++;
        if (way == GO_DOWN && ++e->y == 0) e->above--;
    }
}

/* Walking: both corners on the leading side must be on open floor. */
static void walk(const Game *g, Enemy *e, Move way, int pixels) {
    /* The status bar is a wall too. */
    if (!g->original && way == GO_DOWN && e->view_y + 16 + pixels > STATUS_TOP) {
        e->bumped = true;
        return;
    }
    static const uint8_t corners[4][2] = { { 2, 3 }, { 0, 1 }, { 0, 2 }, { 1, 3 } };
    for (int i = 0; i < 2; i++) {
        const int corner = corners[way][i];
        const Cell cell = game_cell(g, e->view_x + (corner >= 2 ? 12 : 4), (uint8_t)(e->view_y + 8) + (corner & 1) * 8);
        if (cell.row >= SCREEN_ROWS || g->room.terrain[g->room.tile[cell.row][cell.col]] != TERRAIN_FLOOR) {
            e->bumped = true;
            return;
        }
    }
    fly(e, way, pixels);
}

/* Animation steps: a new frame every 2, 4 or 16 ticks. */
static int fast(const Game *g) { return g->clock >> 1 & 3; }
static int medium(const Game *g) { return g->clock >> 2 & 3; }
static int slow(const Game *g) { return g->clock >> 4 & 3; }

static int next(uint8_t *counter, int length) {
    if (++*counter == length) *counter = 0;
    return *counter;
}

static bool prince_is_right(const Game *g, const Enemy *e) { return e->view_x < g->x; }
static bool prince_is_below(const Game *g, const Enemy *e) { return e->view_y < g->y; }

/* Bobs up and down in place. */
static void move_bobber(Game *g, const Rom *rom, Enemy *e) {
    if ((g->clock & 3) == 0) e->timer++;
    if (e->timer == WAVE_LENGTH) e->timer = 0;
    if ((g->clock & 1) == 0) {
        const int8_t dy = (int8_t)table(rom, WAVE, e->timer);
        fly(e, dy < 0 ? GO_UP : GO_DOWN, dy < 0 ? -dy : dy);
    }
    e->frame = table(rom, 0xA99E, slow(g));
}

/* Sweeps across the room in a wave; neighbors go opposite ways. */
static void move_sweeper(Game *g, const Rom *rom, Enemy *e, int speed) {
    if ((g->clock & 1) == 0) {
        e->y += table(rom, WAVE, next(&e->timer, WAVE_LENGTH));
        fly(e, slot(g, e) & 1 ? GO_LEFT : GO_RIGHT, speed);
    }
    e->frame = table(rom, 0xAA56, fast(g));
}

/* Streams upward, swaying. */
static void move_riser(Game *g, const Rom *rom, Enemy *e) {
    if ((g->clock & 1) == 0) {
        const uint8_t sway = table(rom, WAVE, next(&e->timer, WAVE_LENGTH));
        if (sway >= 0xFD) fly(e, GO_LEFT, 0x100 - sway);
        else fly(e, GO_RIGHT, sway < 2 ? sway : 2);
        e->y -= 3;
    }
    e->frame = table(rom, 0xAAC5, fast(g));
}

/* Glides to and fro in arcs, now and then turning toward the prince. */
static void move_glider(Game *g, const Rom *rom, Enemy *e) {
    if ((g->roll & 0x3F) == 0) {
        if ((g->clock & 1) || e->hidden) e->timer++;
        else e->timer = prince_is_right(g, e) ? 0 : 2;
    }
    const int mode = e->timer & 3;
    const bool left = mode >= 2, even = (g->clock & 1) == 0;
    if ((mode & 1) == 0) fly(e, left ? GO_LEFT : GO_RIGHT, 1);
    if (even) e->y += table(rom, ARC, next(&e->heading, ARC_LENGTH));
    if (even || left) e->frame = table(rom, left ? 0xABAA : 0xABAE, medium(g));
}

static void move_drifter(Game *g, const Rom *rom, Enemy *e) {
    if ((g->roll & 0x1F) == slot(g, e)) {
        if ((g->clock & 1) || e->hidden) next(&e->heading, WAVE_LENGTH);
        else e->heading = prince_is_right(g, e) ? 0 : 2;
    }
    const int mode = e->heading & 3;
    if ((mode & 1) == 0) fly(e, mode ? GO_LEFT : GO_RIGHT, 1);
    const uint8_t dy = g->clock & 3 ? table(rom, DRIFT, slow(g) + slot(g, e)) : (uint8_t)(table(rom, WAVE, e->heading) << 1);
    const unsigned y = (uint8_t)(e->y + dy);
    if (y >= 0x18 && y < 0xB0) e->y = (uint8_t)y;
    e->frame = table(rom, mode >= 2 ? 0xAC85 : 0xAC89, fast(g));
}

/* Walks a while, then picks a new way; often the prince's. */
static void move_walker(Game *g, const Rom *rom, Enemy *e) {
    if (e->hidden) return;
    if ((g->clock & 1) == 0) {
        const int roll = (g->roll + slot(g, e)) & 7;
        if (roll == 0) e->timer = prince_is_right(g, e) ? GO_RIGHT : GO_LEFT;
        else if (roll == 2) e->timer = prince_is_below(g, e) ? GO_DOWN : GO_UP;
        else if (((g->clock + slot(g, e)) & 7) == 0) e->timer++;
        walk(g, e, (Move)(e->timer & 3), 1);
    }
    e->frame = table(rom, 0xADB9, medium(g));
}

/* Jitters about at random, closing in on the prince. */
static void move_hopper(Game *g, const Rom *rom, Enemy *e, int speed) {
    if (g->clock & 1) {
        if (e->hidden) return;
        Move way = (Move)((g->roll + slot(g, e)) & 3);
        if ((g->clock & 7) == 1) way = prince_is_right(g, e) ? GO_RIGHT : GO_LEFT;
        if ((g->clock & 7) == 5) way = prince_is_below(g, e) ? GO_DOWN : GO_UP;
        walk(g, e, way, speed);
    }
    e->frame = table(rom, 0xAD1F, medium(g));
}

/* Flies fast after the prince, vanishes, and comes back from another screen. */
static void move_phantom(Game *g, const Rom *rom, Enemy *e) {
    const bool left = e->heading & 1;
    if (e->timer == 0) {
        if ((uint8_t)(g->roll + slot(g, e)) == 0) e->timer = 1;
        fly(e, left ? GO_LEFT : GO_RIGHT, 3);
        bool down = e->y < 0x40 || (e->y < 0xC0 && !(g->roll & 1));
        if ((g->clock & 3) == 0) down = g->y >= e->y;
        fly(e, down ? GO_DOWN : GO_UP, 1);
        e->frame = table(rom, left ? 0xABAA : 0xABAE, fast(g));
    } else if (e->timer == 0x40) {
        e->timer++;
        const uint8_t screen = g->clock & 3;
        e->screen = screen == e->screen ? (screen + 2) & 3 : screen;
        e->heading = g->x < e->x;
    } else if (e->timer >= 0x7F) {
        e->timer = 0;
    } else {
        e->timer++;
        e->frame = table(rom, left ? 0xAEE3 : 0xAEE7, fast(g));
    }
}

/* Paces left and right between walls. */
static void move_pacer(Game *g, const Rom *rom, Enemy *e) {
    if (e->hidden) {
        e->frame = table(rom, 0xB893, slow(g));
        return;
    }
    if ((g->clock & 3) == 0) {
        walk(g, e, e->timer & 1 ? GO_LEFT : GO_RIGHT, 1);
        if (e->bumped) e->timer++;
    }
    e->frame = table(rom, e->timer & 1 ? 0xB897 : 0xB893, slow(g));
}

/* Runs diagonally and bounces off walls, changing course at random. */
static void move_bouncer(Game *g, const Rom *rom, Enemy *e, int frames, const uint8_t turning[4]) {
    static const struct { uint8_t h, v, back_h, back_v, turn; } course[4] = {
        { GO_RIGHT, GO_UP, GO_LEFT, GO_DOWN, 2 },
        { GO_LEFT, GO_UP, GO_RIGHT, GO_DOWN, 0 },
        { GO_RIGHT, GO_DOWN, GO_LEFT, GO_UP, 3 },
        { GO_LEFT, GO_DOWN, GO_RIGHT, GO_UP, 1 },
    };
    const int c = e->hidden ? 0 : e->timer & 3;
    if (!e->hidden) {
        const bool sideways = (g->clock & 1) == 0;
        walk(g, e, (Move)(sideways ? course[c].h : course[c].v), 1);
        if (sideways && c == 3) walk(g, e, GO_DOWN, 1);
        if (e->bumped) {
            if (!sideways) {
                walk(g, e, (Move)course[c].back_v, 1);
                e->frame = turning[c];
            }
            if (c == 3) walk(g, e, GO_UP, 1);
            walk(g, e, (Move)course[c].back_h, 1);
            e->timer = course[c].turn;
            return;
        }
    }
    e->frame = table(rom, frames, c * 4 + medium(g));
    if (((g->roll + slot(g, e)) & 0x1F) == 0) e->timer = g->clock & 3;
}

/* Sends the shot off from here, unless it is still in the air. */
static void shoot(Game *g, const Rom *rom, const Enemy *from, uint8_t way, uint8_t speed) {
    Enemy *shot = &g->enemy[SHOT_SLOT];
    if (shot->built || (g->roll & 0x1E)) return;
    shot->built = true;
    shot->screen = from->screen;
    shot->x = from->x;
    shot->y = from->y;
    shot->above = from->above;
    shot->heading = way;
    shot->stage = speed;
    shot->frame = g->original ? 0 : table(rom, SHOT_FRAMES, 0); /* the original starts it as something else */
}

static void move_shot(Game *g, const Rom *rom) {
    static const uint8_t aslant[4][2] = { { GO_RIGHT, GO_UP }, { GO_LEFT, GO_UP }, { GO_RIGHT, GO_DOWN }, { GO_LEFT, GO_DOWN } };
    Enemy *e = &g->enemy[SHOT_SLOT];
    if (e->type != KIND_SHOT || !e->built) return;
    if (e->view_y < 0x08 || e->view_y >= 0xE8 || e->view_x < 0x08 || e->view_x >= 0xF0) {
        e->built = false;
        return;
    }
    if (e->heading < 4) {
        fly(e, (Move)e->heading, e->stage);
    } else {
        e->timer += SHOT_ACROSS;
        if (e->timer < SHOT_ACROSS)
            for (int i = 0; i < 2; i++) fly(e, (Move)aslant[e->heading - 4][i], e->stage);
    }
    e->frame = table(rom, SHOT_FRAMES, fast(g));
}

/* Marches in a line, turning at walls, and shoots ahead. Some keep to one axis. */
typedef enum { ANY_WAY, UP_AND_DOWN, TO_AND_FRO } Axis;
static Move march_way(const Enemy *e, Axis axis) {
    if (axis == ANY_WAY) return (Move)(e->timer & 3);
    return (Move)((axis == UP_AND_DOWN ? GO_UP : GO_RIGHT) + (e->timer & 1));
}

static void move_marcher(Game *g, const Rom *rom, Enemy *e, bool slow_paced, Axis axis) {
    if (e->hidden) return;
    Enemy *upper = e + MAZE_HELPERS_APART;
    const bool spellbound = g->inv.spell[SPELL_FIGURE];
    if (spellbound) { /* the Figure keeps it marching on the spot */
    } else if (slow_paced && (g->clock & 1)) { /* every other step it only looks out for the sides */
        if (e->view_x < 0x08) e->timer = GO_RIGHT;
        else if (e->view_x >= 0xE8) e->timer = GO_LEFT;
    } else {
        const Move way = march_way(e, axis);
        walk(g, e, way, 1);
        const int roll = (g->roll + slot(g, e)) & 0x3F;
        if (e->bumped) {
            e->timer++;
        } else {
            fly(upper, way, 1);
            if (roll == 0x01) e->timer = prince_is_right(g, e) ? 0 : 1;
            if (roll == 0x1F) e->timer = prince_is_below(g, e) ? 2 : 3;
        }
    }
    const int frame = march_way(e, axis) * 4 + slow(g);
    e->frame = table(rom, TALL_LOWER, frame);
    upper->frame = table(rom, TALL_UPPER, frame);
    if (!spellbound && (g->clock & 3) == slot(g, e)) shoot(g, rom, e, e->timer & 3, 4);
}

/* Climbs up and down a side wall, and now and then leaps across to the other. */
static void move_leaper(Game *g, const Rom *rom, Enemy *e, int speed) {
    const bool at_left = e->x < 0x18, at_right = e->x >= 0xD8;
    if (at_left || at_right) {
        if ((g->roll & 0x3F) != slot(g, e)) {
            if ((g->clock & 3) == 0) {
                e->timer += 4;
                fly(e, e->timer & 0x80 ? GO_UP : GO_DOWN, 1);
            }
            e->frame = table(rom, at_left ? 0xB4B5 : 0xB4B9, slow(g));
            return;
        }
        e->heading++;
    }
    fly(e, e->heading & 1 ? GO_LEFT : GO_RIGHT, speed);
    e->frame = table(rom, 0xB4BD, fast(g));
}

/* Flies from side to side, with a dip now and then. */
static void move_swooper(Game *g, const Rom *rom, Enemy *e) {
    enum { DIPPING = 0x40, RISING = 0x20, DIP_END = 0x3E };
    if (!(e->heading & DIPPING)) {
        if ((g->roll & 0x3F) == slot(g, e)) {
            /* The original compares its sprite number with the prince's place. */
            if (!e->hidden) e->timer = (g->original ? e->frame : e->view_x) < g->x;
        } else if ((g->clock & 0x3F) == slot(g, e)) {
            e->timer++;
        }
        if ((g->clock & 1) == 0 && (g->roll & 0x7F) == slot(g, e)) e->heading = DIPPING;
    }
    if (e->heading & DIPPING) {
        if ((e->heading & DIP_END) == DIP_END) e->heading = 0;
        else fly(e, ++e->heading & RISING ? GO_UP : GO_DOWN, 2);
    }
    if (e->timer & 1) {
        if (e->x < 0xF0) fly(e, GO_RIGHT, 2);
        e->frame = table(rom, 0xAC89, fast(g));
    } else {
        if (e->x >= 0x10) fly(e, GO_LEFT, 2);
        e->frame = table(rom, 0xAC85, fast(g));
    }
}

/* Darts about, often toward the prince. */
static void move_darter(Game *g, const Rom *rom, Enemy *e) {
    if (!e->hidden) {
        const int roll = (g->roll + slot(g, e)) & 15;
        if (roll == 0) e->timer = prince_is_right(g, e) ? GO_RIGHT : GO_LEFT;
        if (roll == 1) e->timer = prince_is_below(g, e) ? GO_DOWN : GO_UP;
        if (roll > 1 && (g->roll & 7) == 0) {
            e->timer++;
        } else if (roll <= 1 || (g->clock & 1)) {
            walk(g, e, (Move)(e->timer & 3), 2);
            if (e->bumped) e->timer++;
        }
    }
    e->frame = table(rom, 0xB05A, medium(g));
}

/* Stays where it is and shoots all around. */
static void move_shooter(Game *g, const Rom *rom, Enemy *e) {
    if (((g->clock + slot(g, e)) & 3) == 0) shoot(g, rom, e, g->clock & 7, 6);
    e->frame = table(rom, 0xBDB0, slow(g));
}

/* Walks about, shooting all around. */
static void move_gunner(Game *g, const Rom *rom, Enemy *e) {
    static const uint8_t ways[4] = { GO_RIGHT, GO_LEFT, GO_DOWN, GO_UP };
    if (!e->hidden) {
        if (((g->clock + slot(g, e)) & 3) == 0) shoot(g, rom, e, g->clock & 7, 4);
        if (((g->clock + slot(g, e)) & 7) == 0) e->timer++;
        const int roll = (g->roll + slot(g, e)) & 7;
        if (roll == 0) e->timer = prince_is_right(g, e) ? 0 : 1;
        if (roll == 1) e->timer = prince_is_below(g, e) ? 2 : 3;
        walk(g, e, (Move)ways[e->timer & 3], 1);
    }
    e->frame = table(rom, 0xBE64, slow(g));
}

/* Lies in wait until the prince comes near, rises piece by piece, then swings. */
static void move_worm(Game *g, Enemy *e) {
    enum { WAITING, RISING, SWINGING, SWINGER = 7, LOWEST = 0x90, RISEN = 0x58 };
    for (int i = 0; i < WORM_LENGTH; i++) e[i].frame = 0;
    if (e->stage == WAITING && g->x >= 0x60 && g->x < 0xA0 && g->y < 0xB0) e->stage = RISING;
    if (e->stage == RISING) {
        for (int i = 1; i < WORM_LENGTH; i++)
            if (e[i].y >= LOWEST - i * 8) fly(&e[i], GO_UP, 1);
        if (e[WORM_LENGTH - 1].y < RISEN) {
            e->stage = SWINGING;
            e->swing_x = e->swing_y = 40;
        }
    } else if (e->stage == SWINGING) {
        e->swing_x = (int8_t)(e->swing_x - (e->swing_y >> 3));
        e->swing_y = (int8_t)(e->swing_y + (e->swing_x >> 3));
        e[SWINGER].x = (uint8_t)(0x78 + e->swing_x);
        e[SWINGER].y = (uint8_t)(0x70 + (e->swing_y >> 1));
    }
}

static void move(Game *g, const Rom *rom, Enemy *e) {
    static const uint8_t turn_a[4] = { 0xC4, 0xB0, 0xC2, 0xC4 }, turn_b[4] = { 0xD5, 0xD5, 0xD3, 0xD5 };
    switch (e->type) {
    case 0x00: move_bobber(g, rom, e); break;
    case 0x01: move_sweeper(g, rom, e, 4); break;
    case 0x02: move_riser(g, rom, e); break;
    case 0x03: move_glider(g, rom, e); break;
    case 0x04: move_drifter(g, rom, e); break;
    case 0x05: move_walker(g, rom, e); break;
    case 0x07: move_hopper(g, rom, e, 3); break;
    case 0x0B: e->frame = table(rom, 0xBB18, slow(g)); break;
    case 0x0C: case 0x47: case 0x48: case 0x49: case 0x51: move_marcher(g, rom, e, true, ANY_WAY); break;
    case 0x0E: move_swooper(g, rom, e); break;
    case 0x0F: move_leaper(g, rom, e, 3); break;
    case 0x11: move_darter(g, rom, e); break;
    case 0x14: move_phantom(g, rom, e); break;
    case KIND_WORM: move_worm(g, e); break;
    case 0x1D: move_shooter(g, rom, e); break;
    case 0x1E: move_gunner(g, rom, e); break;
    case 0x21: move_hopper(g, rom, e, 5); break;
    case 0x22: move_sweeper(g, rom, e, 2); break;
    case 0x24: case 0x4A: move_marcher(g, rom, e, false, ANY_WAY); break;
    case 0x26: move_marcher(g, rom, e, true, UP_AND_DOWN); break;
    case 0x27: move_marcher(g, rom, e, true, TO_AND_FRO); break;
    case 0x2E: move_leaper(g, rom, e, 7); break;
    case 0x3D: move_bouncer(g, rom, e, 0xB816, turn_a); break;
    case 0x3F: move_pacer(g, rom, e); break;
    case KIND_HEART: e->frame = HEART_FRAME; break;
    case 0x46: move_bouncer(g, rom, e, 0xB826, turn_b); break;
    default: break;
    }
}

void enemies_move(Game *g, const Rom *rom) {
    move_shot(g, rom);
    if (g->inv.spell[SPELL_FREEZE]) return;
    for (int i = 0; i < ENEMY_MAX; i++) {
        Enemy *e = &g->enemy[i];
        if (e->built && !e->slain && !e->stun) move(g, rom, e);
    }
}

static void place(const Game *g, Enemy *e) {
    const uint8_t x = e->x - g->scroll;
    const int screen = e->x >= g->scroll ? g->screen : (g->screen + 1) & (ROOM_SCREENS - 1);
    e->bumped = false;
    if (g->room.id == ROOM_MAZE) {
        e->hidden = e->screen != 0 || e->above != 0 || e->y >= OFF_SCREEN;
        if (!e->hidden) e->view_x = e->x;
        e->view_y = e->hidden ? OFF_SCREEN : e->y;
        return;
    }
    e->hidden = e->y < 0x08 || e->screen != screen;
    if (!e->hidden) {
        e->view_x = x;
        e->hidden = x >= 0xF8;
    }
    e->view_y = e->hidden ? OFF_SCREEN : e->y;
}

/* A slain enemy goes up in smoke, and may leave something to pick up. */
static void decay(Game *g, const Rom *rom, Enemy *e) {
    if (e->remains < REMAINS_FADE) {
        if (e->type == 0x0B) g->coins = 0;
        e->remains++;
        e->frame = table(rom, REMAINS, e->remains >> 2 & 3);
        return;
    }
    if (e->remains == REMAINS_FADE) {
        const int drop = table(rom, DROP_ROLL, (g->roll + slot(g, e)) & 15);
        if (g->room.id >= 0x3A || drop == 0) {
            remove(e);
            return;
        }
        e->drop = table(rom, DROP_VALUE, drop);
        e->frame = table(rom, DROP_FRAME, drop);
    }
    if (e->remains == REMAINS_END) remove(e);
    else e->remains++;
}

void enemies_settle(Game *g, const Rom *rom) {
    for (int i = 0; i < ENEMY_MAX; i++) {
        Enemy *e = &g->enemy[i];
        if (!e->built) continue;
        place(g, e);
        if (e->slain && !e->gone) decay(g, rom, e);
    }
}
