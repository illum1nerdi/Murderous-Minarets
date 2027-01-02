#include "bells.h"
#include "coins.h"
#include "depth.h"
#include "finds.h"
#include "game.h"
#include "shield.h"
#include "treasures.h"
#include "items.h"
#include "world.h"

#include <stdlib.h>

/* Tables in the original: a room's list of kinds and starting places, and each
 * kind's damage and health. */
enum {
    BANK_CODE = 0, BANK_PLACES = 1, BANK_KINDS = 2,
    ROOM_KINDS = 0xE0B3, KIND_DAMAGE = 0xDFA2, KIND_HP = 0xDFF7, KIND_GROUP = 0xE04C, GROUP_SIZE = 0xE0A1, GUARD_DAMAGE = 0xDF92, GUARD_HP = 0xDF9A, ROOM_PLACES = 0xD15F,
    FIRST_FRAME = 0x17, KIND_TOWERTOP = 0x06, LIST_END = 0xFF, PLACES_END = 0x63
};

/* Motion paths and animation frames, all in the code bank. */
enum {
    WAVE = 0xA9A2, WAVE_LENGTH = 0x36, HANGER_SWAY = 0xAE1E, ARC = 0xAB6A, ARC_LENGTH = 0x40, DRIFT = 0xAC4E,
    REMAINS = 0x9F67, DROP_ROLL = 0x9FA2, DROP_VALUE = 0x9FB2, DROP_FRAME = 0x9FB6, DROP_COUNT = 4
};

enum { ASLEEP_LENGTH = 30, HOLD_FIRE = 30 }; /* steps: half a second asleep, and as long again before the first shot */
enum { GUARDED_ROOM = 0x0E }; /* its first enemy is tougher with every bell taken */
enum { OFF_SCREEN = 0xF0, STUN_LENGTH = 0x18, REMAINS_FADE = 0x10, REMAINS_END = 0xF0, REMAINS_END_LONG = REMAINS_FADE + DROP_STEPS, HIT_SIZE = 16 };
enum { BIG_HEART_TOUCH = 12 }; /* the others are touched from 8 dots off */
enum { HEART_FRAME = 0xCE, HEART_HP = 10, BIG_HEART_HP = 20 };
enum { KIND_WORM = 0x1C, WORM_LENGTH = 9, WORM_LOWEST = 0x90 };
enum { WORM_WAITING, WORM_RISING, WORM_SWINGING, WORM_READY }; /* its stage; ready: waiting, but he is clear of the doorway */
enum { SHOT_DAMAGE = 0x20, TWIN_APART = 11, BODY_PARTS = 4, STRIKABLE = 18, BOSS_TOUGHNESS = 4, WHOLE = 6 /* sixths */, STAGE_DAMAGE = 0x18, TOWER_STAGE_DAMAGE = 0x1C, LAST_TOWER_DAMAGE = 0x2E };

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
    static const uint8_t kinds[] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x14, 0x15,
        0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2E, 0x2F, 0x3D, 0x3F, 0x42, 0x46, 0x47, 0x48, 0x49, 0x4A,
        0x4C, 0x4E, 0x4F, 0x1C, 0x51, 0x52, 0x53, 0x28, 0x29, 0x2A, 0x2B,
    };
    for (size_t i = 0; i < sizeof kinds; i++) if (kinds[i] == type) return true;
    return is_boss(type) || is_boss_shot(type);
}

/* Two halves, side by side or one above the other; the second is TWIN_APART slots on. */
static bool is_twin(int type) {
    return type == 0x0C || type == 0x24 || type == 0x26 || type == 0x27 || (type >= 0x47 && type <= 0x4A) || type == 0x51;
}

static const uint8_t DUNGEON_HEARTS[DUNGEON_COUNT] = { 0x2A, 0x08, 0x02, 0x03, 0x04, 0x0B, 0x0C, 0x06, 0x0D, 0x07 };

int heart_bit(const Game *g) {
    return g->room.id == ROOM_MAZE ? DUNGEON_HEARTS[g->map.dungeon] : g->room.id == LATE_HEART_ROOM ? 0x2D : g->room.id;
}

bool heart_is_big(const Game *g) { return g->room.id == ROOM_MAZE && change_on(g, CHANGE_BIG_HEARTS); }

uint16_t health_limit(const Game *g) { return change_on(g, CHANGE_BIG_HEARTS) ? 400 : 299; }

static void raise_most(Game *g, int by) {
    const int most = g->hp_max + by, limit = health_limit(g);
    if (g->hp_max < limit) g->hp_max = (uint16_t)(most < limit ? most : limit);
}

void hearts_make_up(Game *g) {
    enum { OLD_LIMIT = 299 };
    if (!change_on(g, CHANGE_BIG_HEARTS)) return;
    if (g->hp_max == OLD_LIMIT) g->hp_max++; /* his last heart gave him only 9 */
    for (int i = 0; i < DUNGEON_COUNT; i++)
        if (g->hearts_taken >> DUNGEON_HEARTS[i] & 1) raise_most(g, BIG_HEART_HP - HEART_HP);
}

bool dungeon_done(const Game *g, int dungeon) {
    const Maze maze = { .plan = change_on(g, CHANGE_NEW_DUNGEONS) ? (uint8_t)(dungeon + 1) : 0 }; /* its exit goes by the plan alone */
    const uint8_t out = maze_out(maze);
    if (!(g->map.maze_visited[dungeon][out / 8] >> out % 8 & 1)) return false;
    return !change_on(g, CHANGE_MOVED_HEARTS) || g->hearts_taken >> DUNGEON_HEARTS[dungeon] & 1;
}

void enemies_place_heart(Game *g, const Rom *rom) {
    const bool last_cell = g->room.id == ROOM_MAZE && g->map.cell == maze_out(g->map.maze);
    if ((!last_cell && g->room.id != LATE_HEART_ROOM) || !change_on(g, CHANGE_MOVED_HEARTS) || g->hearts_taken >> heart_bit(g) & 1) return;
    Enemy heart = { .type = KIND_HEART, .built = true, .x = 0x80, .y = 0x80, .view_y = 0xF0, .hidden = true, .twin = -1, .body = -1 };
    if (last_cell) heart.x = 0xA8, heart.y = 0x98; /* beside the ring, or he might fall out of the dungeon before he has it */
    room_load_heart(&g->room, rom);
    g->enemy[HEART_SLOT] = heart;
}

static bool has_heart(const Game *g) {
    const int room = g->room.id;
    if (change_on(g, CHANGE_MOVED_HEARTS) && room != 0x28 && room != 0x2B) return false; /* these two stay */
    if (g->hearts_taken >> room & 1) return false;
    if (change_on(g, CHANGE_HEARTS_ONCE)) return is_heart_room(room);
    if (room >= 0x27 && room <= 0x2F) return g->hp_max < 200;
    if (room >= 0x01 && room <= 0x07) return g->hp_max < 256;
    return room >= 0x08 && room <= 0x0E;
}

static Enemy empty_slot(int i) {
    return (Enemy){ .type = KIND_NONE, .frame = i < 4 ? FIRST_FRAME : 0, .screen = OFF_SCREEN, .above = OFF_SCREEN, .view_y = OFF_SCREEN,
                    .hidden = true, .twin = -1, .body = -1 };
}

static bool in_tower(const Game *g) {
    const int area = world_area(g->room.id);
    return area >= AREA_TOWER_1 && area <= AREA_TOWER_8;
}

/* How much of the towers' harm the creatures here do, in 100 parts: all of it there, less in the last
 * three dungeons, and 0 where the original's rule holds. */
static int late_harm(const Game *g) {
    enum { FIRST_LATE = 7 }; /* Dungeon 8 */
    static const uint8_t parts[DUNGEON_COUNT - FIRST_LATE] = { 64, 72, 80 };
    if (in_tower(g)) return change_on(g, CHANGE_TOWER_HARM) ? 100 : 0;
    if (g->room.id != ROOM_MAZE || g->map.dungeon < FIRST_LATE || !change_on(g, CHANGE_DUNGEON_HARM)) return 0;
    return parts[g->map.dungeon - FIRST_LATE];
}

/* The harm of the creatures there goes by their size: small fast ones do the least, and
 * tall and large ones the most. This is before his armor, and the best set halves it. The
 * others, and the bosses, keep the original's. */
