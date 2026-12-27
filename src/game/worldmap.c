#include "worldmap.h"

#include "worldmap_art.h"

/* The entrances are hidden in the original, so a dungeon appears here once he has
 * fallen into it. Set this to draw all ten from the start. */
#ifndef SHOW_ALL_DUNGEONS
#define SHOW_ALL_DUNGEONS 0
#endif

enum { FLASH = 16, NAME_ROW = 2, NAME_MAX = 18 };

/* As drawn by tools/art/worldmap.py. */
enum { CASTLE_X = 80, CASTLE_FOOT = 208, COURT_ROW = 9, COURT_Y = 124, TOWER_PITCH = 32, TOWER_FOOT = 128, ROOF = 32 };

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
static const uint8_t HELMET_COLORS[2][4] = { { 0, 0x0F, 0x11, 0x30 }, { 0, 0x16, 0x30, 0x30 } };

WorldmapSpot worldmap_spot(const Map *map, int room, int screen) {
    static const uint8_t court_x[8] = { 32, 48, 64, 96, 128, 160, 192, 224 }; /* the way in lies between two towers */
    if (room == ROOM_MAZE || room == ROOM_MAZE_SHOP)
        return (WorldmapSpot){ worldmap_cave[map->dungeon][0] + 12, worldmap_cave[map->dungeon][1] + 8 };
    /* The last tower is not in the picture: he is shown at its gate. */
    if (world_area(room) == AREA_TOWER_8) {
        for (int i = 0; i < world_way_count; i++) {
            if (world_ways[i].when != WHEN_BELLS_BURNED) continue;
            room = world_ways[i].room;
            screen = world_ways[i].screen;
        }
    }
    const MapPlace at = map_place(map, room, screen);
    if (at.sheet < 0) return (WorldmapSpot){ -1, -1 };
    if (at.sheet == SHEET_CASTLE) {
        if (at.row == COURT_ROW) return (WorldmapSpot){ court_x[(at.col - 1) & 7], COURT_Y };
        const int y = CASTLE_FOOT - at.row * 8 + (at.row ? 4 : 8); /* the hall is twice as high */
        return (WorldmapSpot){ CASTLE_X + at.col * 16 + 8, y };
    }
    const int body = worldmap_tower_top[at.sheet - 1] + ROOF, x = at.sheet * TOWER_PITCH + at.col * 8;
    if (at.row == 8) return (WorldmapSpot){ x, body - 6 }; /* beside the bell */
    return (WorldmapSpot){ x, TOWER_FOOT - (at.row * 2 + 1) * (TOWER_FOOT - body) / 16 };
}

static void draw_tile(int cell, int tile, uint8_t out[VIEW_H][VIEW_W]) {
    const int row = cell / 32, col = cell % 32;
    const uint8_t *colors = &worldmap_palette[worldmap_block[row / 2 * 16 + col / 2] * 4];
    const uint8_t *planes = worldmap_tile[tile];
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            out[row * 8 + y][col * 8 + x] = colors[(planes[y] >> (7 - x) & 1) | (planes[y + 8] >> (7 - x) & 1) << 1];
}

static int letter(char c) {
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    if (c >= 'A' && c <= 'Z') return 13 + c - 'A';
    if (c >= '0' && c <= '9') return 3 + c - '0';
    return c == '\'' ? 1 : c == '-' ? 2 : 0;
}

static void draw_name(const char *name, uint8_t out[VIEW_H][VIEW_W]) {
    int length = 0;
    while (name[length] && length < NAME_MAX) length++;
    for (int i = 0; i < length; i++) draw_tile(NAME_ROW * 32 + 16 - length / 2 + i, letter(name[i]), out);
}

static void draw_marker(WorldmapSpot at, const uint8_t colors[4], uint8_t out[VIEW_H][VIEW_W]) {
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const char c = HELMET[y][x];
            const int px = at.x - 8 + x, py = at.y - 8 + y;
            if (c >= '1' && c <= '3' && px >= 0 && px < VIEW_W && py >= 0 && py < VIEW_H) out[py][px] = colors[c - '0'];
        }
    }
}

void render_worldmap(const Game *g, unsigned clock, uint8_t out[VIEW_H][VIEW_W]) {
    for (int cell = 0; cell < 30 * 32; cell++) draw_tile(cell, worldmap_name[cell], out);
    for (int i = 0; i < worldmap_patch_count; i++) {
        const WorldmapPatch *patch = &worldmap_patch[i];
        if (SHOW_ALL_DUNGEONS || g->map.entrances >> patch->dungeon & 1) draw_tile(patch->cell, patch->tile, out);
    }

    const int room = g->room.id;
    int area = world_area(room);
    if (room == ROOM_MAZE) area += g->map.dungeon;
    /* Room 1C joins two towers; go by the one he came from. */
    else if (area >= AREA_TOWER_1 && area <= AREA_TOWER_7 && g->map.sheet >= 1 && g->map.sheet <= 7)
        area = AREA_TOWER_1 + g->map.sheet - 1;
    draw_name(area_name[area], out);

    /* The screen under the middle of his feet, as on the minimap. */
    const int foot = g->y + 8 < VIEW_H ? g->y + 8 : VIEW_H - 1;
    const WorldmapSpot at = worldmap_spot(&g->map, room, game_cell(g, g->x + 8, foot).col / SCREEN_COLS);
    if (at.x >= 0) draw_marker(at, HELMET_COLORS[clock / FLASH & 1], out);
}
