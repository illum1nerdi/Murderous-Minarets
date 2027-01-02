#include "render.h"

#include "art.h"
#include "bells.h"
#include "chests.h"
#include "depth.h"
#include "ending.h"
#include "ending_art.h"
#include "finds.h"
#include "item_art.h"
#include "maze.h"
#include "rich_art.h"
#include "scenery.h"
#include "shopdoors.h"
#include "treasures.h"
#include "world.h"

#include <string.h>

/* Sprite tables in the original's code bank, by sprite number. */
enum { TILE_LEFT = 0xD514, FLAGS_LEFT = 0xD600, TILE_RIGHT = 0xD6EC, FLAGS_RIGHT = 0xD7D8, SWORD_FRAMES = 0x9512, MACE_FRAMES = 0x9525 };

static int pattern(const Room *room, unsigned tile_addr, int x, int y) {
    unsigned a = tile_addr + (unsigned)y;
    return (room->chr[a] >> (7 - x) & 1) | (room->chr[a + 8] >> (7 - x) & 1) << 1;
}

static void sprite_8x16(const Room *room, int tile, int flags, int left, int top, Color out[VIEW_H][VIEW_W]) {
    unsigned base = (tile & 1) * 0x1000u + (tile & 0xFE) * 16u;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 8; x++) {
            int px = left + x, py = top + y;
            if (px < 0 || px >= VIEW_W || py < 0 || py >= VIEW_H) continue;
            int sy = flags & 0x80 ? 15 - y : y, sx = flags & 0x40 ? 7 - x : x;
            int c = pattern(room, base + (sy & 8) * 2u, sx, sy & 7);
            if (c) out[py][px] = room->palette[16 + (flags & 3) * 4 + c];
        }
    }
}

int sprite_pixel(const Room *room, const Rom *rom, int number, int x, int y) {
    const bool right = x >= 8;
    const int tile = rom_byte(rom, 0, (unsigned)((right ? TILE_RIGHT : TILE_LEFT) + number)), flags = rom_byte(rom, 0, (unsigned)((right ? FLAGS_RIGHT : FLAGS_LEFT) + number));
    const int sy = flags & 0x80 ? 15 - y : y, sx = flags & 0x40 ? 7 - x % 8 : x % 8;
    return pattern(room, (tile & 1) * 0x1000u + (tile & 0xFE) * 16u + (sy & 8) * 2u, sx, sy & 7);
}

int sprite_palette(const Rom *rom, int number, int x) { return rom_byte(rom, 0, (unsigned)((x >= 8 ? FLAGS_RIGHT : FLAGS_LEFT) + number)) & 3; }

/* The blink steps through the sprite palettes. */
static void sprite_16x16(const Room *room, const Rom *rom, int number, int blink, int x, int y, Color out[VIEW_H][VIEW_W]) {
    sprite_8x16(room, rom_byte(rom, 0, TILE_LEFT + number), rom_byte(rom, 0, FLAGS_LEFT + number) + (blink & 3), x, y, out);
    sprite_8x16(room, rom_byte(rom, 0, TILE_RIGHT + number), rom_byte(rom, 0, FLAGS_RIGHT + number) + (blink & 3), x + 8, y, out);
}


int sprite_color(const Room *room, const Rom *rom, int number, int x, int y) {
    const int flags = rom_byte(rom, 0, (unsigned)((x >= 8 ? FLAGS_RIGHT : FLAGS_LEFT) + number)), c = sprite_pixel(room, rom, number, x, y);
    return c ? room->palette[16 + (flags & 3) * 4 + c] : -1;
}

/* One without a new picture, shaded in the 16-bit graphics. */
static void draw_sprite(const Game *g, const Rom *rom, int number, int blink, int left, int top, Color out[VIEW_H][VIEW_W]) {
    enum { SIZE = 16 };
    if (!art_rich(g)) {
        sprite_16x16(&g->room, rom, number, blink, left, top, out);
        return;
    }
    uint8_t dots[SIZE * SIZE];
    for (int i = 0; i < SIZE * SIZE; i++) {
        const int c = sprite_color(&g->room, rom, number, i % SIZE, i / SIZE);
        dots[i] = c < 0 ? ART_CLEAR : (uint8_t)(c & 63);
    }
    rich_draw(rich_thing(dots, SIZE, SIZE, SIZE, RICH_THING), blink, left, top, out);
}