static uint8_t harm_here(const Game *g, int type, uint8_t harm) {
    static const struct { uint8_t type, harm; } sizes[] = {
        /* small and fast, or soft */
        { 0x05, 20 }, { 0x04, 24 }, { 0x3F, 24 }, { 0x3D, 28 }, { 0x07, 24 }, { 0x0A, 24 }, { 0x11, 24 }, { 0x0E, 28 }, { 0x23, 28 }, { 0x09, 32 }, { 0x2E, 32 }, { 0x2F, 32 },
        /* of middling size */
        { 0x0F, 40 }, { 0x1E, 40 }, { 0x46, 40 }, { 0x42, 40 }, { 0x08, 44 }, { 0x21, 44 }, { 0x4C, 46 }, { 0x0B, 48 }, { 0x10, 50 }, { 0x52, 50 }, { 0x1C, 50 }, { 0x1D, 52 }, { 0x25, 52 },
        /* tall and large */
        { 0x00, 60 }, { 0x0C, 60 }, { 0x47, 64 }, { 0x48, 66 }, { 0x26, 68 }, { 0x27, 68 }, { 0x24, 70 }, { 0x49, 72 }, { 0x4A, 72 }, { 0x51, 72 }, { 0x0D, 76 },
    };
    const int parts = late_harm(g);
    if (!parts) return harm;
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) if (sizes[i].type == type) harm = sizes[i].harm;
    return (uint8_t)((harm * parts + 50) / 100);
}

static void ready_shot(Game *g) {
    Enemy *shot = &g->enemy[SHOT_SLOT];
    *shot = empty_slot(SHOT_SLOT);
    shot->type = KIND_SHOT;
    shot->built = true;
    shot->damage = harm_here(g, KIND_SHOT, SHOT_DAMAGE);
}

/* What a hit costs him in armor: in the original its harm less his defense, and in the towers
 * and the last dungeons a share of it that his defense makes smaller, down to a half with the best set. */
static int through_armor(const Game *g, int harm) {
    enum { BEST_SET = 62 };
    const int defense = defense_now(g), scratch = (g->clock & 3) + 1;
    if (harm == 0) return scratch;
    if (late_harm(g)) return (harm * BEST_SET + BEST_SET + defense - 1) / (BEST_SET + defense);
    return harm >= defense ? harm - defense : scratch;
}

/* The most health a small enemy has in each dungeon, and a tall one or the worm. It grows from
 * one to the next, so that each better sword is needed. */
static uint8_t maze_health(const Game *g, const Rom *rom, int kind) {
    enum { EASIEST = 2 };
    static const uint8_t most[DUNGEON_COUNT][2] = { { 0 }, { 0 }, { 12, 41 }, { 15, 53 }, { 23, 59 }, { 23, 59 }, { 29, 71 }, { 29, 71 }, { 29, 71 }, { 29, 71 } };
    /* In the first two it goes by the blows of the Short and the Normal Sword. (A blow kills
     * only if it is stronger than the health that is left.) */
    static const uint8_t blows[2][2] = { { 2, 1 }, { 5, 3 } };
    int health = rom_byte(rom, BANK_KINDS, KIND_HP + (unsigned)kind);
    if (!change_on(g, CHANGE_WEAKER)) return (uint8_t)health;
    const bool tough = is_twin(kind) || kind == KIND_WORM;
    if (g->map.dungeon >= EASIEST) return (uint8_t)(health < most[g->map.dungeon][tough] ? health : most[g->map.dungeon][tough]);
    for (int sword = 0; sword < 2; sword++) {
        const int limit = blows[tough][sword] * sword_strength(rom, sword) - 1;
        if (health > limit) health = limit;
    }
    return (uint8_t)health;
}

/* How far off the floor a ball is that starts partway through its bounce. */
static uint8_t bounce_height(const Rom *rom, uint8_t timer) {
    int height = 0;
    for (int i = 0; i < timer && i < WAVE_LENGTH; i++) height -= 2 * (int8_t)table(rom, WAVE, i);
    return (uint8_t)(height > 0 ? height : 0);
}

static void enter_maze_enemy(Game *g, const Rom *rom, int i, int type, int kind, Spot at) {
    g->enemy[i] = (Enemy){ .type = (uint8_t)type, .built = is_built(kind), .x = at.x, .y = at.y, .view_x = at.x, .view_y = at.y,
                           .damage = harm_here(g, kind, rom_byte(rom, BANK_KINDS, KIND_DAMAGE + (unsigned)kind)),
                           .hp = maze_health(g, rom, kind), .twin = -1, .body = kind == KIND_WORM ? 0 : -1 };
}

/* In the original the worm lies right by the doorways above and below, and throws the
 * prince back out as he comes in. Here it keeps still, and can't hurt him, until he is
 * clear of the doorway or strikes it. Its first piece remembers where he came in. */
static bool worm_waits(const Game *g) { return change_on(g, CHANGE_BALL_CHAIN); }

/* Whether it still lies on the floor. A blow stuns it, so it may be awake and not up yet. */
static bool worm_lies(const Game *g, const Enemy *e) {
    if (e->type != KIND_WORM && e->type != KIND_NONE) return false;
    if (e->body < 0 || g->enemy[e->body].type != KIND_WORM) return false;
    const Enemy *worm = &g->enemy[e->body];
    return worm->stage != WORM_SWINGING && worm[WORM_LENGTH - 1].y == WORM_LOWEST;
}

/* In some cells a ball lies a step inside the door from the north, where he can't but walk into it. It
 * starts at the top of its bounce, so that he can pass under it or see it come down. */
static void start_high(const Game *g, const Rom *rom, Enemy *e) {
    enum { CLOSE = 24, TOP_OF_WAVE = 0x18 };
    const int dx = e->x - g->x, dy = e->y - g->y;
    if (dx <= -CLOSE || dx >= CLOSE || dy <= -CLOSE || dy >= CLOSE) return;
    e->timer = TOP_OF_WAVE;
    e->height = bounce_height(rom, e->timer);
    e->y -= e->height;
    e->view_y = e->y;
}

/* Whether something there has all of its feet on open floor: not in a wall, a doorway or a ring. */
static bool on_floor(const Game *g, int x, int y) {
    for (int corner = 0; corner < 4; corner++) {
        const Cell cell = game_cell(g, x + (corner >= 2 ? 12 : 4), y + 8 + (corner & 1) * 8);
        if (cell.row >= SCREEN_ROWS || g->room.terrain[g->room.tile[cell.row][cell.col]] != TERRAIN_FLOOR) return false;
    }
    return true;
}

static bool is_taken(const Game *g, int count, int self, int x, int y) {
    for (int i = 0; i < count; i++) {
        const int dx = g->enemy[i].x - x, dy = g->enemy[i].y - y;
        if (i != self && dx > -HIT_SIZE && dx < HIT_SIZE && dy > -HIT_SIZE && dy < HIT_SIZE) return true;
    }
    return false;
}

/* The original has the same places for them whichever door he comes in by. Here those too near to him
 * move straight to the side, away from him, to the first free spot that is far enough off. From a side door he
 * walks toward them, so there it is farther, and always into the room. */
static void clear_arrival(Game *g, int count) {
    enum { LEFT_DOOR = 0x40, RIGHT_DOOR = 0xB0, AHEAD = 0x50, BESIDE = 0x30, HEIGHT = 0x30, STEP = 8, LEFTMOST = 0x28, RIGHTMOST = 0xC8 };
    const bool from_left = g->x < LEFT_DOOR, from_right = g->x >= RIGHT_DOOR;
    const int apart = from_left || from_right ? AHEAD : BESIDE;
    for (int i = 0; i < count; i++) {
        Enemy *e = &g->enemy[i];
        const int dy = e->y - g->y;
        const bool right = from_left || (!from_right && e->x >= g->x);
        if (dy <= -HEIGHT || dy >= HEIGHT || (right ? e->x - g->x : g->x - e->x) >= apart) continue;
        int x = right ? g->x + apart : g->x - apart;
        while (x >= LEFTMOST && x <= RIGHTMOST && (!on_floor(g, x, e->y) || is_taken(g, count, i, x, e->y))) x += right ? STEP : -STEP;
        if (x < LEFTMOST || x > RIGHTMOST) continue;
        e->x = (uint8_t)x;
        e->view_x = (int16_t)x;
        if (e->twin < 0) continue;
        g->enemy[e->twin].x = e->x;
        g->enemy[e->twin].view_x = e->view_x;
    }
}

