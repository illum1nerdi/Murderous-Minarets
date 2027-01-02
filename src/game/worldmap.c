#include "worldmap.h"

#include "art.h"
#include "buttons.h"
#include "dungeonmap.h"
#include "rich_art.h"
#include "rich_page.h"
#include "shopdoors.h"

#include "worldmap_art.h"

#include <string.h>

/* The entrances are hidden in the original, so a dungeon appears here once he has
 * fallen into it. Set this to draw all ten from the start. */
#ifndef SHOW_ALL_DUNGEONS
#define SHOW_ALL_DUNGEONS 0
#endif

enum { SHOWN = 24, HIDDEN = 12, NAME_ROW = 2, NAME_MAX = 18, SCROLL_SPEED = 3, ARROW_UP = 39, ARROW_DOWN = 40, ARROW_COL = 28 };
enum { PANEL_H = TABS_H + WORLDMAP_PANEL_ROWS * 8, WINDOW_H = VIEW_H - PANEL_H, SCROLL_MAX = WORLDMAP_ROWS * 8 - WINDOW_H, PANEL_PALETTE = 3 };

/* As drawn by tools/art/worldmap.py. */
enum {
    CASTLE_X = 56, ROOM_W = 24, HALL_Y = 352, FLOOR = 24, COURT_ROW = 9, COURT_Y = 120,
    TOWER_PITCH = 32, TOWER_FOOT = 128, TOWER_FRONT = 48, TOWER_BACK = 64, MOON_X = 28, MOON_Y = 30
};

/* The helmet: a sprite of four tiles with one palette. */
static const char HELMET[16][17] = {
    "................",
    ".11..........11.",
    ".131..1111..131.",
    ".13311222211331.",
    "..1332222222331.",
    "..1132222222211.",
    "...12232222221..",
    "...12322222221..",
    "...12222222221..",
    "...11111111111..",
    "...13113331131..",
    "...13113331131..",
    "...12333333321..",
    "...12213331221..",
    "....112222211...",
    "......11111.....",
};
static const uint8_t HELMET_COLORS[4] = { 0, 0x0F, 0x11, 0x30 };

/* A shop: the dungeon map's house with a red roof, twice as large. Sprites too, as the
 * castle's palette has no red. */
static const char HOUSE[16][17] = {
    ".......11.......",
    "......1221......",
    ".....122221.....",
    "....12222221....",
    "...1222222221...",
    "..122222222221..",
    ".12222222222221.",
    "1222222222222221",
    "1111111111111111",
    ".13333333333331.",
    ".13333111133331.",
    ".13333111133331.",
    ".13333111133331.",
    ".13333111133331.",
    ".13333111133331.",
    ".11111111111111.",
};
static const uint8_t HOUSE_COLORS[4] = { 0, 0x0F, 0x16, 0x30 };

WorldmapSpot worldmap_spot(const Map *map, int room, int screen) {
    static const uint8_t court_x[8] = { 32, 48, 64, 96, 128, 160, 192, 224 }; /* the way in lies between two towers */
    if (room == ROOM_MAZE || room == ROOM_MAZE_SHOP)
        return (WorldmapSpot){ worldmap_cave[map->dungeon].x, worldmap_cave[map->dungeon].y };
    /* The final tower is not in the picture: he is in the middle of the moon. */
    if (world_area(room) == AREA_TOWER_8) return (WorldmapSpot){ MOON_X, MOON_Y };
    const MapPlace at = map_place(map, room, screen);
    if (at.sheet < 0) return (WorldmapSpot){ -1, -1 };
    if (at.sheet == SHEET_CASTLE) {
        if (at.row == COURT_ROW) return (WorldmapSpot){ court_x[(at.col - 1) & 7], COURT_Y };
        return (WorldmapSpot){ CASTLE_X + at.col * ROOM_W + ROOM_W / 2, HALL_Y - at.row * FLOOR + FLOOR / 2 + 1 };
    }
    /* The odd towers stand in front and are shorter. Eight screens, then the bell. */
    const int body = at.sheet & 1 ? TOWER_FRONT : TOWER_BACK, x = at.sheet * TOWER_PITCH + at.col * 12;
    return (WorldmapSpot){ x, TOWER_FOOT - (at.row == 8 ? body + 6 : (at.row * 2 + 1) * body / 16) };
}