void render_sprite(const Game *g, const Rom *rom, int number, int x, int y, Color out[VIEW_H][VIEW_W]) { draw_sprite(g, rom, number, 0, x, y, out); }

/* In the original the Fire Magic burns in the last row and the last column of a dungeon. */
static void draw_fires(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    enum { FIRES = 4, FIRE_FRAME = 0x17 };
    static const uint8_t in_row[FIRES][2] = { { 0xC8, 0x70 }, { 0xE8, 0x80 }, { 0x08, 0x80 }, { 0x28, 0x70 } };
    static const uint8_t in_col[FIRES][2] = { { 0x60, 0x58 }, { 0x90, 0x58 }, { 0xA0, 0xC8 }, { 0x50, 0xC8 } };
    enum { ABOVE_BAR = 0xC0 };
    const uint8_t way_out = maze_out(g->map.maze);
    const bool row = g->map.cell / MAZE_SIZE == way_out / MAZE_SIZE;
    if (change_on(g, CHANGE_FIRE_MAGIC)) return; /* the maps show the way out */
    if (!g->inv.fire_magic || g->room.id != ROOM_MAZE || !(row || g->map.cell % MAZE_SIZE == way_out % MAZE_SIZE)) return;
    for (int i = 0; i < FIRES; i++) {
        const uint8_t *at = row ? in_row[i] : in_col[i];
        const int y = at[1] > ABOVE_BAR && change_on(g, CHANGE_BAR) ? ABOVE_BAR : at[1];
        if (g->new_art) art_flame(g, rom, FIRE_FRAME + (g->clock >> 2 & 3), at[0], y, out);
        else sprite_16x16(&g->room, rom, FIRE_FRAME + (g->clock >> 2 & 3), 0, at[0], y, out);
    }
}

void render_health(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    /* Letters of 8 rows with a bit for each dot. */
    enum { BANK_LETTERS = 3, DIGITS = 0xBAB0, SLASH = 0xBBD0, LEFT = 0x60, TOP = 0x19, SIGNS = 7, WHITE = 0x30 };
    const int digits[SIGNS] = { g->hp / 100, g->hp / 10 % 10, g->hp % 10, -1, g->hp_max / 100, g->hp_max / 10 % 10, g->hp_max % 10 };
    for (int i = 0; i < SIGNS; i++) {
        const unsigned letter = digits[i] < 0 ? SLASH : DIGITS + (unsigned)digits[i] * 8;
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++)
                if (rom_byte(rom, BANK_LETTERS, letter + (unsigned)y) >> (7 - x) & 1) out[TOP + y][LEFT + i * 8 + x] = color_faded(WHITE, g->fade);
    }
}

void render_prince(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    const int reel = g->hurt ? g->clock - 1 : 0;
    if (ending_fills_view(g)) return; /* he is among its figures */
    if (game_blinks(g)) return;
    if (g->new_art || g->shield) {
        art_prince(g, rom, reel, out);
    } else {
        sprite_16x16(&g->room, rom, g->frame_top, reel, g->x, g->y - 16, out);
        sprite_16x16(&g->room, rom, g->frame_bottom, reel, g->x, g->y, out);
    }
}

static bool behind_chest(const Game *g) { return chest_here(g) && chest_hides_prince(g); }

