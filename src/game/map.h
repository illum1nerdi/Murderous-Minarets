/* The world as squares, one for each screen, on flat sheets: the castle with its
 * courtyard, one for each tower, and the last tower. Every map draws from this. */
#pragma once
#include "room.h"

enum { SHEET_CASTLE = 0, SHEET_LAST_TOWER = 8 }; /* 1 to 7 are the towers */
enum { SIDE_UP, SIDE_RIGHT, SIDE_DOWN, SIDE_LEFT, SIDES };
enum { ENTRANCE_COUNT = 10 };

/* What the player has found so far. */
typedef struct {
    uint8_t visited[ROOM_COUNT]; /* one bit for each screen */
    uint16_t entrances; /* dungeon entrances he has fallen into: bit 0 is Dungeon 1 */
    uint8_t room, screen; /* where he is */
    uint8_t sheet;        /* and the sheet that is on */
    uint8_t dungeon;      /* which dungeon he is in while in the maze: 0 is Dungeon 1 */
} Map;

typedef struct {
    int room, screen; /* room is -1 where there is no square */
} MapSquare;

typedef struct {
    int sheet, col, row; /* rows count upward */
} MapPlace;

/* The prince stands on this screen. */
void map_visit(Map *map, int room, int screen);
bool map_visited(const Map *map, int room, int screen);

/* Where a screen lies. Shops lie on the entrance that leads to them, and a double
 * on the room it copies. */
MapPlace map_place(const Map *map, int room, int screen);
MapSquare map_square(MapPlace place);

/* The next place on that side; the courtyard joins its own ends. */
MapPlace map_beside(MapPlace place, int side);
bool map_wall(MapPlace place, int side);
/* A door on that side of a square. In a hidden double, only the double's own way
 * out counts: the doors of the room it copies are not there. */
bool map_door(const Map *map, MapPlace place, int side);

/* An entrance the player has found on this screen. */
bool map_entrance(const Map *map, MapSquare square);

/* The room that this one is a hidden double of, else the room itself. */
int map_original(int room);