static void enter_maze(Game *g, const Rom *rom) {
    MazeEnemies all = maze_enemies(rom, g->map.maze, g->map.cell);
    if (change_on(g, CHANGE_CHEST_PEACE) && map_chest_room(&g->map, g->map.cell)) all.count = all.helpers = 0; /* their colors stay: the room uses them */
    for (int i = 0; i < all.count; i++) enter_maze_enemy(g, rom, i, all.type, all.type, all.at[i]);
    for (int i = 0; i < all.helpers; i++) {
        const int at = (all.helpers_apart ? TWIN_APART : all.count) + i;
        enter_maze_enemy(g, rom, at, KIND_NONE, all.type, all.helper[i]);
        if (is_twin(all.type)) {
            g->enemy[i].twin = (int8_t)at;
            g->enemy[at].twin = (int8_t)i;
        }
    }
    if (all.type != KIND_WORM && change_on(g, CHANGE_CLEAR_DOORS)) clear_arrival(g, all.count); /* the worm has a way of its own, see worm_waits */
    if (change_on(g, CHANGE_ASLEEP)) g->asleep = HOLD_FIRE + ASLEEP_LENGTH + 1;
    if (all.type == 0x00 && change_on(g, CHANGE_DEPTH))
        for (int i = 0; i < all.count; i++) start_high(g, rom, &g->enemy[i]);
    if (all.count && all.type == KIND_WORM && worm_waits(g)) {
        g->enemy[0].heading = g->x;
        g->enemy[0].timer = g->y;
    }
    ready_shot(g);
    room_load_sprites(&g->room, rom, all.type);
    for (int i = 0; i < 3; i++) g->room.palette[16 + 5 + i] = g->room.palette[16 + 9 + i] = all.colors[i];
}

static bool is_ledge(int room) { return room >= 0x1C && room <= 0x24; }
static bool is_boss_room(int room) { return is_bell_room(room) || (room >= ROOM_LAST_BOSSES && room <= ROOM_LAST); }

void enemies_enter(Game *g, const Rom *rom) {
    g->shot.straight = false;
    g->shot.lobbed = 0;
    g->asleep = 0;
    for (int i = 0; i < ENEMY_MAX; i++) g->enemy[i] = empty_slot(i);
    if (g->room.id == ROOM_MAZE) {
        enter_maze(g, rom);
        return;
    }
    if (shop_here(g) >= 0) { /* only the merchant's pictures */
        room_load_kinds(&g->room, rom, rom_word(rom, BANK_KINDS, ROOM_KINDS + (unsigned)g->room.id * 2));
        return;
    }
    if (g->room.mode == MODE_SINGLE && !is_ledge(g->room.id) && !is_boss_room(g->room.id)) return;
    /* A boss does not come back. (In the original it does, but has no bell.) */
    if (change_on(g, CHANGE_BOSSES) && is_bell_room(g->room.id) && g->bells_taken >> bell_tower(g->room.id) & 1) return;
    /* Worse creatures move in as the bells are taken. */
    static const uint16_t lists[3] = { ROOM_KINDS, 0xE3DB, 0xE611 };
    const int bells = bells_taken(g);
    const unsigned kinds = rom_word(rom, BANK_KINDS, lists[g->room.id < 0x30 ? shop_stage(bells) : 0] + (unsigned)g->room.id * 2);
    const unsigned places = rom_word(rom, BANK_PLACES, ROOM_PLACES + (unsigned)g->room.id * 2);
    room_load_kinds(&g->room, rom, kinds);
    bool more_kinds = true, more_places = true;
    for (int i = 0; i < ENEMY_MAX; i++) {
        Enemy *e = &g->enemy[i];
        /* The list of kinds starts with the sword, and places with both slots of it. */
        const uint8_t type = more_kinds ? rom_byte(rom, BANK_KINDS, kinds + 1 + (unsigned)i) : LIST_END;
        const unsigned place = places + (unsigned)(i + 2) * 5;
        more_kinds = type != LIST_END;
        more_places = more_places && rom_byte(rom, BANK_PLACES, place) != PLACES_END;
        if (!more_places && more_kinds && is_boss_shot(type)) { /* these start from the boss */
            e->type = type;
            e->built = true;
            e->damage = (uint8_t)(rom_byte(rom, BANK_KINDS, KIND_DAMAGE + type) + shop_stage(bells) * (change_on(g, CHANGE_TOWER_HARM) ? TOWER_STAGE_DAMAGE : STAGE_DAMAGE));
            e->hp = rom_byte(rom, BANK_KINDS, KIND_HP + type);
            continue;
        }
        if (!more_places) continue;
        e->screen = rom_byte(rom, BANK_PLACES, place);
        e->x = rom_byte(rom, BANK_PLACES, place + 1);
        e->above = rom_byte(rom, BANK_PLACES, place + 2);
        e->y = rom_byte(rom, BANK_PLACES, place + 3);
        e->timer = rom_byte(rom, BANK_PLACES, place + 4);
        if (i == HEART_SLOT && e->timer == KIND_HEART) {
            e->type = KIND_HEART;
            e->built = has_heart(g);
            continue;
        }
        if (!more_kinds) continue;
        e->type = type;
        if (type == KIND_NONE) continue; /* empty, or part of a creature that comes earlier */
        e->built = is_built(type);
        e->damage = rom_byte(rom, BANK_KINDS, KIND_DAMAGE + type);
        e->hp = rom_byte(rom, BANK_KINDS, KIND_HP + type);
        if (type == 0x00) e->height = bounce_height(rom, e->timer);
        if (type == 0x0A && g->room.id >= 0x39) e->damage += LAST_TOWER_DAMAGE;
        e->damage = harm_here(g, type, e->damage);
        if (i == 0 && (g->room.id == GUARDED_ROOM || is_bell_room(g->room.id))) { /* tougher with every bell taken */
            if (!is_boss(type)) e->damage = rom_byte(rom, BANK_KINDS, GUARD_DAMAGE + bells);
            e->hp = rom_byte(rom, BANK_KINDS, GUARD_HP + bells);
        }
        const uint8_t group = rom_byte(rom, BANK_KINDS, KIND_GROUP + type);
        if (is_twin(type)) {
            Enemy *half = &g->enemy[i + TWIN_APART];
            e->twin = (uint8_t)(i + TWIN_APART);
            half->twin = (int8_t)i;
            half->built = true;
            half->damage = e->damage;
            half->hp = e->hp;
        } else if (group != 0) {
            for (int part = 0; part < rom_byte(rom, BANK_KINDS, GROUP_SIZE + group); part++) {
                e[part].body = (int8_t)i;
                e[part].built = true;
                e[part].damage = e->damage;
            }
        } else if (type == KIND_TOWERTOP) {
            e->built = e[1].built = g->room.id == 0;
        }
    }
    if (is_boss_room(g->room.id)) boss_enter(g);
    if (g->room.id != 0) ready_shot(g);
    /* The original leaves a shot's damage in the top of the Holy Flame. */
    else if (!change_on(g, CHANGE_FLAME)) g->enemy[SHOT_SLOT].damage = SHOT_DAMAGE;
}

void enemies_clear(Game *g) {
    for (int i = 0; i < ENEMY_MAX; i++)
        if (g->enemy[i].type != KIND_TREASURE) g->enemy[i].built = false;
}

/* Whether two sprites are close enough to hit: within 8 pixels up or left, 7 down or right. */
static bool near(uint8_t a, uint8_t b) {
    return a >= (uint8_t)(b - HIT_SIZE / 2) && a < (uint8_t)(b + HIT_SIZE / 2);
}

/* The same sideways. Only a wide picture shows more than a byte can count. */
static bool beside(const Game *g, int a, int b) {
    if (!sight_extra(g)) return near((uint8_t)a, (uint8_t)b);
    return a >= b - HIT_SIZE / 2 && a < b + HIT_SIZE / 2;
}

/* Where on the floor it is, which for nearly all is where it is drawn. */
static uint8_t floor_y(const Game *g, const Enemy *e) {
    return (uint8_t)(e->view_y + (change_on(g, CHANGE_DEPTH) ? depth_height(g, e) : 0));
}

static bool touches_prince(const Game *g, const Enemy *e) {
    if (e->type == KIND_HEART && heart_is_big(g)) return abs(e->view_x - g->x) < BIG_HEART_TOUCH && abs(e->view_y - g->y) < BIG_HEART_TOUCH;
    if (!near(floor_y(g, e), g->y) || !beside(g, e->view_x, g->x)) return false;
    return !change_on(g, CHANGE_DEPTH) || (depth_solid(g, e) && depth_height(g, e) <= DEPTH_HEAD);
}

/* A sword flies over the floor at the height of his hand. The mace circles him higher up. */
static bool touches_sword(const Game *g, const Enemy *e, int x, uint8_t y, bool mace) {
    if (!beside(g, e->view_x, x)) return false;
    if (!change_on(g, CHANGE_DEPTH)) return near(e->view_y, y);
    return near(floor_y(g, e), (uint8_t)(y + (mace ? MACE_HEIGHT : 0))) && depth_solid(g, e) && depth_height(g, e) <= DEPTH_SWORD;
}

static bool is_mace(const Game *g, const Sword *sword) { return sword == &g->mace || (sword == &g->sword && mace_is_sword(g)); }