static void draw_enemy(const Game *g, const Rom *rom, const Enemy *e, Color out[VIEW_H][VIEW_W]) {
    if (e->slain && e->drop >= FIRST_DEAR_COIN) {
        art_coin(g, e->drop, e->view_x, e->view_y, out);
        return;
    }
    if (!e->slain && e->type == KIND_HEART && heart_is_big(g)) {
        art_big_heart(g, e->view_x, e->view_y, out);
        return;
    }
    if (g->new_art && change_on(g, CHANGE_ENEMIES) && art_enemy(g, rom, e, out)) return;
    const int hearts = e->slain ? drop_hearts(e->drop) : 0;
    for (int k = 0; k < hearts; k++)
        draw_sprite(g, rom, e->frame, 0, e->view_x + heart_places[hearts - 1][k].x, e->view_y + heart_places[hearts - 1][k].y, out);
    if (!hearts) draw_sprite(g, rom, e->frame, e->stun, e->view_x, e->view_y, out);
}

static void draw_coin(const Game *g, const Rom *rom, const Coin *c, Color out[VIEW_H][VIEW_W]) {
    if (!g->new_art && c->value < FIRST_DEAR_COIN) render_sprite(g, rom, c->value == coin_value[0] ? 0x89 : 0x88, c->x, c->y, out);
    else art_coin(g, c->value, c->x, c->y, out);
}

static void draw_sword(const Game *g, const Rom *rom, const Sword *s, Color out[VIEW_H][VIEW_W]) {
    const bool mace = s == &g->mace || (s == &g->sword && mace_is_sword(g));
    const unsigned at = mace ? MACE_FRAMES + (g->clock >> 4 & 3u) : (unsigned)SWORD_FRAMES + s->dir;
    const int frame = rom_byte(rom, 0, at);
    if (!g->new_art) sprite_16x16(&g->room, rom, frame, 0, s->x, s->y, out);
    else if (mace) art_mace(g, rom, s, frame, out);
    else art_sword(g, rom, s, frame, out);
}

/* All that can be in front of something else, each with the line of the view it stands on. */
typedef struct { enum { THING_ENEMY, THING_COIN, THING_SWORD, THING_PEDESTAL } what; int index, foot; } Thing;
enum { THINGS_MOST = ENEMY_MAX + SHOWER_MOST + 4, THING_SIZE = 16 };

/* The hindmost first. Of two on the same line the later one is in front. */
static void add_thing(Thing *list, int *count, Thing thing) {
    int at = (*count)++;
    for (; at > 0 && list[at - 1].foot > thing.foot; at--) list[at] = list[at - 1];
    list[at] = thing;
}

static const Sword *sword_number(const Game *g, int i) { return i == 0 ? &g->second : i == 1 ? &g->sword : &g->mace; }

/* Without depth they all have the same line: the original's order, which is by their slots. */
static int list_things(const Game *g, const Rom *rom, bool no_enemies, Thing list[THINGS_MOST]) {
    const bool depth = change_on(g, CHANGE_DEPTH);
    int count = 0;
    for (int i = ENEMY_MAX - 1; i >= 0 && !no_enemies; i--) {
        const Enemy *e = &g->enemy[i];
        if (!e->built || e->hidden || drop_blinks(g, e)) continue;
        if (e->type == KIND_TREASURE && pedestal_here(g)) continue; /* in the picture of the pedestal */
        const bool flame = g->room.id == 0 && i >= HEART_SLOT; /* part of the courtyard, as is a bell that burns in it */
        add_thing(list, &count, (Thing){ THING_ENEMY, i, depth && !flame ? depth_foot(g, e) : 0 });
    }
    for (int i = 0; i < SHOWER_MOST; i++)
        if (g->coin[i].value) add_thing(list, &count, (Thing){ THING_COIN, i, depth ? g->coin[i].y + THING_SIZE : 0 });
    if (pedestal_here(g) && !no_enemies) {
        const Enemy at = pedestal_spot(g, rom);
        if (!at.hidden) add_thing(list, &count, (Thing){ THING_PEDESTAL, 0, depth ? at.view_y + THING_SIZE : 0 });
    }
    for (int i = 0; i < 3; i++) {
        const Sword *s = sword_number(g, i);
        const bool mace = i == 2 || (i == 1 && mace_is_sword(g));
        if (s->active) add_thing(list, &count, (Thing){ THING_SWORD, i, depth ? s->y + THING_SIZE + (mace ? MACE_HEIGHT : 0) : 0 });
    }
    return count;
}

