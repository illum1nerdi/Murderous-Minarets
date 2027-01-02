#include "game.h"

#include "bells.h"
#include "chests.h"
#include "ending.h"
#include "finds.h"
#include "links.h"
#include "maze.h"
#include "merchant.h"
#include "shield.h"
#include "shopdoors.h"
#include "treasures.h"
#include "world.h"

#include <string.h>

/* Tables in the original's code bank: sprite numbers by facing and step. */
enum { PRINCE_BOTTOM = 0x9363, PRINCE_TOP = 0x9375, HURT_BOTTOM = 0x9387, HURT_TOP = 0x9399 };

/* A diagonal step advances one pixel on both axes in 179 of 256 steps (about 0.7). */
enum { DIAGONAL_RATE = 0xB3 };

enum {
    X_MIN = 0x0A, X_MAX = 0xE7, SCROLL_LEFT_AT = 0x40, SCROLL_RIGHT_AT = 0xB0,
    SCROLL_UP_AT = 0x50, SCROLL_DOWN_AT = 0xB0 - (240 - STATUS_TOP), ORIGINAL_DOWN_AT = 0xB0,
    TOP_MIN = 0x20, Y_MAX = 0xDF, SWORD_LIFE = 0x80, FADE_CLOCK = 8,
    FIRST_COINS = 50
};

/* The four tiles under the prince: left column (upper, lower), right column. */
enum { UPPER_LEFT, LOWER_LEFT, UPPER_RIGHT, LOWER_RIGHT };

static bool carry(uint8_t *step) {
    unsigned sum = *step + DIAGONAL_RATE;
    *step = (uint8_t)sum;
    return sum > 0xFF;
}

Cell game_cell(const Game *g, int x, int y) {
    int screen = g->screen;
    if (g->room.mode == MODE_TALL) {
        y += g->scroll;
        if (y >= SCREEN_ROWS * 8) {
            y -= SCREEN_ROWS * 8;
            screen--;
        }
    } else {
        x += g->scroll;
        screen += x >> 8;
        x &= 0xFF;
    }
    return (Cell){ y >> 3, (screen & (ROOM_SCREENS - 1)) * SCREEN_COLS + (x >> 3) };
}

int game_screen_under(const Game *g) {
    const int foot = g->y + 8 < SCREEN_ROWS * 8 ? g->y + 8 : SCREEN_ROWS * 8 - 1;
    return game_cell(g, g->x + 8, foot).col / SCREEN_COLS;
}

int game_tile_under(const Game *g, int corner) {
    const Cell cell = game_cell(g, g->x + (corner >= UPPER_RIGHT ? 12 : 4), (uint8_t)(g->y + 8) + (corner & 1) * 8);
    return cell.row < SCREEN_ROWS ? g->room.tile[cell.row][cell.col] : -1;
}

static int terrain_at(const Game *g, int corner) {
    const int tile = game_tile_under(g, corner);
    return tile < 0 ? TERRAIN_WALL : g->room.terrain[tile];
}

void game_leave(Game *g, Warp warp) {
    if (g->leaving != LEAVE_NO) return;
    g->warp = warp;
    g->leaving = LEAVE_START;
}

/* Falling is how you leave the ledges; elsewhere the pits are only scenery. */
static bool fall(Game *g) {
    Warp warp;
    if (link_fall(g, &warp)) game_leave(g, warp);
    return true;
}

/* A way out that leads nowhere acts as a wall. */
static bool take_exit(Game *g, const Rom *rom, int kind) {
    Warp warp;
    if (!link_exit(g, rom, kind, &warp) && !maze_exit(g, rom, kind, &warp)) return false;
    game_leave(g, warp);
    return true;
}

static bool past_edge(Game *g, const Rom *rom) {
    const int room = g->room.id;
    if (room < ROOM_START) return fall(g);
    if (g->room.mode == MODE_WIDE) return take_exit(g, rom, 0);
    return room >= 0x39 ? take_exit(g, rom, room) : fall(g);
}