static void remove_enemy(Enemy *e) {
    e->gone = true;
    e->screen = e->above = OFF_SCREEN;
    e->remains = 0;
    e->drop = DROP_NONE;
}

static void pick_up(Game *g, Enemy *e) {
    const int hearts = drop_hearts(e->drop);
    if (hearts) {
        g->effect = SOUND_HEART;
        g->hp += (uint16_t)(hearts * HEART_HP);
        if (g->hp > g->hp_max) g->hp = g->hp_max;
    } else {
        coins_gain(g, e->drop);
    }
    remove_enemy(e);
}

static void take_heart(Game *g, Enemy *e) {
    const uint16_t before = g->hp_max;
    raise_most(g, heart_is_big(g) ? BIG_HEART_HP : HEART_HP);
    g->hearts_taken |= (uint64_t)1 << heart_bit(g);
    if (g->hp_max > before && change_on(g, CHANGE_FANFARE)) finds_show_heart(g);
    else g->effect = SOUND_FOUND;
    remove_enemy(e);
}

static void take_bell(Game *g, Enemy *e) {
    g->effect = SOUND_FOUND;
    e->slain = e->gone = e->hidden = true;
    e->view_y = e->screen = e->above = OFF_SCREEN;
}

static bool is_shot(const Enemy *e) { return e->type == KIND_SHOT || is_boss_shot(e->type); }

/* A shot that meets the shield is gone, and whoever threw it may throw another. */
static void stop_shot(Game *g, Enemy *e) {
    g->shield_rings = SHIELD_RINGS;
    g->effect = SOUND_MOVE;
    if (e->slain) return;
    e->hidden = true;
    e->screen = e->above = OFF_SCREEN;
    e->heading = 0;
    if (e->type != KIND_SHOT) return;
    g->shot.straight = false;
    g->shot.lobbed = 0;
}

static void hurt(Game *g, const Enemy *by) {
    enum { NECKLACE = 8 };
    /* The buttons that would face him each way: behind his shield he is thrown back
     * from where he faces, and goes on facing it. */
    static const uint8_t facing[] = { [FACE_RIGHT] = BTN_RIGHT, [FACE_LEFT] = BTN_LEFT, [FACE_UP] = BTN_UP, [FACE_DOWN] = BTN_DOWN,
        [FACE_UP_RIGHT] = BTN_UP | BTN_RIGHT, [FACE_UP_LEFT] = BTN_UP | BTN_LEFT, [FACE_DOWN_RIGHT] = BTN_DOWN | BTN_RIGHT, [FACE_DOWN_LEFT] = BTN_DOWN | BTN_LEFT };
    int damage = by->damage;
    if (g->inv.spell[SPELL_BLUE_NECKLACE] || g->hit_safe) return;
    g->hurt = 1;
    if (change_on(g, CHANGE_SAFE_TIME)) g->hit_safe = HIT_SAFE;
    g->effect = SOUND_HURT;
    g->hurt_buttons = g->shield ? facing[g->shown_dir] : g->buttons;
    /* (The original forgets that a weak hit may be less than what the necklace takes
     * off, and makes it a deadly one.) */
    bool weak = damage == 0;
    if (g->inv.spell[SPELL_GREEN_NECKLACE]) {
        if (change_on(g, CHANGE_NECKLACE)) weak = damage <= NECKLACE;
        else weak = false;
        damage = weak ? 0 : (uint8_t)(damage - NECKLACE);
    }
    damage = through_armor(g, weak ? 0 : damage);
    if (shield_faces(g, by->view_x, floor_y(g, by))) damage = shield_softens(g, damage);
    g->hp = (uint16_t)(g->hp > damage ? g->hp - damage : 0);
}

bool enemies_asleep(const Game *g) { return g->asleep > HOLD_FIRE; }

void enemies_touch(Game *g) {
    g->hands_full = false;
    if (g->hurt && ++g->hurt >= hurt_length(g)) g->hurt = 0; /* past it if the switch was flipped meanwhile */
    if (g->hit_safe) g->hit_safe--;
    for (int i = 0; i < ENEMY_MAX; i++) {
        Enemy *e = &g->enemy[i];
        if (!e->built || e->hidden || !touches_prince(g, e) || g->hurt) continue;
        if (e->type == KIND_TOWERTOP || (worm_waits(g) && worm_lies(g, e) && !e->drop)) continue;
        if (e->type == KIND_HEART) take_heart(g, e);
        else if (e->type == KIND_TREASURE) treasure_take(g, e);
        else if (e->type == KIND_BELL) take_bell(g, e);
        else if (e->drop) pick_up(g, e);
        else if (is_shot(e) && shield_faces(g, e->view_x, e->view_y)) stop_shot(g, e);
        else if (!enemies_asleep(g)) hurt(g, e);
    }
}

/* The gate posts can't be broken. */
static bool is_gate(int type) { return type == 0x29 || type == 0x2A; }

/* What a blow takes off an enemy's health, in sixths. In the towers the first two swords are weaker
 * than elsewhere, so that he goes there with better gear: half of what the USA release's Short Sword
 * does, and two thirds of its Normal Sword, against the bosses too. */
static int blow(const Game *g, bool boss, uint8_t strength) {
    static const uint8_t weak[2][2] = { { 3 * WHOLE, 6 * WHOLE }, { WHOLE / 2, 2 * WHOLE * 2 / 3 } };
    const int sword = sword_kind(g);
    if (change_on(g, CHANGE_HARD_TOWERS) && in_tower(g) && sword < 2) return weak[boss][sword];
    return (boss ? strength / BOSS_TOUGHNESS : strength) * WHOLE;
}

/* It dies when a blow is stronger than the health that is left. */
static bool wound(Enemy *e, int sixths) {
    if (is_gate(e->type)) return false;
    const int left = e->hp * WHOLE - e->worn;
    if (left < sixths) return true;
    e->hp = (uint8_t)((left - sixths + WHOLE - 1) / WHOLE);
    e->worn = (uint8_t)(e->hp * WHOLE - (left - sixths));
    return false;
}

/* A blow to one enemy, and to all that belongs to it. */
static void strike(Game *g, int i, uint8_t strength) {
    const bool shared = change_on(g, CHANGE_TALL);
    Enemy *e = &g->enemy[i];
    g->effect = SOUND_HURT;
    const bool boss = e->body == 0 && is_boss_room(g->room.id);
    /* The original counts the blows to each half apart, and one to the second half
     * doesn't stop the first. */
    const bool second = e->twin >= 0 && e->twin < i;
    Enemy *life = e->body >= 0 ? &g->enemy[e->body] : second && shared ? &g->enemy[e->twin] : e;
    const bool dies = wound(life, blow(g, boss, strength));
    if (worm_waits(g) && worm_lies(g, life)) life->stage = WORM_RISING;
    for (int k = 0; k < STRIKABLE; k++) {
        Enemy *part = &g->enemy[k];
        if (k != i && k != e->twin && (e->body < 0 || part->body != e->body)) continue;
        if (dies) part->slain = true;
        else if (k != e->twin || k > i || shared) part->stun = 1;
    }
}

static bool can_strike(const Enemy *e) {
    return e->built && e->type != KIND_TOWERTOP && !e->slain && !e->hidden && !e->drop;
}

/* The original loses count when a blow doesn't kill. It goes on to the next enemy's place,
 * but starts again near the first for whose turn it is, so what the sword touches next
 * is the place of one and the health of another. */
static void sword_strikes_wrong(Game *g, Sword *sword, uint8_t strength) {
    const int x = sword->x;
    const uint8_t y = sword->y;
    const bool mace = is_mace(g, sword);
    enum { TALL_END = 5 }; /* the lower halves come first */
    const int which = sword == &g->second;
    for (int turn = 0, place = 0; turn < STRIKABLE && place < ENEMY_MAX; turn++, place++) {
        Enemy *at = &g->enemy[place], *e = &g->enemy[turn];
        if (!can_strike(e) || !touches_sword(g, at, x, y, mace)) continue;
        *sword = (Sword){ 0 };
        if (place == turn || e->body >= 0) {
            strike(g, turn, strength);
        } else { /* one loses the health, or dies, and the other blinks */
            const int half = turn < TALL_END ? turn + TWIN_APART : turn - TWIN_APART;
            e->slain = wound(e, blow(g, false, strength));
            if (!e->slain) at->stun = 1;
            if (e->slain && at->twin >= 0 && half >= 0) g->enemy[half].slain = true;
            if (!e->slain && at->twin > place) g->enemy[at->twin].stun = 1;
        }
        if (!e->slain) turn = which;
    }
}