/* Those behind the prince, or those in front of him. False if there are none. */
static bool render_things(const Game *g, const Rom *rom, bool no_enemies, bool front, Color out[VIEW_H][VIEW_W]) {
    Thing list[THINGS_MOST];
    const int count = list_things(g, rom, no_enemies, list);
    bool any = false;
    for (int i = 0; i < count; i++) {
        if ((list[i].foot > g->y + THING_SIZE) != front) continue;
        any = true;
        if (!out) continue;
        if (list[i].what == THING_ENEMY) draw_enemy(g, rom, &g->enemy[list[i].index], out);
        else if (list[i].what == THING_COIN) draw_coin(g, rom, &g->coin[list[i].index], out);
        else if (list[i].what == THING_PEDESTAL) {
            const Enemy at = pedestal_spot(g, rom), *sword = &g->enemy[HEART_SLOT];
            art_pedestal(g, sword->built && sword->type == KIND_TREASURE, at.view_x, at.view_y, out);
        } else draw_sword(g, rom, sword_number(g, list[i].index), out);
    }
    return any;
}

static bool render_front(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) { return render_things(g, rom, ending_fills_view(g), true, out); }

/* On the floor under what is in the air over it. On the NES each takes two sprites. */
static void render_shadows(const Game *g, Color out[VIEW_H][VIEW_W]) {
    enum { ROWS = 4, TOP = 12, BLACK = 0x0F };
    static const uint8_t half[ROWS] = { 4, 6, 6, 4 };
    for (int i = 0; i < ENEMY_MAX && change_on(g, CHANGE_DEPTH); i++) {
        const Enemy *e = &g->enemy[i];
        if (!depth_has_shadow(g, e)) continue;
        const int middle = e->view_x + THING_SIZE / 2, top = depth_foot(g, e) - THING_SIZE + TOP;
        if (art_rich(g)) {
            rich_shadow(middle, top + ROWS / 2, out);
            continue;
        }
        for (int y = 0; y < ROWS; y++)
            for (int x = middle - half[y]; x < middle + half[y]; x++)
                if (x >= 0 && x < VIEW_W && top + y < VIEW_H) out[top + y][x] = BLACK;
    }
}

/* All but the prince when he stands in front, what is in front of him, and what he holds up. */
static void render_behind(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    const Room *room = &g->room;
    const SceneryScreen *new_room[ROOM_SCREENS] = { 0 };
    if (g->new_art && change_on(g, CHANGE_ROOMS)) /* the two screens in view */
        for (int i = 0; i < 2; i++) {
            const int screen = game_cell(g, i * (VIEW_W - 1), i * (VIEW_H - 1)).col / SCREEN_COLS;
            new_room[screen] = scenery_screen(room, screen, g->clock, art_rich(g));
        }
    for (int y = 0; y < VIEW_H; y++) {
        for (int x = 0; x < VIEW_W; x++) {
            const Cell at = game_cell(g, x, y);
            const int px = (room->mode == MODE_TALL ? x : x + g->scroll) & 7, py = (room->mode == MODE_TALL ? y + g->scroll : y) & 7;
            const int c = pattern(room, 0x1000u + room->tile[at.row][at.col] * 16u, px, py);
            const int screen = at.col / SCREEN_COLS;
            if (c && c == g->flash && (!new_room[screen] || scenery_flashes(screen, at.row, at.col % SCREEN_COLS))) out[y][x] = g->flash_color;
            else if (new_room[screen]) out[y][x] = (*new_room[screen])[at.row * 8 + py][at.col % SCREEN_COLS * 8 + px];
            else out[y][x] = room->palette[c ? room->palette_of[at.row / 2][at.col / 2] * 4 + c : 0];
        }
    }
    render_entrances(g, out);
    render_shop_door(g, out);
    render_shadows(g, out);
    if (behind_chest(g)) render_prince(g, rom, out);
    render_chest(g, rom, out);
    render_find(g, out);
    render_ending_text(g, rom, out);
    render_things(g, rom, render_ending_figures(g, rom, out), false, out);
    render_burning(g, rom, out);
    draw_fires(g, rom, out);
}

