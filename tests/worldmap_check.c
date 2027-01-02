/* Checks the world map against the tables of the world: every screen has a place,
 * no two in the castle or courtyard share one, and each dungeon's line starts at
 * its entrance. Usage: worldmap_check [room screen file.ppm [scroll [all]]]; "all" finds every dungeon. */
#include "game/worldmap.h"
#include "game/minimap.h"
#include "game/worldmap_art.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Whether this part of the drawing reaches into the screen around this place. */
static bool patched(int part, WorldmapSpot at) {
    for (int i = 0; i < worldmap_patch_count; i++) {
        const int x = worldmap_patch[i].cell % 32 * 8, y = worldmap_patch[i].cell / 32 * 8;
        if (worldmap_patch[i].part == part && x < at.x + 12 && x + 8 > at.x - 12 && y <= at.y && y + 8 > at.y) return true;
    }
    return false;
}

/* The colors are only for looking at. */
static int save(const char *path, Color view[VIEW_H][VIEW_W]) {
    static const struct { uint8_t color, rgb[3]; } COLORS[] = {
        { 0x01, { 0, 31, 178 } }, { 0x00, { 98, 98, 98 } }, { 0x10, { 171, 171, 171 } }, { 0x06, { 115, 11, 0 } },
        { 0x16, { 199, 46, 0 } }, { 0x27, { 250, 158, 0 } }, { 0x07, { 82, 40, 0 } }, { 0x17, { 157, 84, 0 } },
        { 0x30, { 255, 255, 255 } }, { 0x11, { 13, 87, 255 } }, { 0x0F, { 0, 0, 0 } },
    };
    FILE *f = fopen(path, "wb");
    if (!f) return 1;
    fprintf(f, "P6 %d %d 255\n", VIEW_W, VIEW_H);
    for (int i = 0; i < VIEW_W * VIEW_H; i++) {
        size_t c = 0;
        while (COLORS[c].color != view[i / VIEW_W][i % VIEW_W] && COLORS[c].color != 0x0F) c++;
        fwrite(COLORS[c].rgb, 1, 3, f);
    }
    return fclose(f);
}