/* A sword hurts everything it touches, but a creature of several parts only once. */
static void sword_strikes(Game *g, Sword *sword, uint8_t strength) {
    if (!sword->active) return;
    if (!change_on(g, CHANGE_TWO_AT_ONCE)) {
        sword_strikes_wrong(g, sword, strength);
        return;
    }
    const int x = sword->x;
    const uint8_t y = sword->y;
    const bool mace = is_mace(g, sword);
    int struck_body = -1;
    bool struck[ENEMY_MAX] = { false };
    for (int i = 0; i < STRIKABLE; i++) {
        const Enemy *e = &g->enemy[i];
        if (!can_strike(e) || !touches_sword(g, e, x, y, mace)) continue;
        *sword = (Sword){ 0 };
        if (e->body >= 0 && e->body == struck_body && !is_boss_room(g->room.id)) continue; /* a boss takes one for each part */
        if (change_on(g, CHANGE_TALL) && e->twin >= 0 && struck[e->twin]) continue;
        struck_body = e->body;
        struck[i] = true;
        strike(g, i, strength);
    }
}

/* An enemy the blue crystal can strike; the first part stands for all of a creature. */
static bool in_crystals_reach(const Game *g, int i) {
    const Enemy *e = &g->enemy[i];
    const bool rest = (e->body >= 0 && e->body != i) || (e->twin >= 0 && e->twin < i);
    return e->built && e->type != KIND_TOWERTOP && !rest && !e->slain && !e->hidden && !e->drop;
}

bool enemies_in_crystals_reach(const Game *g) {
    for (int i = 0; i < STRIKABLE; i++) if (in_crystals_reach(g, i)) return true;
    return false;
}

/* The blue crystal deals a blow of the sword to four enemies in sight. (The original
 * has a routine for this but never calls it, so there the crystal does nothing.) */
static void crystal_strikes(Game *g, uint8_t strength) {
    enum { STRUCK = 4 };
    if (!change_on(g, CHANGE_BLUE_CRYSTAL) || !g->inv.blue_crystal) return;
    g->inv.blue_crystal = false;
    for (int i = 0, struck = 0; i < STRIKABLE && struck < STRUCK; i++) {
        if (!in_crystals_reach(g, i)) continue;
        strike(g, i, strength);
        struck++;
    }
}

