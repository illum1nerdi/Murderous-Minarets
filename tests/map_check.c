/* Checks the map tables: no two screens share a square, and doors open both ways.
 * The last tower's gate is a door only once it is open. */
#include "game/map.h"

#include <stdio.h>

int main(void) {
    int squares = 0, doors = 0, bad = 0;
    for (int room = 0; room < ROOM_COUNT; room++) {
        if (map_original(room) != room || room == 0x31 || room == 0x36) continue; /* these share a square on purpose */
        for (int sheet = 0; sheet <= SHEET_LAST_TOWER; sheet++) {
            const Map map = { .sheet = (uint8_t)sheet };
            for (int screen = 0; screen < ROOM_SCREENS; screen++) {
                const MapPlace at = map_place(&map, room, screen);
                if (at.sheet != sheet) continue;
                const MapSquare back = map_square(at);
                if (back.room != room) bad++, printf("room %02X screen %d is covered by room %02X\n", room, screen, back.room);
                if (back.screen != screen) continue; /* past the room's last screen */
                squares++;
                for (int side = 0; side < SIDES; side++) {
                    if (!map_door(&map, at, side)) continue;
                    doors++;
                    const MapPlace next = map_beside(at, side);
                    if (!map_wall(at, side)) bad++, printf("room %02X screen %d: door in open floor\n", room, screen);
                    if (map_square(next).room >= 0 && !map_door(&map, next, (side + 2) % SIDES))
                        bad++, printf("room %02X screen %d: the door on side %d is missing from the other room\n", room, screen, side);
                }
            }
        }
    }
    for (int open = 0; open < 2; open++) {
        const Map map = { .sheet = SHEET_LAST_TOWER, .gate_open = open };
        if (map_door(&map, map_place(&map, 0x26, 2), SIDE_UP) != open || map_door(&map, map_place(&map, 0x39, 0), SIDE_DOWN) != open)
            bad++, printf("the gate to the last tower is wrong when %s\n", open ? "open" : "shut");
    }
    printf("%d squares, %d doors, %d problems\n", squares, doors, bad);
    return bad != 0;
}