/* Whether this corner lets the prince move; notes slow floors, pits and exits. */
static bool corner_open(Game *g, const Rom *rom, int corner) {
    int t = terrain_at(g, corner);
    if (t == TERRAIN_WALL) return false;
    if (t == TERRAIN_PIT) return ++g->pit_contacts == 2 ? past_edge(g, rom) : true;
    if (t >= TERRAIN_EXIT) {
        if (t == 11 && g->room.id == ROOM_MAZE) {
            Warp warp;
            if (!maze_ring(g, rom, &warp)) return true;
            game_leave(g, warp);
            g->on_ring = true;
            return false;
        }
        if (t == 9) return g->room.id != 0x31 && g->room.id != 0x36 && g->room.id != 0x3D;
        if (t == TERRAIN_DEADLY) {
            if (g->leaving == LEAVE_NO) {
                g->leaving = LEAVE_PLUNGE;
                g->brink = g->y;
            }
            return true;
        }
        if (t == TERRAIN_FLAME) bells_offer(g);
        if (t == TERRAIN_FLAME || t == 11) return true;
        return take_exit(g, rom, t);
    }
    g->through_doorway = false;
    if (t == TERRAIN_DOORWAY) {
        if (g->dir != FACE_NONE && g->dir != FACE_UP && g->dir != FACE_DOWN && g->dir != FACE_DOORWAY) return false;
        g->dir = FACE_DOORWAY;
        g->through_doorway = true;
    } else if (t == TERRAIN_SLOW) {
        g->slowed = !g->inv.boots;
    }
    return g->room.id >= 0x0F && g->y >= 0xC0 ? past_edge(g, rom) : true;
}

/* The original's camera, pushed along by the prince. */
static void scroll_right(Game *g) {
    if (g->scroll_lag == 0) view_right(g);
    g->scroll_lag = 0;
}

static void scroll_left(Game *g) {
    if (g->scroll_lag != 0) view_left(g);
    g->scroll_lag = 1;
}

static void scroll_down(Game *g) {
    if (g->scroll_lag == 0) view_down(g);
    g->scroll_lag = 0;
}

static void scroll_up(Game *g) {
    if (g->scroll_lag != 0) view_up(g);
    g->scroll_lag = 1;
}

static bool pixel(Game *g, Facing way) {
    /* The camera that looks ahead moves by itself, after him. */
    const RoomMode mode = change_on(g, CHANGE_LOOK_AHEAD) ? MODE_SINGLE : g->room.mode;
    const bool sooner = change_on(g, CHANGE_CAMERA);
    switch (way) {
    case FACE_RIGHT:
        if (g->x >= X_MAX) return false;
        if (mode != MODE_WIDE || g->x < SCROLL_RIGHT_AT) g->x++; else scroll_right(g);
        return true;
    case FACE_LEFT:
        if (g->x < X_MIN) return false;
        if (mode != MODE_WIDE || g->x >= SCROLL_LEFT_AT) g->x--; else scroll_left(g);
        return true;
    case FACE_UP:
        if ((uint8_t)(g->y - 16) < TOP_MIN) return false;
        if (mode != MODE_TALL || g->y >= SCROLL_UP_AT) g->y--; else scroll_up(g);
        return true;
    default:
        if (g->y >= Y_MAX) return false;
        /* The status bar hides what lies ahead, so the camera moves sooner than the
         * original's, and stops with the foot of the room at the foot of the picture. */
        if (mode != MODE_TALL || g->y < (sooner ? SCROLL_DOWN_AT : ORIGINAL_DOWN_AT) ||
            (sooner && g->screen == 0 && g->scroll == 0)) g->y++;
        else scroll_down(g);
        return true;
    }
}

/* One axis of movement. On slow floors two pixels are taken every third call. */
static bool walk(Game *g, Facing way) {
    if (way == FACE_RIGHT || way == FACE_LEFT) g->last_h = way == FACE_RIGHT ? 1 : 2;
    else g->last_v = way == FACE_UP ? 1 : 2;
    if (!g->slowed) return pixel(g, way);
    if (++g->slow_step != 3) return true;
    g->slow_step = 0;
    return pixel(g, way) && pixel(g, way);
}

/* Turning from one axis to the other spends a step settling the old one. */
static bool settle_vertical(Game *g) {
    if (g->last_v == 0) return false;
    g->y += g->last_v == 1 ? 1 : -1;
    g->last_v = 0;
    return true;
}

static bool settle_horizontal(Game *g) {
    if (g->x >= X_MAX || g->x < X_MIN || g->last_h == 0) return false;
    g->x += g->last_h == 1 ? 1 : -1;
    g->last_h = 0;
    return true;
}

