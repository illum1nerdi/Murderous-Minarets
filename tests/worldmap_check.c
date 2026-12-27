/* Checks the world map against the tables of the world: every screen has a place,
 * no two in the castle or courtyard share one, and each dungeon's line starts at
 * its entrance. Usage: worldmap_check [room screen file.ppm [clock [all]]] */
#include "game/worldmap.h"
#include "game/worldmap_art.h"

#include <stdio.h>
#include <stdlib.h>

/* Whether the dungeon's drawing reaches into the 16 dots around this place. */
static bool patched(int dungeon, WorldmapSpot at) {
    for (int i = 0; i < worldmap_patch_count; i++) {
        const int x = worldmap_patch[i].cell % 32 * 8, y = worldmap_patch[i].cell / 32 * 8;
        if (worldmap_patch[i].dungeon == dungeon && x < at.x + 8 && x + 8 > at.x - 8 && y <= at.y && y + 8 > at.y) return true;
    }
    return false;
}

/* The colors are only for looking at. */
static int save(const char *path, uint8_t view[VIEW_H][VIEW_W]) {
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
        static uint8_t view[VIEW_H][VIEW_W];
        g.room.id = (int)strtol(argv[1], NULL, 16);
        g.room.mode = world_mode(g.room.id);
        g.screen = (uint8_t)atoi(argv[2]);
        g.y = 0x80;
        map_visit(&g.map, g.room.id, g.screen);
        if (argc > 5) g.map.entrances = 0x3FF;
        render_worldmap(&g, argc > 4 ? (unsigned)atoi(argv[4]) : 0, view);
        return save(argv[3], view);
    }
    int bad = 0, places = 0;
    static int taken[VIEW_H][VIEW_W];
    for (int room = 0; room < ROOM_COUNT; room++) {
        const AreaId area = world_area(room);
        if (area == AREA_UNUSED) continue;
        Map map = { 0 };
        map_visit(&map, room, 0);
        for (int screen = 0; screen < world_screens(room); screen++) {
            const WorldmapSpot at = worldmap_spot(&map, room, screen);
            places++;
            if (at.x < 8 || at.x > VIEW_W - 8 || at.y < 8 || at.y > VIEW_H - 8) {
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
        if (way->room == 0) at.y = 116; /* it starts in the courtyard's wall, below the marker */
        if (!patched(i, at)) bad++, printf("dungeon %d: its line does not start at room %02X screen %d\n", i + 1, way->room, way->screen);
        if (!patched(i, worldmap_spot(&map, ROOM_MAZE, 0))) bad++, printf("dungeon %d: the marker misses its cave\n", i + 1);
    }
    printf("%d places, %d dungeons, %d problems\n", places, DUNGEON_COUNT, bad);
    return bad != 0;
}