static void render_fade(const Game *g, Color *dot, int count) {
    for (int i = 0; g->fade && i < count; i++) dot[i] = color_faded(dot[i], g->fade);
}

void render_game(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    render_behind(g, rom, out);
    if (!behind_chest(g)) render_prince(g, rom, out);
    render_front(g, rom, out);
    render_held_up(g, rom, out);
    render_found(g, rom, out);
    render_fade(g, out[0], VIEW_H * VIEW_W);
}

/* ---- wide pictures ---- */

void wide_take(const WidePicture *p, int left, Color out[VIEW_H][VIEW_W]) {
    for (int y = 0; y < VIEW_H; y++) memcpy(out[y], p->dot[y] + left, sizeof out[y]);
}

void wide_put(WidePicture *p, int left, Color view[VIEW_H][VIEW_W]) {
    const int skip = left < 0 ? -left : 0, count = (p->w - left < VIEW_W ? p->w - left : VIEW_W) - skip;
    for (int y = 0; y < VIEW_H && count > 0; y++) memcpy(p->dot[y] + left + skip, view[y] + skip, (size_t)count * sizeof(Color));
}

/* The game with the NES's view moved to the right, for drawing only. */
static void look_right(Game *g, int by) {
    const int at = (g->screen * VIEW_W + g->scroll + by + ROOM_WIDTH) % ROOM_WIDTH;
    g->screen = (uint8_t)(at / VIEW_W);
    g->scroll = (uint8_t)(at % VIEW_W);
    for (int i = 0; i < ENEMY_MAX; i++) g->enemy[i].view_x = (int16_t)(g->enemy[i].view_x - by);
    g->sword.x = (int16_t)(g->sword.x - by);
    g->second.x = (int16_t)(g->second.x - by);
    g->mace.x = (int16_t)(g->mace.x - by);
}

void render_wide(const Game *g, const Rom *rom, WidePicture *out) {
    static Color view[VIEW_H][VIEW_W];
    const int middle = (out->w - VIEW_W) / 2;
    if (!sight_extra(g)) {
        render_game(g, rom, view);
        wide_center(view, out);
        return;
    }
    /* Drawn in pieces as wide as the NES's picture. */
    static Game piece;
    const int left = sight_left(g);
    for (int x = 0; x < out->w; x += VIEW_W) {
        piece = *g;
        look_right(&piece, left + x);
        render_behind(&piece, rom, view);
        wide_put(out, x, view);
    }
    wide_take(out, -left, view);
    if (!behind_chest(g)) render_prince(g, rom, view);
    wide_put(out, -left, view);
    for (int x = 0; x < out->w && render_front(g, rom, NULL); x += VIEW_W) {
        piece = *g;
        look_right(&piece, left + x);
        const int there = out->w - x < VIEW_W ? out->w - x : VIEW_W;
        for (int y = 0; y < VIEW_H; y++) memcpy(view[y], out->dot[y] + x, (size_t)there * sizeof(Color));
        render_front(&piece, rom, view);
        wide_put(out, x, view);
    }
    wide_take(out, -left, view);
    render_held_up(g, rom, view);
    wide_put(out, -left, view);
    wide_take(out, middle, view);
    render_found(g, rom, view);
    wide_put(out, middle, view);
    for (int y = 0; y < VIEW_H; y++) render_fade(g, out->dot[y], out->w);
}

void wide_center(Color view[VIEW_H][VIEW_W], WidePicture *out) {
    for (int y = 0; y < VIEW_H; y++) color_fill(out->dot[y], COLOR_BLACK, out->w);
    wide_put(out, (out->w - VIEW_W) / 2, view);
}