/* Draws a tile with its corner at x, y; lines above the given one are left alone. */
static void draw_tile(int x, int y, int tile, int palette, int first, Color out[VIEW_H][VIEW_W]) {
    const uint8_t *colors = &worldmap_palette[palette * 4], *planes = worldmap_tile[tile];
    for (int j = 0; j < 8; j++) {
        if (y + j < first || y + j >= VIEW_H) continue;
        for (int i = 0; i < 8; i++)
            out[y + j][x + i] = colors[(planes[j] >> (7 - i) & 1) | (planes[j + 8] >> (7 - i) & 1) << 1];
    }
}

static void draw_cell(int cell, int tile, int scroll, Color out[VIEW_H][VIEW_W]) {
    const int row = cell / 32, col = cell % 32;
    draw_tile(col * 8, row * 8 - scroll + PANEL_H, tile, worldmap_block[row / 2 * 16 + col / 2], PANEL_H, out);
}

static int letter(char c) {
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    if (c >= 'A' && c <= 'Z') return 13 + c - 'A';
    if (c >= '0' && c <= '9') return 3 + c - '0';
    return c == '\'' ? 1 : c == '-' ? 2 : 0;
}

void worldmap_text(const char *text, int x, int y, Color out[VIEW_H][VIEW_W]) {
    int count = 0;
    for (; text[count]; count++) draw_tile(x + count * 8, y, letter(buttons_letter(text[count])), PANEL_PALETTE, 0, out);
    buttons_draw(text, count, x, y, out);
}

static void draw_name(const char *name, Color out[VIEW_H][VIEW_W]) {
    int length = 0;
    while (name[length] && length < NAME_MAX) length++;
    for (int i = 0; i < length; i++) draw_tile((16 - length / 2 + i) * 8, TABS_H + NAME_ROW * 8, letter(name[i]), PANEL_PALETTE, 0, out);
}

static void draw_sprite(const char art[16][17], const uint8_t colors[4], WorldmapSpot at, Color out[VIEW_H][VIEW_W]) {
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const char c = art[y][x];
            const int px = at.x - 8 + x, py = at.y - 8 + y;
            if (c >= '1' && c <= '3' && px >= 0 && px < VIEW_W && py >= PANEL_H && py < VIEW_H) out[py][px] = colors[c - '0'];
        }
    }
}

/* The screen under the middle of his feet, as on the minimap. */
static WorldmapSpot here(const Game *g) {
    const int foot = g->y + 8 < VIEW_H ? g->y + 8 : VIEW_H - 1;
    return worldmap_spot(&g->map, g->room.id, game_cell(g, g->x + 8, foot).col / SCREEN_COLS);
}

static int clamp_scroll(int scroll) {
    return scroll < 0 ? 0 : scroll > SCROLL_MAX ? SCROLL_MAX : scroll;
}

void worldmap_open(WorldmapView *view, const Game *g) {
    const WorldmapSpot at = here(g);
    *view = (WorldmapView){ .scroll = at.x < 0 ? SCROLL_MAX : clamp_scroll(at.y - WINDOW_H / 2) };
}

void worldmap_step(WorldmapView *view, uint8_t buttons) {
    view->clock++;
    if (buttons & BTN_UP) view->scroll = clamp_scroll(view->scroll - SCROLL_SPEED);
    if (buttons & BTN_DOWN) view->scroll = clamp_scroll(view->scroll + SCROLL_SPEED);
}

static bool found(const Game *g, int dungeon) {
    return SHOW_ALL_DUNGEONS || g->map.entrances >> dungeon & 1;
}

static bool is_shop(const Game *g, int dungeon) {
    return change_on(g, CHANGE_SHOP_ICONS) && map_only_shop(&g->map, dungeon);
}

static bool patch_shown(const Game *g, int part) {
    if (part == WORLDMAP_OPEN_GATE) return g->map.gate_open;
    if (part >= WORLDMAP_DONE) return change_on(g, CHANGE_DONE_MARKS) && patch_shown(g, part - WORLDMAP_DONE) && dungeon_done(g, part - WORLDMAP_DONE);
    if (part >= WORLDMAP_SHOP) return found(g, part - WORLDMAP_SHOP) && is_shop(g, part - WORLDMAP_SHOP);
    return found(g, part) && !is_shop(g, part);
}