int main(int argc, char **argv) {
    if (argc > 3) {
        static Game g;
        static Color view[VIEW_H][VIEW_W];
        g.room.id = (int)strtol(argv[1], NULL, 16);
        g.room.mode = world_mode(g.room.id);
        g.screen = (uint8_t)atoi(argv[2]);
        g.y = 0x80;
        map_visit(&g.map, g.room.id, g.screen);
        if (argc > 5) g.map.entrances = 0x3FF;
        WorldmapView at;
        worldmap_open(&at, &g);
        if (argc > 4 && atoi(argv[4]) >= 0) at.scroll = atoi(argv[4]);
        render_worldmap(&g, &at, view);
        return save(argv[3], view);
    }
    int bad = 0, places = 0;
    static int taken[WORLDMAP_ROWS * 8][VIEW_W];
    for (int room = 0; room < ROOM_COUNT; room++) {
        const AreaId area = world_area(room);
        if (area == AREA_UNUSED) continue;
        Map map = { 0 };
        map_visit(&map, room, 0);
        for (int screen = 0; screen < world_screens(room); screen++) {
            const WorldmapSpot at = worldmap_spot(&map, room, screen);
            places++;
            if (at.x < 8 || at.x > VIEW_W - 8 || at.y < 8 || at.y > WORLDMAP_ROWS * 8 - 8) {
                bad++, printf("room %02X screen %d is off the map\n", room, screen);
                continue;
            }
            if (map_original(room) != room || (area != AREA_CASTLE && area != AREA_COURTYARD)) continue;
            if (taken[at.y][at.x]++) bad++, printf("room %02X screen %d shares its place\n", room, screen);
        }
    }
    for (int i = 0; i < DUNGEON_COUNT; i++) {
        const Way *way = dungeon_entrance(i);
        const Map map = { .dungeon = (uint8_t)i };
        WorldmapSpot at = worldmap_spot(&map, way->room, way->screen);
        if (way->room == 0) at.y = 148; /* it starts in the courtyard's wall, below the marker */
        if (!patched(i, at)) bad++, printf("dungeon %d: its line does not start at room %02X screen %d\n", i + 1, way->room, way->screen);
        if (!patched(i, worldmap_spot(&map, ROOM_MAZE, 0))) bad++, printf("dungeon %d: the marker misses its cave\n", i + 1);
    }
    int shops = 0;
    for (int i = 0; i < DUNGEON_COUNT; i++) { /* a house instead of the cave, as long as only a shop is there */
        static Game g;
        static Color view[VIEW_H][VIEW_W];
        const Way *way = dungeon_entrance(i);
        for (int state = 0; state < 5; state++) { /* not found, found, bells burned, switched off, always a dungeon */
            g = (Game){ .room.id = 0x26, .y = 0x80 };
            map_visit(&g.map, 0x26, 0);
            if (state) g.map.entrances = (uint16_t)(1 << i);
            g.map.gate_open = state == 2;
            change_set(&g, CHANGE_SHOP_ICONS, state != 3);
            change_set(&g, CHANGE_ALL_DUNGEONS, state == 4);
            const bool shop = state == 1 && (way->room == 0x29 || way->room == 0x2E);
            if (state && map_only_shop(&g.map, i) != (state != 2 && state != 4 && (way->room == 0x29 || way->room == 0x2E))) bad++, printf("dungeon %d: wrong about its shop\n", i + 1);
            WorldmapView at = { .scroll = worldmap_cave[i].y - 120 };
            if (at.scroll < 0) at.scroll = 0;
            render_worldmap(&g, &at, view);
            const int y = worldmap_cave[i].y - at.scroll + TABS_H + WORLDMAP_PANEL_ROWS * 8;
            const bool house = y < VIEW_H && view[y - 3][worldmap_cave[i].x] == 0x16;
            if (house != shop) bad++, printf("dungeon %d: %s house in state %d\n", i + 1, house ? "a" : "no", state);
            shops += house;

            /* On the minimap, seen from the screen beside it: its square is one to the right or left. */
            const int side = way->screen ? -1 : 1;
            map_visit(&g.map, way->room, way->screen);
            map_visit(&g.map, way->room, way->screen + side);
            render_minimap(&g, view);
            int red = 0;
            for (int row = 16; row < 48; row++)
                for (int col = 200; col < 248; col++) red += view[row][col] == 0x16;
            if ((red > 0) != shop) bad++, printf("dungeon %d: %d red dots on the minimap in state %d\n", i + 1, red, state);
        }
    }
    int checks = 0;
    for (int i = 0; i < DUNGEON_COUNT; i++) { /* a checkmark once he has been in its last cell and has its heart */
        static const uint8_t hearts[DUNGEON_COUNT] = { 0x2A, 0x08, 0x02, 0x03, 0x04, 0x0B, 0x0C, 0x06, 0x0D, 0x07 };
        static Game g;
        static Color view[2][VIEW_H][VIEW_W];
        enum { NEITHER, EXIT, HEART, BOTH, OTHERS, OFF, NOT_MOVED, SHOP, ORIGINAL_EXIT, CASES };
        for (int now = 0; now < CASES; now++) {
            const uint8_t out = maze_out((Maze){ .plan = now == ORIGINAL_EXIT ? 0 : (uint8_t)(i + 1) });
            g = (Game){ .room.id = 0x26, .y = 0x80 };
            map_visit(&g.map, 0x26, 0);
            g.map.entrances = 0x3FF;
            change_set(&g, CHANGE_ALL_DUNGEONS, now != SHOP);
            change_set(&g, CHANGE_DONE_MARKS, now != OFF);
            change_set(&g, CHANGE_MOVED_HEARTS, now != NOT_MOVED);
            change_set(&g, CHANGE_NEW_DUNGEONS, now != ORIGINAL_EXIT);
            WorldmapView at = { .scroll = worldmap_cave[i].y - 120 };
            if (at.scroll < 0) at.scroll = 0;
            render_worldmap(&g, &at, view[0]);
            for (int d = 0; d < DUNGEON_COUNT && now == OTHERS; d++)
                if (d != i) memset(g.map.maze_visited[d], 0xFF, MAZE_CELLS / 8), g.hearts_taken |= (uint64_t)1 << hearts[d];
            if (now != NEITHER && now != HEART && now != OTHERS) g.map.maze_visited[i][out / 8] |= (uint8_t)(1 << out % 8);
            if (now != NEITHER && now != EXIT && now != OTHERS && now != NOT_MOVED) g.hearts_taken = (uint64_t)1 << hearts[i];
            render_worldmap(&g, &at, view[1]);
            const int top = worldmap_cave[i].y - 4 - at.scroll + TABS_H + WORLDMAP_PANEL_ROWS * 8, left = worldmap_cave[i].x + 4 * (i == 9 ? 2 : 1);
            int white = 0, elsewhere = 0;
            for (int y = 0; y < VIEW_H; y++)
                for (int x = 0; x < VIEW_W; x++) {
                    if (view[0][y][x] == view[1][y][x]) continue;
                    if (y >= top && y < top + 8 && x >= left && x < left + 8) white += view[1][y][x] == 0x30;
                    else elsewhere++;
                }
            const Way *way = dungeon_entrance(i);
            const bool want = now == BOTH || now == NOT_MOVED || now == ORIGINAL_EXIT || (now == SHOP && way->room != 0x29 && way->room != 0x2E);
            if ((white > 8) != want || (now != OTHERS && elsewhere)) bad++, printf("dungeon %d: %d white dots and %d others in case %d\n", i + 1, white, elsewhere, now);
            checks += now == BOTH && white > 8;
        }
    }
    if (checks != DUNGEON_COUNT) bad++, printf("%d checkmarks\n", checks);
    if (shops != 2) bad++, printf("%d shops, not 2\n", shops);
    for (int i = 0; i < world_way_count; i++) { /* a ladder must start where the map says the room is */
        const Way *way = &world_ways[i];
        if (world_area(way->room) != AREA_CASTLE || world_area(way->to) != AREA_CASTLE || way->side != SIDE_UP) continue;
        const Map map = { 0 };
        const WorldmapSpot from = worldmap_spot(&map, way->room, way->screen), to = worldmap_spot(&map, way->to, way->to_screen);
        if (from.x != to.x || from.y <= to.y) bad++, printf("room %02X screen %d: its ladder does not lead to room %02X\n", way->room, way->screen, way->to);
    }
    printf("%d places, %d dungeons, %d problems\n", places, DUNGEON_COUNT, bad);
    return bad != 0;
}