void enemies_struck(Game *g, const Rom *rom) {
    const uint8_t strength = (uint8_t)sword_strength(rom, sword_kind(g));
    for (int i = 0; i < ENEMY_MAX; i++)
        if (g->enemy[i].stun && ++g->enemy[i].stun == STUN_LENGTH) g->enemy[i].stun = 0;
    sword_strikes(g, &g->sword, strength);
    sword_strikes(g, &g->second, strength);
    sword_strikes(g, &g->mace, strength);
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
    if (change_on(g, CHANGE_BAR_WALL) && g->room.mode == MODE_WIDE && way == GO_DOWN && e->view_y + 16 + pixels > STATUS_TOP) {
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

static Move toward_x(const Game *g, const Enemy *e) { return prince_is_right(g, e) ? GO_RIGHT : GO_LEFT; }
static Move toward_y(const Game *g, const Enemy *e) { return prince_is_below(g, e) ? GO_DOWN : GO_UP; }

/* Bobs up and down in place. */
static void move_bobber(Game *g, const Rom *rom, Enemy *e) {
    if ((g->clock & 3) == 0) e->timer++;
    if (e->timer == WAVE_LENGTH) e->timer = 0;
    if (e->timer == 0) e->height = 0; /* a hit can break a bounce off a dot too soon */
    if ((g->clock & 1) == 0) {
        const int8_t dy = (int8_t)table(rom, WAVE, e->timer);
        fly(e, dy < 0 ? GO_UP : GO_DOWN, dy < 0 ? -dy : dy);
        e->height = (uint8_t)(e->height > dy ? e->height - dy : 0);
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

static void sway(Enemy *e, uint8_t by) {
    if (by >= 0xFD) fly(e, GO_LEFT, 0x100 - by);
    else fly(e, GO_RIGHT, by < 2 ? by : 2);
}

/* Streams upward, swaying. */
static void move_riser(Game *g, const Rom *rom, Enemy *e) {
    if ((g->clock & 1) == 0) {
        sway(e, table(rom, WAVE, next(&e->timer, WAVE_LENGTH)));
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

/* Hangs swaying, and rises or sinks toward a line above or below the prince. */
static void move_hanger(Game *g, const Rom *rom, Enemy *e) {
    const int at = next(&e->timer, WAVE_LENGTH);
    sway(e, table(rom, HANGER_SWAY, at ? at : slot(g, e))); /* the original starts each round from its own number */
    if (((g->roll + slot(g, e)) & 7) == 0) {
        const uint8_t line = (uint8_t)(g->y + (g->clock & 1 ? -0x18 : 0x18));
        fly(e, line < e->y ? GO_UP : GO_DOWN, 1);
    }
    e->frame = table(rom, 0xAAC5, fast(g));
}

/* Shoots up out of sight, waits, and comes down again. */
static void move_leaper(Game *g, const Rom *rom, Enemy *e, int up, int wait, int down, int frames) {
    if (e->timer == 0) {
        if (e->y == 0) e->timer = 1;
        else e->y -= (uint8_t)up;
    }
    if (e->timer != 0 && e->timer < wait) e->timer++;
    if (e->timer >= wait) {
        if (e->y < 0xF0) e->y += (uint8_t)down;
        else e->timer = 0;
    }
    e->frame = table(rom, frames, fast(g));
}

/* Runs at the prince, or off to one side. */
static void move_runner(Game *g, const Rom *rom, Enemy *e) {
    if (!e->hidden) {
        const int roll = (g->roll + slot(g, e)) & 15;
        if (roll == 0) e->timer = toward_x(g, e);
        if (roll == 1) e->timer = toward_y(g, e);
        if (roll > 1 && (g->roll & 7) == 0) {
            e->timer++;
        } else if (roll <= 1 || (g->clock & 1)) {
            walk(g, e, (Move)(e->timer & 3), 2);
            if (e->bumped) e->timer++;
        }
    }
    e->frame = table(rom, 0xB05A, medium(g));
}

/* Rises and falls in long waves, resting at the bottom. */
static void move_floater(Game *g, const Rom *rom, Enemy *e) {
    if (e->timer == WAVE_LENGTH) {
        e->timer = 0;
    } else if (e->timer == 0x1C) {
        if (((g->roll + slot(g, e)) & 0x3F) == 0) e->timer++;
    } else {
        const int8_t dy = (int8_t)table(rom, WAVE, e->timer);
        fly(e, dy < 0 ? GO_UP : GO_DOWN, dy < 0 ? -dy : dy);
        if ((g->clock & 7) == 0) e->timer++;
    }
    e->frame = table(rom, 0xAAC5, medium(g));
}

/* Waits, then swoops down and back up. */
static void move_swooper(Game *g, const Rom *rom, Enemy *e) {
    if (e->timer & 0x80) {
        if ((g->clock & 3) == 0) {
            e->timer++;
            const bool back = e->timer & 0x20;
            fly(e, back ? GO_UP : GO_DOWN, 2);
            if (g->room.id < 8) fly(e, back ? GO_LEFT : GO_RIGHT, 2);
        }
    } else if ((uint8_t)(g->roll + slot(g, e)) == 0) {
        e->timer = 0x80;
        e->screen = 0;
    }
    e->frame = table(rom, 0xB126, medium(g));
}

/* Darts about at a slant, and every so often turns on the prince. The heading holds
 * the course in its top two bits, up or down in the next, and a count below. */
static void move_darter(Game *g, const Rom *rom, Enemy *e, int speed) {
    if ((g->roll & 0x1F) == slot(g, e)) e->heading += 0x40;
    if (!e->hidden && (g->clock & 0x1F) == 0) {
        e->heading = prince_is_right(g, e) ? 0 : 0x80;
        if (!prince_is_below(g, e)) e->heading |= 0x20;
    }
    e->heading++;
    const bool left = e->heading & 0x80;
    if (!(e->heading & 0x40)) {
        fly(e, e->heading & 0x20 ? GO_UP : GO_DOWN, speed);
        if (left ? e->x >= 9 : e->x < 0xF7) fly(e, left ? GO_LEFT : GO_RIGHT, speed);
    }
    e->frame = table(rom, left ? 0xAC85 : 0xAC89, fast(g));
}

/* Throws whatever is not already in the air, now and then. */
static void throw_shot(Game *g, const Rom *rom, const Enemy *e, int way, bool lob) {
    Shot *s = &g->shot;
    Enemy *flying = &g->enemy[SHOT_SLOT];
    if (g->asleep || s->straight || s->lobbed || (g->roll & 0x1E)) return;
    flying->screen = e->screen;
    flying->x = e->x;
    flying->above = e->above;
    flying->y = (uint8_t)(e->y + (lob ? 8 : 0));
    flying->frame = change_on(g, CHANGE_SHOT_PICTURE) ? table(rom, 0xBD1E, 0) : 0; /* the original starts it as something else */
    s->way = (uint8_t)(lob ? g->clock & 7 : way);
    s->straight = !lob;
    s->lobbed = lob;
    s->flown = 0;
}

typedef enum { ALL_WAYS, UP_AND_DOWN, SIDE_TO_SIDE } Paths;

/* A creature in two halves that march together. The first two in a room throw things. */
static void move_marcher(Game *g, const Rom *rom, Enemy *e, bool keeps_in, Paths paths) {
    if (e->hidden) return;
    Enemy *half = &g->enemy[e->twin];
    const bool spellbound = g->inv.spell[SPELL_FIGURE];
    if (spellbound) { /* the Figure keeps it marching on the spot */
    } else if (keeps_in && (g->clock & 1)) {
        if (e->view_x < sight_left(g) + 0x08) e->timer = 0;
        else if (e->view_x >= sight_right(g) - 0x18) e->timer = 1;
    } else {
        const Move way = paths == ALL_WAYS ? (Move)(e->timer & 3) : (Move)((e->timer & 1) + (paths == UP_AND_DOWN ? GO_UP : GO_RIGHT));
        walk(g, e, way, 1);
        if (e->bumped) {
            e->timer++;
        } else {
            fly(half, way, 1);
            const int roll = (g->roll + slot(g, e)) & 0x3F;
            if (roll == 0x01) e->timer = toward_x(g, e);
            if (roll == 0x1F) e->timer = prince_is_below(g, e) ? GO_UP : GO_DOWN; /* away from him */
        }
    }
    const int faces = paths == ALL_WAYS ? e->timer & 3 : (e->timer & 1) + (paths == UP_AND_DOWN ? 2 : 0);
    e->frame = table(rom, 0xB3EB, faces * 4 + slow(g));
    half->frame = table(rom, 0xB3FB, faces * 4 + slow(g));
    if (!spellbound && (g->clock & 3) == slot(g, e)) {
        g->shot.speed = 4;
        throw_shot(g, rom, e, e->timer & 3, false);
    }
}

/* Clings to a side wall, and at times rushes across to the other. */
static void move_clinger(Game *g, const Rom *rom, Enemy *e, int speed) {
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

/* Drifts up and down the shaft, swaying. */
static void move_shaft_drifter(Game *g, const Rom *rom, Enemy *e) {
    e->heading++;
    if ((g->clock & 3) == 0) next(&e->timer, WAVE_LENGTH);
    if ((g->clock & 1) == 0) {
        const uint8_t dx = table(rom, WAVE, e->timer);
        if (dx == 1 || dx == 2) fly(e, GO_RIGHT, dx);
        if (dx == 0xFF || dx == 0xFE) fly(e, GO_LEFT, 0x100 - dx);
    }
    fly(e, e->heading & 0x40 ? GO_DOWN : GO_UP, 1);
    e->frame = table(rom, 0xB534, slow(g));
}

/* Not a creature: what stands on the castle roof, in two pieces. */
static void move_towertop(Game *g, const Rom *rom, Enemy *e) {
    e[0].frame = table(rom, 0xB56C, slow(g));
    e[1].frame = table(rom, 0xB570, slow(g));
}

/* Crosses the shaft from side to side, dipping now and then. */
static void move_crosser(Game *g, const Rom *rom, Enemy *e, int speed) {
    enum { DIPPING = 0x40 };
    const int me = slot(g, e);
    if (!(e->heading & DIPPING)) {
        if ((g->roll & 0x3F) == me) {
            /* The original compares its sprite number with the prince's place. */
            if (!e->hidden) e->timer = (change_on(g, CHANGE_CROSSER) ? e->view_x : e->frame) < g->x;
        } else if ((g->clock & 0x3F) == me) {
            e->timer++;
        }
        if (!(g->clock & 1) && (g->roll & 0x7F) == me) e->heading = DIPPING;
    }
    if (e->heading & DIPPING) {
        if ((e->heading & 0x3E) == 0x3E) {
            e->heading = 0;
        } else {
            e->heading++;
            fly(e, e->heading & 0x20 ? GO_UP : GO_DOWN, 2);
        }
    }
    const bool right = e->timer & 1;
    if (right ? e->x < 0xF0 : e->x >= 0x10) fly(e, right ? GO_RIGHT : GO_LEFT, speed);
    e->frame = table(rom, right ? 0xAC89 : 0xAC85, fast(g));
}

/* Hovers through walls after the prince. One kind is made of four parts. */
static void move_hoverer(Game *g, const Rom *rom, Enemy *e, int parts, int speed, int frames) {
    if (!e->hidden) {
        const int roll = (g->roll + slot(g, e)) & 0x1F;
        if (roll == 0) {
            e->timer = g->x < e->view_x;
        } else if (roll == 1) {
            e->timer = g->y < e->view_y ? 2 : 3;
        } else {
            for (int i = 0; i < parts; i++) fly(&e[i], (Move)(e->timer & 3), speed);
            if (e->view_x < sight_left(g) + 0x20) e->timer = 0;
            else if (e->view_x >= sight_right(g) - 0x30) e->timer = 1;
        }
    }
    for (int i = 0; i < parts; i++) e[i].frame = table(rom, frames, i * 16 + (g->clock & 15));
}

/* Stands still and throws things in all directions. */
static void move_turret(Game *g, const Rom *rom, Enemy *e) {
    g->shot.speed = 6;
    if (((g->clock + slot(g, e)) & 3) == 0) throw_shot(g, rom, e, g->clock & 7, false);
    e->frame = table(rom, 0xBDB0, slow(g));
}

/* Walks about throwing things. */
static void move_thrower(Game *g, const Rom *rom, Enemy *e, bool lobs) {
    static const uint8_t ways[4] = { GO_RIGHT, GO_LEFT, GO_DOWN, GO_UP };
    if (!e->hidden) {
        const int beat = (g->clock + slot(g, e)) & 7, roll = (g->roll + slot(g, e)) & 7;
        if ((beat & 3) == 0) {
            g->shot.speed = 4;
            throw_shot(g, rom, e, g->clock & 7, lobs);
        }
        if (beat == 0) e->timer++;
        if (roll == 0) e->timer = prince_is_right(g, e) ? 0 : 1;
        if (roll == 1) e->timer = prince_is_below(g, e) ? 2 : 3;
        walk(g, e, (Move)ways[e->timer & 3], 1);
    }
    e->frame = table(rom, 0xBE64, slow(g));
}

/* Flutters after the prince half of the time, and at random the other half. */
static void move_flutterer(Game *g, const Rom *rom, Enemy *e) {
    if (((g->clock + slot(g, e)) & 0x20) || e->hidden) {
        if (((g->roll + slot(g, e)) & 0x2F) == 0) e->heading++;
    } else {
        e->heading = prince_is_right(g, e) ? 0 : 2;
    }
    const int mode = e->heading & 3;
    if ((mode & 1) == 0) fly(e, mode ? GO_LEFT : GO_RIGHT, 2);
    const uint8_t y = (uint8_t)(e->y + table(rom, 0xBF11, g->clock & 7 ? e->timer & 7 : 0));
    if (y >= 0x20 && y < 0xB0) e->y = y;
    if ((g->roll & 7) == 0) e->timer++;
    e->frame = table(rom, mode >= 2 ? 0xBF19 : 0xBF1D, fast(g));
}

/* A head that circles above its body and spits. */
static void move_head(Game *g, const Rom *rom, Enemy *e) {
    enum { CIRCLE = 0x40, ACROSS = 0xC08E, ALONG = 0xC0CE, FRAMES = 0xC10E, WAYS = 0xC196 };
    if ((g->clock & 3) == 0) {
        const int across = table(rom, ACROSS, e->timer);
        next(&e->timer, CIRCLE);
        const int along = table(rom, ALONG, next(&e->heading, CIRCLE));
        if (across) fly(e, across == 1 ? GO_RIGHT : GO_LEFT, 1);
        if (along) fly(e, along == 1 ? GO_DOWN : GO_UP, 1);
    }
    const int quarter = e->heading >> 4 & 3;
    e[0].frame = table(rom, FRAMES, quarter);
    g->shot.speed = 2;
    throw_shot(g, rom, e, table(rom, WAYS, quarter), false);
    const bool braced = e->heading >= 0x1C && e->heading < 0x28;
    e[1].frame = 0x72;
    e[2].frame = 0x73;
    e[3].frame = braced ? 0x7A : 0x74;
    e[4].frame = braced ? 0x7B : 0x75;
}

/* One of a pair of posts that close in from the sides as the prince comes up. */
static void move_gate(Game *g, const Rom *rom, Enemy *e, Move way) {
    enum { WATCHING, READY, CLOSING, CLOSED = 0x1A, WATCH_AT = 0x90, CLOSE_AT = 0x78 };
    if (e->hidden) return;
    if (e->timer == WATCHING) {
        if (g->y < WATCH_AT) e->timer = READY;
        else e[0].frame = 0x04, e[1].frame = 0x03;
    }
    if (g->inv.magic_key) {
        e[0].frame = 0x04;
        e[1].frame = 0x03;
        return;
    }
    if (e->timer == READY) {
        if (g->y < CLOSE_AT) e->timer = CLOSING;
        else e[0].frame = 0x05, e[1].frame = 0x03;
    }
    if (e->timer < CLOSING) return;
    e[0].frame = 0x05;
    if (e->timer < CLOSED) {
        e->timer++;
        fly(&e[0], way, 1);
        fly(&e[1], way, 1);
        e[0].frame = table(rom, 0xC260, fast(g));
    }
    e[1].frame = 0x03;
}

/* Sits in place, closed or gaping, and lobs things. */
static void move_mortar(Game *g, const Rom *rom, Enemy *e) {
    g->shot.speed = 0xFF;
    throw_shot(g, rom, e, 0, true);
    if ((g->roll & 0x3F) == 0) e->heading++;
    static const uint8_t closed[4] = { 0x80, 0x81, 0x86, 0x87 };
    for (int i = 0; i < 4; i++) e[i].frame = e->heading & 4 ? table(rom, 0xC3AB, i * 4 + slow(g)) : closed[i];
}

/* Carries the shot along until it leaves the screen. On a wide picture it goes no farther
 * than the NES's is wide, like his swords; what is lobbed comes down long before. */
static void move_shot(Game *g, const Rom *rom) {
    static const uint8_t across[8] = { GO_RIGHT, GO_LEFT, 0, 0, GO_RIGHT, GO_LEFT, GO_RIGHT, GO_LEFT };
    static const uint8_t along[8] = { 0, 0, GO_UP, GO_DOWN, GO_UP, GO_UP, GO_DOWN, GO_DOWN };
    /* How far a lobbed shot drifts to the side: which way, and for how long. */
    static const struct { uint8_t way, until; } drift[8] = {
        { GO_LEFT, 0x10 }, { GO_LEFT, 0x20 }, { 0, 0 }, { GO_RIGHT, 0x10 }, { GO_RIGHT, 0x20 }, { GO_RIGHT, 0x30 }, { GO_LEFT, 0x30 }, { GO_RIGHT, 0x40 },
    };
    enum { LOB_HEIGHT = 0xBB95, DIAGONAL = 0xB3, RANGE = SCREEN_COLS * 8 };
    Shot *s = &g->shot;
    Enemy *e = &g->enemy[SHOT_SLOT];
    if (!s->straight && !s->lobbed) return;
    if (e->view_y < 0x08 || e->view_y >= 0xE8 || e->view_x < sight_left(g) + 0x08 || e->view_x >= sight_right(g) - 0x10 || (sight_extra(g) && s->flown + s->speed > RANGE)) {
        e->screen = e->above = OFF_SCREEN;
        s->straight = false;
        s->lobbed = 0;
        return;
    }
    if (s->lobbed) {
        if ((g->clock & 1) == 0) s->lobbed++;
        fly(e, s->lobbed < 8 ? GO_UP : GO_DOWN, table(rom, LOB_HEIGHT, s->lobbed));
        if (s->lobbed < drift[s->way].until) fly(e, (Move)drift[s->way].way, 1);
    } else if (s->way < 4) {
        fly(e, (Move)s->way, s->speed);
    } else {
        s->diagonal_step += DIAGONAL;
        if (s->diagonal_step < DIAGONAL) {
            fly(e, (Move)across[s->way], s->speed);
            fly(e, (Move)along[s->way], s->speed);
        }
    }
    if (s->straight) s->flown += s->speed;
    e->frame = table(rom, 0xBD1E, fast(g));
}

/* Farther from where he came in than a hit can throw him, and not on the spot where it
 * comes up: one who walks in from below and on over it would be thrown out in two hits. */
static bool clear_of_doorway(const Game *g, const Enemy *worm) {
    enum { CLEAR = HURT_LENGTH };
    if (near(worm->x, g->x) && g->y <= worm->y + HIT_SIZE / 2) return false;
    const int dx = g->x - worm->heading, dy = g->y - worm->timer;
    return dx >= CLEAR || dx <= -CLEAR || dy >= CLEAR || dy <= -CLEAR;
}

/* Lies in wait until the prince comes near, rises piece by piece, then swings. */
static void move_worm(Game *g, Enemy *e) {
    enum { SWINGER = 7, RISEN = 0x58 };
    for (int i = 0; i < WORM_LENGTH; i++) e[i].frame = 0;
    if (e->stage == WORM_WAITING && (!worm_waits(g) || clear_of_doorway(g, e))) e->stage = WORM_READY;
    if (e->stage == WORM_READY && g->x >= 0x60 && g->x < 0xA0 && g->y < 0xB0) e->stage = WORM_RISING;
    if (e->stage == WORM_RISING) {
        for (int i = 1; i < WORM_LENGTH; i++)
            if (e[i].y >= WORM_LOWEST - i * 8) fly(&e[i], GO_UP, 1);
        if (e[WORM_LENGTH - 1].y < RISEN) {
            e->stage = WORM_SWINGING;
            e->swing_x = e->swing_y = 40;
        }
    } else if (e->stage == WORM_SWINGING) {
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
    case 0x14: move_phantom(g, rom, e); break;
    case 0x21: move_hopper(g, rom, e, 5); break;
    case 0x22: move_sweeper(g, rom, e, 2); break;
    case 0x3D: move_bouncer(g, rom, e, 0xB816, turn_a); break;
    case 0x3F: move_pacer(g, rom, e); break;
    case KIND_HEART: e->frame = HEART_FRAME; break;
    case 0x46: move_bouncer(g, rom, e, 0xB826, turn_b); break;
    case 0x06: move_towertop(g, rom, e); break;
    case 0x08: case 0x52: move_floater(g, rom, e); break;
    case 0x09: move_swooper(g, rom, e); break;
    case 0x0A: move_darter(g, rom, e, 2); break;
    case 0x23: move_darter(g, rom, e, 3); break;
    case 0x0C: case 0x47: case 0x48: case 0x49: case 0x51: move_marcher(g, rom, e, true, ALL_WAYS); break;
    case 0x24: case 0x4A: move_marcher(g, rom, e, false, ALL_WAYS); break;
    case 0x26: move_marcher(g, rom, e, true, UP_AND_DOWN); break;
    case 0x27: move_marcher(g, rom, e, true, SIDE_TO_SIDE); break;
    case 0x0D: case 0x4E: case 0x4F: move_hoverer(g, rom, e, BODY_PARTS, 1, 0xBA4D); break;
    case 0x42: move_hoverer(g, rom, e, 1, 1, 0xBA8D); break;
    case 0x4C: move_hoverer(g, rom, e, 1, 2, 0xBA9D); break;
    case 0x0E: move_crosser(g, rom, e, 2); break;
    case 0x2F: move_crosser(g, rom, e, 4); break;
    case 0x0F: move_clinger(g, rom, e, 3); break;
    case 0x2E: move_clinger(g, rom, e, 7); break;
    case 0x10: move_shaft_drifter(g, rom, e); break;
    case 0x11: case 0x53: move_runner(g, rom, e); break;
    case 0x12: move_hanger(g, rom, e); break;
    case 0x15: move_leaper(g, rom, e, 2, 0x50, 5, 0xAAC5); break;
    case 0x20: move_leaper(g, rom, e, 7, 0x30, 3, 0xBF95); break;
    case KIND_WORM: move_worm(g, e); break;
    case 0x1D: move_turret(g, rom, e); break;
    case 0x1E: move_thrower(g, rom, e, false); break;
    case 0x25: move_thrower(g, rom, e, true); break;
    case 0x28: move_head(g, rom, e); break;
    case 0x29: move_gate(g, rom, e, GO_RIGHT); break;
    case 0x2A: move_gate(g, rom, e, GO_LEFT); break;
    case 0x2B: move_mortar(g, rom, e); break;
    case 0x1F: move_flutterer(g, rom, e); break;
    default:
        if (is_boss(e->type)) boss_move(g, rom);
        if (is_boss_shot(e->type)) boss_shot_move(g, rom, (int)(e - g->enemy));
        break;
    }
}

void enemies_move(Game *g, const Rom *rom) {
    move_shot(g, rom);
    const bool still = enemies_asleep(g) && g->asleep <= HOLD_FIRE + ASLEEP_LENGTH; /* the first step, unseen, gives them their pictures */
    if (g->asleep) g->asleep--;
    if (still) return;
    if (g->inv.spell[SPELL_FREEZE]) return;
    for (int i = 0; i < ENEMY_MAX; i++) {
        Enemy *e = &g->enemy[i];
        /* Bosses don't stop when hit, and what they throw looks after itself. */
        if (e->built && ((!e->slain && !e->stun) || is_boss_shot(e->type) || (is_boss(e->type) && !e->slain))) move(g, rom, e);
    }
}

static void place(const Game *g, Enemy *e) {
    e->bumped = false;
    if (g->room.mode == MODE_SINGLE) {
        e->hidden = e->screen != 0 || e->above != 0 || e->y >= OFF_SCREEN;
        if (!e->hidden) e->view_x = e->x;
        e->view_y = e->hidden ? OFF_SCREEN : e->y;
        return;
    }
    if (g->room.mode == MODE_TALL) {
        /* The picture's top, in 256-pixel pages counted upward from the foot of the room. */
        const int up = g->screen * SCREEN_ROWS * 8 - g->scroll;
        const uint8_t top = (uint8_t)-up, above = (uint8_t)((up + 255) >> 8), y = e->y - top;
        e->hidden = e->screen != 0 || e->above != (e->y >= top ? above : (uint8_t)(above - 1)) || y >= OFF_SCREEN;
        if (!e->hidden) e->view_x = e->x;
        e->view_y = e->hidden ? OFF_SCREEN : y;
        return;
    }
    if (sight_extra(g)) { /* here a creature comes in dot by dot, not all at once */
        enum { SIZE = 16, HALF = ROOM_WIDTH / 2 };
        const int from = (e->screen - g->screen) * SCREEN_COLS * 8 + e->x - g->scroll;
        const int x = (from + ROOM_WIDTH + HALF) % ROOM_WIDTH - HALF;
        e->hidden = e->y < 0x08 || e->screen >= ROOM_SCREENS || x <= sight_left(g) - SIZE || x >= sight_right(g);
        if (!e->hidden) e->view_x = (int16_t)x;
        e->view_y = e->hidden ? OFF_SCREEN : e->y;
        return;
    }
    const uint8_t x = e->x - g->scroll;
    const int screen = e->x >= g->scroll ? g->screen : (g->screen + 1) & (ROOM_SCREENS - 1);
    e->hidden = e->y < 0x08 || e->screen != screen;
    if (!e->hidden) {
        e->view_x = x;
        e->hidden = x >= 0xF8;
    }
    e->view_y = e->hidden ? OFF_SCREEN : e->y;
}

/* Its place on the screen, or how far off it. */
static void find(const Game *g, const Enemy *e, int *x, int *y) {
    enum { HALF = ROOM_WIDTH / 2 };
    *x = e->x;
    *y = e->y;
    if (g->room.mode == MODE_TALL) *y += g->screen * SCREEN_ROWS * 8 - g->scroll - (int8_t)e->above * 256;
    if (g->room.mode == MODE_WIDE) *x = ((e->screen - g->screen) * 256 + e->x - g->scroll + ROOM_WIDTH + HALF) % ROOM_WIDTH - HALF;
}

/* What it leaves must lie where the prince can walk to, so it comes to him from over a pit or out of a wall. */
static void bring_to_ground(Game *g, Enemy *e) {
    int x, y;
    find(g, e, &x, &y);
    int to_x = x, to_y = y;
    coins_ground(g, &to_x, &to_y);
    const int right = to_x - x, down = to_y - y;
    if (!e->hidden && right > -HIT_SIZE / 2 && right < HIT_SIZE / 2 && down > -HIT_SIZE / 2 && down < HIT_SIZE / 2) return;
    fly(e, right < 0 ? GO_LEFT : GO_RIGHT, right < 0 ? -right : right);
    fly(e, down < 0 ? GO_UP : GO_DOWN, down < 0 ? -down : down);
    place(g, e);
}

/* What it had before he struck it. In the dungeons that can be more than it really had,
 * so that weaker enemies leave no fewer hearts. */
static int full_health(const Game *g, const Rom *rom, const Enemy *e) {
    if (g->room.id == GUARDED_ROOM && e == g->enemy) return rom_byte(rom, BANK_KINDS, GUARD_HP + (unsigned)bells_taken(g));
    return rom_byte(rom, BANK_KINDS, KIND_HP + e->type);
}

/* Coins go by what it really had, or the weaker enemies would make him rich too fast. */
static int coin_health(const Game *g, const Rom *rom, const Enemy *e) {
    return g->room.id == ROOM_MAZE ? maze_health(g, rom, e->type) : full_health(g, rom, e);
}

/* Where the original leaves nothing: one of the things it does leave, each as likely as there. */
static int sure_drop(const Game *g, const Rom *rom, const Enemy *e) {
    enum { ROLLS = 16 };
    int some[ROLLS], count = 0;
    for (int i = 0; i < ROLLS; i++) if (table(rom, DROP_ROLL, i)) some[count++] = table(rom, DROP_ROLL, i);
    return some[((g->seed >> 16) + (unsigned)slot(g, e)) % (unsigned)count];
}

/* A heart or else a coin, by how much health he has left. Of the original's two coins each is as likely as there. */
static int needed_drop(const Game *g, const Rom *rom, int part) {
    enum { ROLLS = 16 };
    const bool heart = leaves_heart(g, part);
    int some[ROLLS], count = 0;
    for (int i = 0; i < ROLLS; i++) {
        const int drop = table(rom, DROP_ROLL, i);
        if (drop && (table(rom, DROP_VALUE, drop) == DROP_HEART) == heart) some[count++] = drop;
    }
    return some[((g->seed >> 16) + (unsigned)part) % (unsigned)count];
}

/* What it leaves lies there for ten seconds, and blinks for the last two. The original's goes after 3.7. */
static int remains_end(const Game *g) { return change_on(g, CHANGE_LINGER) ? REMAINS_END_LONG : REMAINS_END; }

bool drop_blinks(const Game *g, const Enemy *e) {
    return e->slain && e->drop && change_on(g, CHANGE_LINGER) && e->remains > REMAINS_END_LONG - DROP_BLINK && (g->clock >> 2 & 1);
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
        if (change_on(g, CHANGE_SHOWER) && e == g->enemy && is_boss(e->type)) { /* its other parts make way for the coins */
            remove_enemy(e);
            coins_from_boss(g);
            return;
        }
        if (change_on(g, CHANGE_DEPTH) && depth_height(g, e)) { /* what it leaves falls to the floor */
            fly(e, GO_DOWN, depth_height(g, e));
            e->height = 0;
            place(g, e);
        }
        /* A large creature counts once, by its first part. In the original every part may leave something. */
        const int part = (int)(e - g->enemy);
        const bool first = part != SHOT_SLOT && (e->body < 0 || e->body == part) && (e->twin < 0 || e->twin > part);
        const bool always = change_on(g, CHANGE_DROPS) && !is_boss_room(g->room.id);
        if (first && finds_slay(g, part, e->view_x, e->view_y) && !always) {
            remove_enemy(e);
            return;
        }
        int drop = table(rom, DROP_ROLL, (g->roll + slot(g, e)) & 15);
        if (always) drop = !first ? 0 : drop ? drop : sure_drop(g, rom, e);
        if (g->room.id >= 0x3A || drop == 0) {
            remove_enemy(e);
            return;
        }
        if (first && change_on(g, CHANGE_LOW_HEARTS) && !is_boss_room(g->room.id)) drop = needed_drop(g, rom, part);
        if (always) bring_to_ground(g, e);
        e->drop = table(rom, DROP_VALUE, drop);
        if (first && e->drop == DROP_HEART) {
            if (change_on(g, CHANGE_HEARTS)) e->drop = heart_of_enemy(g, part, full_health(g, rom, e));
        } else if (first && change_on(g, CHANGE_COINS)) {
            e->drop = coin_of_enemy(g, part, coin_health(g, rom, e));
            for (int i = 1; i < DROP_COUNT; i++) if (table(rom, DROP_VALUE, i) == e->drop) drop = i; /* a 5 may lie where the original has a 1 */
        }
        e->frame = table(rom, DROP_FRAME, drop);
    }
    if (e->remains >= remains_end(g)) remove_enemy(e);
    else e->remains++;
}

void enemies_place(const Game *g, Enemy *e) { place(g, e); }

void enemies_settle(Game *g, const Rom *rom) {
    for (int i = 0; i < ENEMY_MAX; i++) {
        Enemy *e = &g->enemy[i];
        if (!e->built) continue;
        place(g, e);
        if (e->slain && !e->gone) decay(g, rom, e);
    }
}