const char *worldmap_area(const Game *g) {
    const int room = g->room.id;
    int area = world_area(room);
    if (room == ROOM_MAZE) area += g->map.dungeon;
    /* Room 1C joins two towers; go by the one he came from. */
    else if (area >= AREA_TOWER_1 && area <= AREA_TOWER_7 && g->map.sheet >= 1 && g->map.sheet <= 7)
        area = AREA_TOWER_1 + g->map.sheet - 1;
    return area_name[area];
}

/* The same picture for rich_worldmap, all of it, as its light and its rocks go across the tiles. */
static void draw_rich(const Game *g, int scroll, Color out[VIEW_H][VIEW_W]) {
    static uint8_t cell[WORLDMAP_ROWS * 32], dots[RICH_MAP_H * VIEW_W];
    memcpy(cell, worldmap_name, sizeof cell);
    for (int i = 0; i < worldmap_patch_count; i++)
        if (patch_shown(g, worldmap_patch[i].part)) cell[worldmap_patch[i].cell] = worldmap_patch[i].tile;
    for (int i = 0; i < RICH_MAP_H * VIEW_W; i++) {
        const int x = i % VIEW_W, y = i / VIEW_W, bit = 7 - x % 8;
        const uint8_t *planes = worldmap_tile[cell[y / 8 * 32 + x / 8]] + y % 8;
        dots[i] = (uint8_t)(worldmap_block[y / 16 * 16 + x / 16] * 4 + (planes[0] >> bit & 1) + (planes[8] >> bit & 1) * 2);
    }
    memcpy(out[PANEL_H], rich_worldmap(dots) + scroll * VIEW_W, WINDOW_H * sizeof out[0]);
}

void render_worldmap(const Game *g, const WorldmapView *view, Color out[VIEW_H][VIEW_W]) {
    const bool rich = art_rich(g);
    if (rich) draw_rich(g, view->scroll, out);
    for (int cell = 0; !rich && cell < WORLDMAP_ROWS * 32; cell++) draw_cell(cell, worldmap_name[cell], view->scroll, out);
    for (int i = 0; !rich && i < worldmap_patch_count; i++) {
        const WorldmapPatch *patch = &worldmap_patch[i];
        if (patch_shown(g, patch->part)) draw_cell(patch->cell, patch->tile, view->scroll, out);
    }
    for (int i = 0; i < DUNGEON_COUNT; i++)
        if (found(g, i) && is_shop(g, i))
            draw_sprite(HOUSE, HOUSE_COLORS, (WorldmapSpot){ worldmap_cave[i].x, worldmap_cave[i].y + PANEL_H - view->scroll }, out);
    for (int i = 0; i < SHOP_DOORS; i++) { /* the small house here, as the castle's rooms are small */
        if (!change_on(g, CHANGE_SHOP_ICONS) || !map_shop_door(&g->map, (MapSquare){ shop_doors[i].room, shop_doors[i].screen })) continue;
        const WorldmapSpot door = worldmap_spot(&g->map, shop_doors[i].room, shop_doors[i].screen);
        const int y = door.y - 4 + PANEL_H - view->scroll;
        if (y >= PANEL_H && y <= VIEW_H - 8) draw_pin(PIN_SHOP, door.x - 4, y, out);
    }
    WorldmapSpot at = here(g);
    at.y += PANEL_H - view->scroll;
    /* It blinks, so that the map under it can be seen. */
    if (at.x >= 0 && view->clock % (SHOWN + HIDDEN) < SHOWN) draw_sprite(HELMET, HELMET_COLORS, at, out);

    for (int cell = 0; cell < WORLDMAP_PANEL_ROWS * 32; cell++)
        draw_tile(cell % 32 * 8, TABS_H + cell / 32 * 8, worldmap_panel[cell], PANEL_PALETTE, 0, out);
    /* Arrows while there is more to see that way. */
    if (view->scroll > 0) draw_tile(ARROW_COL * 8, TABS_H + 12, ARROW_UP, PANEL_PALETTE, 0, out);
    if (view->scroll < SCROLL_MAX) draw_tile(ARROW_COL * 8, TABS_H + 20, ARROW_DOWN, PANEL_PALETTE, 0, out);
    draw_name(worldmap_area(g), out);
}