/* Marks the screen under the prince's feet on the map. */
static void note_visit(Game *g) {
    if (g->room.id == ROOM_MAZE) {
        map_visit(&g->map, ROOM_MAZE, g->map.cell);
        return;
    }
    map_visit(&g->map, g->room.id, game_screen_under(g));
}

/* Three blocked corners mean the prince is wedged: push him toward the open one. */
static bool unwedge(Game *g) {
    if (g->room.id == ROOM_START || g->x >= X_MAX || g->x < X_MIN) return false;
    int blocked = 0, open = -1;
    for (int i = 0; i < 4; i++) {
        int t = terrain_at(g, i);
        if (t == TERRAIN_WALL || t == TERRAIN_DOORWAY) blocked++;
        if (t != TERRAIN_WALL && open < 0) open = i;
    }
    if (blocked != 3 || open < 0) return false;
    g->x += open >= UPPER_RIGHT ? 1 : -1;
    g->y += open & 1 ? 1 : -1;
    return true;
}

/* Whether he stands on plain floor with no deadly edge near. */
static bool safe_ground(const Game *g) {
    for (int corner = 0; corner < 4; corner++) {
        const int t = terrain_at(g, corner);
        if (t != TERRAIN_FLOOR && t != TERRAIN_SLOW) return false;
    }
    /* His corners are 8 apart, as wide as a tile, so this misses none. */
    for (int y = g->y + 8 - FALL_CLEAR; y <= g->y + 16 + FALL_CLEAR; y += 8) {
        for (int x = g->x + 4 - FALL_CLEAR; x <= g->x + 12 + FALL_CLEAR; x += 8) {
            const Cell cell = game_cell(g, x, y);
            if (cell.row >= 0 && cell.row < SCREEN_ROWS && g->room.terrain[g->room.tile[cell.row][cell.col]] == TERRAIN_DEADLY) return false;
        }
    }
    return true;
}

/* Remembers where to put him after a fall. */
static void note_footing(Game *g) {
    g->footing.x = g->x;
    g->footing.y = g->y;
    g->footing.screen = g->screen;
    g->footing.scroll = g->scroll;
}

/* The nearest spot straight in from where he fell that is clear of the edge. */
static bool step_back(Game *g) {
    enum { MOST = 24, OVERLAP = 8, LOWEST = 0xB8 }; /* he fell with a foot over the edge, and maybe one in a wall beside it: too little to cross either */
    static const int8_t dx[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, dy[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
    const uint8_t x = g->x, y = g->brink;
    uint8_t shut = 0; /* a bit for each way with a wall or another edge in it */
    for (int far = 1; far <= MOST; far++) {
        for (int way = 0; way < 8; way++) {
            const int to_x = x + dx[way] * far, to_y = y + dy[way] * far;
            if (shut >> way & 1) continue;
            g->x = (uint8_t)to_x;
            g->y = (uint8_t)to_y;
            bool open = to_x >= X_MIN && to_x < X_MAX && to_y >= TOP_MIN + 16 && to_y < LOWEST;
            for (int corner = 0; open && corner < 4; corner++) {
                const int t = terrain_at(g, corner);
                open = far <= OVERLAP || t == TERRAIN_FLOOR || t == TERRAIN_SLOW;
            }
            if (!open) shut |= (uint8_t)(1 << way);
            else if (safe_ground(g)) return true;
        }
    }
    return false;
}

/* Back up from a fall: a few pixels in from the edge, or if there is no room for that,
 * where he last stood clear of it, with the view as it was there. */
static void regain_footing(Game *g, const Rom *rom) {
    if (!step_back(g)) {
        g->x = g->footing.x;
        g->y = g->footing.y;
        g->screen = g->footing.screen;
        g->scroll = g->footing.scroll;
    }
    g->scroll_lag = g->last_h = g->last_v = 0;
    camera_enter(g);
    g->frame_bottom = 0x2C;
    g->frame_top = 0x3C;
    g->frame_between = false;
    g->shown_dir = FACE_DOWN;
    g->sword = g->second = g->mace = (Sword){ 0 };
    g->hurt = 0;
    g->leaving = LEAVE_NO;
    enemies_settle(g, rom); /* they stay where they are in the room */
}

int hurt_length(const Game *g) {
    return change_on(g, CHANGE_KNOCKBACK) ? HURT_LENGTH_HALF : HURT_LENGTH;
}

bool game_blinks(const Game *g) {
    /* Not while all else waits: he would stay away, or blink on and on. */
    if (!g->hit_safe || g->hurt || g->leaving != LEAVE_NO || g->found_clock || g->bell_scene != BELL_NONE || g->ending) return false;
    return g->clock >> 1 & 1;
}

static void animate(Game *g, const Rom *rom) {
    g->shown_dir = g->dir;
    int i = (g->dir - 1) * 2 + (g->clock >> 3 & 1);
    const bool reeling = g->hurt && g->hurt != hurt_length(g) - 1;
    g->frame_bottom = rom_byte(rom, 0, (reeling ? HURT_BOTTOM : PRINCE_BOTTOM) + i);
    g->frame_top = rom_byte(rom, 0, (reeling ? HURT_TOP : PRINCE_TOP) + i);
    g->frame_between = g->clock >> 2 & 1;
}

/* Facings by direction buttons: as pressed, pushed back by a hit, and the way he
 * throws meanwhile. */
static const uint8_t facing[16] = {
    FACE_NONE, FACE_UP, FACE_DOWN, FACE_NONE, FACE_LEFT, FACE_UP_LEFT, FACE_DOWN_LEFT, FACE_NONE,
    FACE_RIGHT, FACE_UP_RIGHT, FACE_DOWN_RIGHT, FACE_NONE, FACE_NONE, FACE_NONE, FACE_NONE, FACE_NONE,
};
static const uint8_t pushed[16] = {
    FACE_DOWN, FACE_DOWN, FACE_UP, FACE_NONE, FACE_RIGHT, FACE_UP_RIGHT, FACE_DOWN_RIGHT, FACE_NONE,
    FACE_LEFT, FACE_UP_LEFT, FACE_DOWN_LEFT, FACE_NONE, FACE_NONE, FACE_NONE, FACE_NONE, FACE_NONE,
};

static bool over_hole(const Game *g, int dx, int dy) {
    for (int corner = 0; corner < 4; corner++)
        if (maze_hole(g, g->x + dx + (corner >= UPPER_RIGHT ? 12 : 4), g->y + dy + 8 + (corner & 1) * 8)) return true;
    return false;
}

/* Whether a hit is about to throw him into a dungeon. Not if he was already walking in. */
static bool stops_at_hole(const Game *g, int v, int h) {
    if (!g->hurt || !change_on(g, CHANGE_HOLE_STOP) || over_hole(g, 0, 0)) return false;
    const int dx = h == FACE_RIGHT ? 1 : h ? -1 : 0, dy = v == FACE_DOWN ? 1 : v ? -1 : 0;
    return over_hole(g, dx, dy) || (g->slowed && over_hole(g, dx * 2, dy * 2)); /* slow floors take two at a time */
}

static void move_prince(Game *g, const Rom *rom, uint8_t buttons) {
    /* By facing: vertical part, horizontal part, and the corners that lead. */
    static const struct { uint8_t v, h, count, corner[3]; } moves[] = {
        [FACE_RIGHT] = { 0, FACE_RIGHT, 2, { UPPER_RIGHT, LOWER_RIGHT } },
        [FACE_LEFT] = { 0, FACE_LEFT, 2, { UPPER_LEFT, LOWER_LEFT } },
        [FACE_UP] = { FACE_UP, 0, 2, { UPPER_LEFT, UPPER_RIGHT } },
        [FACE_DOWN] = { FACE_DOWN, 0, 2, { LOWER_LEFT, LOWER_RIGHT } },
        [FACE_UP_RIGHT] = { FACE_UP, FACE_RIGHT, 3, { UPPER_LEFT, UPPER_RIGHT, LOWER_RIGHT } },
        [FACE_UP_LEFT] = { FACE_UP, FACE_LEFT, 3, { UPPER_LEFT, UPPER_RIGHT, LOWER_LEFT } },
        [FACE_DOWN_RIGHT] = { FACE_DOWN, FACE_RIGHT, 3, { LOWER_LEFT, UPPER_RIGHT, LOWER_RIGHT } },
        [FACE_DOWN_LEFT] = { FACE_DOWN, FACE_LEFT, 3, { UPPER_LEFT, LOWER_LEFT, LOWER_RIGHT } },
    };
    if (unwedge(g)) return;
    g->pit_contacts = 0;
    note_visit(g);
    g->slowed = false;
    const uint8_t held = g->hurt_buttons >> 4;
    if (!g->hurt) g->dir = facing[buttons >> 4];
    else if (g->hurt != hurt_length(g) - 1) g->dir = pushed[held];
    else g->dir = facing[held] ? facing[held] : FACE_UP;
    if (g->dir == FACE_NONE) return;
    if (shield_slows(g)) {
        animate(g, rom);
        return;
    }

    const int way = g->dir;
    const bool diagonal = moves[way].v && moves[way].h;
    if (stops_at_hole(g, moves[way].v, moves[way].h)) {
        animate(g, rom);
        return;
    }
    if (!diagonal && (moves[way].h ? settle_vertical(g) : settle_horizontal(g))) return;
    bool open = !diagonal || g->inv.boots || carry(&g->diagonal_step);
    for (int i = 0; open && i < moves[way].count; i++) open = corner_open(g, rom, moves[way].corner[i]);
    if (g->on_ring) return;
    open = open && !merchant_blocks(g, moves[way].h == FACE_RIGHT ? 1 : moves[way].h ? -1 : 0, moves[way].v == FACE_DOWN ? 1 : moves[way].v ? -1 : 0);
    if (open && (!moves[way].v || walk(g, (Facing)moves[way].v)) && moves[way].h) walk(g, (Facing)moves[way].h);
    animate(g, rom);
}

/* The shops; no swords are thrown there. */
bool game_in_shop(const Game *g) {
    return g->room.id == 0x31 || g->room.id == 0x36 || g->room.id == ROOM_MAZE_SHOP;
}

/* Better gloves throw faster. */
static int sword_speed(const Game *g) {
    return g->inv.worn[WORN_GLOVES] ? 3 + g->inv.worn[WORN_GLOVES] - ITEM_GLOVES : 2;
}

/* How many steps a sword flies, however fast. The original's leave its picture before their time is up;
 * on a wide one they go as far as the NES's is wide. */
static int sword_life(const Game *g) {
    enum { FULL = SCREEN_COLS * 8, SHORT = (FULL * 2 + 2) / 3, LONGER = FULL * 3 / 4 };
    const bool throws_short = change_on(g, CHANGE_THROW);
    if (!throws_short && !sight_extra(g)) return SWORD_LIFE;
    const int speed = sword_speed(g), gloves = best_gloves(g);
    const int range = !throws_short || gloves > ITEM_GLOVES ? FULL : gloves ? LONGER : SHORT;
    return (range + speed - 1) / speed;
}

static void fly(const Game *g, Sword *s, uint8_t *diagonal_step) {
    static const int8_t dx[8] = { 1, -1, 0, 0, 1, -1, 1, -1 }, dy[8] = { 0, 0, -1, 1, -1, -1, 1, 1 };
    if (!s->active) return;
    const int speed = sword_speed(g);
    if (s->y < 0x08 || s->y >= (change_on(g, CHANGE_BAR_WALL) ? STATUS_TOP : 0xE8) || s->x < sight_left(g) + 0x08 || s->x >= sight_right(g) - 0x10 || ++s->age >= sword_life(g)) {
        *s = (Sword){ 0 };
    } else if (s->dir < 4 || carry(diagonal_step)) {
        s->x += dx[s->dir] * speed;
        s->y += dy[s->dir] * speed;
    }
}

bool mace_is_sword(const Game *g) {
    return g->inv.spell[SPELL_MACE] && !change_on(g, CHANGE_MACE);
}

/* The magic mace whirls around him. */
static void whirl(Game *g, Sword *mace) {
    Inventory *inv = &g->inv;
    inv->mace_x = (int8_t)(inv->mace_x - (inv->mace_y >> 1));
    inv->mace_y = (int8_t)(inv->mace_y + (inv->mace_x >> 1));
    const unsigned y = (uint8_t)(g->y - MACE_HEIGHT) + (unsigned)(uint8_t)inv->mace_y;
    mace->y = (uint8_t)y;
    const int x = g->x + inv->mace_x + (y > 0xFF); /* a pixel off below him, as in the original */
    mace->x = (int16_t)(sight_extra(g) ? x : (uint8_t)x);
    mace->active = true;
}

static bool pressed(uint8_t *latch, uint8_t button) {
    const bool changed = *latch != button;
    *latch = button;
    return changed && button;
}

static void step_sword(Game *g, uint8_t buttons) {
    if (game_in_shop(g)) return;
    /* The original stops the swords along with the enemies, and he can throw none. */
    if (!change_on(g, CHANGE_GREEN_CRYSTAL) && g->inv.spell[SPELL_FREEZE]) return;
    Sword *s = &g->sword, *second = &g->second;
    g->mace = (Sword){ 0 };
    if (mace_is_sword(g)) {
        whirl(g, s);
        *second = (Sword){ 0 };
    } else {
        if (g->inv.spell[SPELL_MACE]) whirl(g, &g->mace);
        fly(g, s, &g->sword_diagonal_step);
        fly(g, second, &g->second_diagonal_step);
    }

    const bool one = s->active, two = second->active;
    const uint8_t a = buttons & BTN_A;
    if (g->shield) { /* he can't throw; nor does a button held since then throw later */
        g->sword_button = g->second_button = a;
        return;
    }
    const uint8_t held = facing[g->hurt_buttons >> 4], way = !g->hurt ? g->shown_dir : held ? held : FACE_UP;
    const Sword thrown = { .active = way != FACE_DOORWAY, .x = g->x, .y = g->y, .dir = (uint8_t)(way - 1) };
    const int shot = g->inv.worn[WORN_SHOT];
    if (!s->active && pressed(&g->sword_button, a) && thrown.active) {
        if (shot != ITEM_PARALLEL_SHOT) {
            *s = thrown;
        } else if (!second->active) {
            /* By direction: where the two start, from the prince. */
            static const struct { int8_t x, y, second_x, second_y; } start[8] = {
                { 0, -6, 0, 6 }, { 0, -6, 0, 6 }, { -6, 0, 6, 0 }, { -6, 0, 6, 0 },
                { -6, 0, 0, 6 }, { 6, 0, 0, 6 }, { 0, -6, -6, 0 }, { 0, -6, 6, 0 },
            };
            *s = *second = thrown;
            s->x += start[thrown.dir].x;
            s->y += start[thrown.dir].y;
            second->x += start[thrown.dir].second_x;
            second->y += start[thrown.dir].second_y;
        }
    }
    if (shot == ITEM_DOUBLE_SHOT && s->active && !second->active && pressed(&g->second_button, a) && thrown.active) *second = thrown;
    if ((s->active && !one) || (second->active && !two)) g->effect = SOUND_THROW;
}

/* The original goes on from a password. It holds his bells, his most health, what he
 * wears, the Magic Key and the Hyper Boots, but not his hands or what he has picked up. */
static void forget(Game *g, const Rom *rom) {
    Inventory *inv = &g->inv;
    memset(inv->carried, 0, sizeof inv->carried);
    inv->agate = inv->blue_crystal = false;
    defense_settle(g, rom);
    for (int room = 0; room < ROOM_COUNT; room++)
        if (!is_heart_room(room) || !change_on(g, CHANGE_HEARTS_ONCE)) g->hearts_taken &= ~((uint64_t)1 << room);
    g->bells_again = g->again_burned; /* it has a bit for each tower */
    g->maze_treasures_taken = 0;
    memset(g->map.chests_broken, 0, sizeof g->map.chests_broken);
}

/* After dying he is back in the first room with half his Ludder, but no more than MOST_LEFT.
 * The original takes all of it, and gives him a new game's if he has no bell yet. */
static void start_over(Game *g, const Rom *rom) {
    enum { MOST_LEFT = 200 };
    if (change_on(g, CHANGE_HALF_LUDDER)) {
        g->coins -= g->coins / 2;
        if (g->coins > MOST_LEFT) g->coins = MOST_LEFT;
    } else g->coins = g->bells_taken ? 0 : FIRST_COINS;
    if (!change_on(g, CHANGE_KEEP)) forget(g, rom);
    g->hp = 100;
    memset(g->inv.spell, 0, sizeof g->inv.spell);
    g->inv.curse = 0;
    game_enter(g, rom, (Warp){ .mode = MODE_WIDE, .room = ROOM_START, .spawn = 0 });
}

static void die(Game *g) {
    g->hp = 0;
    g->hit_safe = 0;
    g->found = g->found_item = g->found_clock = 0; /* taken with his last breath */
    g->leave_clock = 0;
    g->leaving = LEAVE_DEAD;
    g->jingle = SOUND_DEATH;
}

static void step_leaving(Game *g, const Rom *rom) {
    switch (g->leaving) {
    case LEAVE_START:
        g->leave_clock = 0;
        g->leaving = !g->through_doorway ? LEAVE_FADE : g->y < 0x80 ? LEAVE_WALK_UP : LEAVE_WALK_DOWN;
        return;
    case LEAVE_WALK_UP:
    case LEAVE_WALK_DOWN: {
        const bool up = g->leaving == LEAVE_WALK_UP;
        if (g->y == (up ? 0x10 : 0xF0)) {
            g->leaving = LEAVE_ARRIVE;
            return;
        }
        g->y += up ? -1 : 1;
        g->dir = FACE_DOORWAY;
        animate(g, rom);
        return;
    }
    case LEAVE_FADE:
        if (++g->leave_clock % FADE_CLOCK == 0 && ++g->fade == FADE_STEPS) g->leaving = LEAVE_ARRIVE;
        return;
    case LEAVE_PLUNGE: { /* he drops out of the picture, turning */
        enum { TURNING = 0x26, HEAD = 0x10, OUT_OF_SIGHT = 0xF8 };
        if (g->y >= OUT_OF_SIGHT) {
            const bool hurts = change_on(g, CHANGE_FALL);
            if (hurts && g->hp > FALL_HARM) {
                g->hp -= FALL_HARM;
                g->hit_safe = change_on(g, CHANGE_SAFE_TIME) ? HIT_SAFE : 0;
                g->effect = SOUND_HURT;
                regain_footing(g, rom);
            } else if (!necklace_saves(g)) {
                die(g);
            } else if (hurts) {
                regain_footing(g, rom);
            } else {
                game_enter(g, rom, g->entered);
            }
            return;
        }
        g->y++;
        g->frame_bottom = (uint8_t)(TURNING + (g->clock & 0x0E));
        g->frame_top = g->frame_bottom + HEAD;
        g->frame_between = false;
        return;
    }
    case LEAVE_DEAD:
        if (++g->leave_clock % (FADE_CLOCK * 2) == 0 && ++g->fade == FADE_STEPS) start_over(g, rom);
        return;
    default:
        game_enter(g, rom, g->warp);
    }
}

void game_music(Game *g, const Rom *rom) {
    /* For each dungeon, which of the original's eight pieces. From chords without a tune, by slow
     * and even tunes, to the quick and wide ones. Ten dungeons, so two pairs of neighbors share. */
    static const uint8_t piece[ENTRANCE_COUNT] = { 8, 2, 2, 3, 7, 6, 5, 1, 4, 4 };
    /* The shops are silent: the music from before comes back afterwards. */
    if (game_in_shop(g)) return;
    const bool fixed = g->room.id == ROOM_MAZE && change_on(g, CHANGE_DUNGEON_MUSIC);
    g->music = (uint8_t)(fixed ? SOUND_DUNGEON + piece[g->map.dungeon] - 1 : sound_of_room(rom, g->room.id, g->map.cell));
}

void game_enter(Game *g, const Rom *rom, Warp warp) {
    g->entered = warp;
    if (warp.room == ROOM_MAZE) {
        maze_enter(g, rom, warp);
        g->entered.x = g->x; /* where he ends up, for a warp that leaves it open */
        g->entered.y = g->y;
    } else {
        room_load(&g->room, rom, warp.room, (RoomMode)warp.mode, warp.fixed_screen);
        bells_change_room(g, rom);
        shop_door_build(g, rom);
        merchant_clear_floor(g);
        link_arrival(rom, warp.spawn, &g->x, &g->y);
        if (warp.x) g->x = warp.x;
        if (warp.y) g->y = warp.y;
    }
    g->screen = warp.screen;
    g->scroll = g->scroll_lag = 0;
    camera_enter(g);
    note_footing(g);
    note_visit(g);
    if (warp.room != ROOM_MAZE || warp.face_out) { /* walking on into a maze he keeps his stride */
        g->frame_bottom = 0x2C;
        g->frame_top = 0x3C;
        g->frame_between = false;
    }
    if (warp.room != ROOM_MAZE) {
        g->shown_dir = FACE_DOWN;
        g->sword = g->second = g->mace = (Sword){ 0 };
    }
    g->leaving = LEAVE_NO;
    g->fade = 0;
    g->through_doorway = g->on_ring = false;
    g->arriving = true;
    g->hurt = 0;
    g->bell_scene = BELL_NONE;
    g->flash = 0;
    inventory_enter(g);
    enemies_enter(g, rom);
    finds_enter(g);
    for (int i = 0; i < SHOWER_MOST; i++) g->coin[i].value = 0;
    g->chest_smoke = 0;
    g->hands_full = false;
    treasure_place(g, rom, treasure_here(g, rom));
    bells_place_heart(g, rom);
    enemies_place_heart(g, rom);
    game_music(g, rom);
}

void game_start(Game *g, const Rom *rom) {
    const uint32_t seed = g->seed ? g->seed : 1; /* a new game after the first plays out differently */
    const bool original = g->original, new_art = g->new_art, sixteen = g->sixteen;
    const uint16_t extra = g->extra;
    const ChangeBits undone = g->undone;
    memset(g, 0, sizeof *g);
    g->shown_dir = FACE_DOWN;
    g->hp = g->hp_max = 100;
    g->coins = FIRST_COINS;
    inventory_start(&g->inv);
    g->seed = seed;
    g->original = original;
    g->new_art = new_art;
    g->sixteen = sixteen;
    g->extra = extra;
    g->undone = undone;
    change_refresh(g);
    game_enter(g, rom, (Warp){ .mode = MODE_WIDE, .room = ROOM_START, .spawn = 0 });
    g->jingle = SOUND_START;
}

/* The way on from the Final Tower's bosses opens once they and their coins are gone. */
static bool boss_opens_way(Game *g, const Rom *rom) {
    if (g->room.id < ROOM_LAST_BOSSES || g->room.id > ROOM_LAST || !g->enemy[0].gone || coins_lie_about(g)) return false;
    return g->room.id != ROOM_LAST && take_exit(g, rom, TERRAIN_EXIT);
}

static void play(Game *g, const Rom *rom, uint8_t buttons) {
    /* The step that ends a room's loading moves only the sword and the enemies. */
    const bool arriving = g->arriving;
    g->arriving = false;
    if (!arriving) {
        shield_step(g);
        enemies_touch(g);
        coins_touch(g);
        if (g->hp == 0) {
            if (!necklace_saves(g)) die(g);
            return;
        }
        enemies_struck(g, rom);
        chest_struck(g, rom);
        if (bells_watch(g) || ending_watch(g) || boss_opens_way(g, rom)) {
            step_sword(g, buttons);
            return;
        }
    }
    step_sword(g, buttons);
    if (arriving && g->room.id == ROOM_MAZE) g->sword.y = g->second.y = g->mace.y = 0xF0; /* no sword lasts past the first step in a cell */
    enemies_move(g, rom);
    if (arriving) {
        if (g->room.id == ROOM_MAZE) enemies_settle(g, rom);
        return;
    }
    move_prince(g, rom, buttons);
    if (change_on(g, CHANGE_LOOK_AHEAD)) camera_step(g);
    if (g->leaving == LEAVE_NO && !g->hurt && safe_ground(g)) note_footing(g);
    finds_take(g);
    enemies_settle(g, rom);
    coins_move(g);
    inventory_tick(g);
}

void game_step_with(Game *g, const Rom *rom, uint8_t buttons, uint8_t roll) {
    g->buttons = buttons;
    g->roll = roll;
    if (g->leaving != LEAVE_NO || g->found_clock || g->bell_scene != BELL_NONE) g->shield = 0;
    if (finds_hold(g, rom) || bells_hold(g, rom) || ending_hold(g, rom, buttons)) { /* all else waits */ }
    else if (g->leaving != LEAVE_NO) step_leaving(g, rom);
    else play(g, rom, buttons);
    g->clock++;
}

void game_step(Game *g, const Rom *rom, uint8_t buttons) {
    /* The original reads a counter that runs while it waits for the next picture. */
    g->seed ^= g->seed << 13;
    g->seed ^= g->seed >> 17;
    g->seed ^= g->seed << 5;
    game_step_with(g, rom, buttons, (uint8_t)(g->seed >> 8));
    g->played++;
}
