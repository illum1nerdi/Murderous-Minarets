/* The world as squares, one for each screen, on flat sheets: the castle with its
 * courtyard, one for each tower, the last tower, and one for each dungeon, where a
 * square is a cell. Every map draws from this. */
#pragma once
#include "room.h"

enum { SHEET_CASTLE = 0, SHEET_LAST_TOWER = 8, SHEET_DUNGEON_1 = 9 }; /* 1 to 7 are the towers */
enum { SIDE_UP, SIDE_RIGHT, SIDE_DOWN, SIDE_LEFT, SIDES };
enum { ENTRANCE_COUNT = 10, MAZE_CELLS = 256 };

/* Each dungeon has its own Map and Compass, which its enemies drop: see finds.h. */
typedef enum { FIND_NONE, FIND_MAP, FIND_COMPASS } DungeonFind;
enum { FIND_KINDS = 2, FOUND_HEART, FOUND_TREASURE /* not a dungeon's, but told in the same way, with a tune: his most health went up, or he took found_item */ };

/* One that was dropped and not taken yet. It goes when he leaves, or after a while; see finds.h. */
typedef struct {
    bool lies;
    uint8_t cell, x, y;
    uint16_t age; /* in steps; not saved */
} Dropped;

/* What a dungeon's cells are worked out from: the original's starting number, and the
 * plan of ours that changes them: 1 is Dungeon 1's, and 0 the maze as the original has it. */
typedef struct { uint8_t seed, plan; } Maze;

/* What the player has found so far. */
typedef struct {
    uint8_t visited[ROOM_COUNT]; /* one bit for each screen */
    uint8_t maze_visited[ENTRANCE_COUNT][MAZE_CELLS / 8]; /* the same for the cells of each dungeon */
    uint16_t entrances; /* dungeon entrances he has fallen into: bit 0 is Dungeon 1 */
    bool gate_open;     /* the final tower's, once all bells are burned */
    uint8_t room, screen; /* where he is */
    uint8_t sheet;        /* and the sheet that is on */
    uint8_t dungeon;      /* the dungeon he fell into last: 0 is Dungeon 1 */
    Maze maze;            /* its cells */
    uint8_t cell;         /* the one he is in */
    uint8_t maze_reach[MAZE_CELLS / 8]; /* its cells that can be walked to: some are walled off */
    int8_t way_out;                     /* the side of that cell to leave by for its exit, as maze_way */
    uint16_t dungeon_maps, compasses;   /* found so far, one bit for each dungeon, as in entrances */
    uint16_t exits_shown;               /* by the Fire Magic, in the same way */
    uint8_t maze_kills[ENTRANCE_COUNT]; /* enemies slain in each dungeon, up to when the finds are certain; halved when one falls */
    Dropped dropped[ENTRANCE_COUNT][FIND_KINDS]; /* by DungeonFind - 1 */
    bool find_fell; /* one of them fell in this room since he came in, so no other does and no kill counts */
    uint8_t chests_broken[ENTRANCE_COUNT][MAZE_CELLS / 8];
    bool shop_doors; /* the merchants of those two have doors of their own; see shopdoors.h */
    bool shops_first; /* two dungeon entrances lead to a shop until all bells are burned, as in the original */
    bool no_finds, no_chests, no_fire; /* the Maps and Compasses, the chests, or what the Fire Magic shows, are switched off: see changes.def */
    bool seen_marks; /* shops and treasures are marked where he has been, and broken chests too */
} Map;

typedef struct {
    int room, screen; /* room is -1 where there is no square */
} MapSquare;

typedef struct {
    int sheet, col, row; /* rows count upward */
} MapPlace;

/* The prince stands on this screen. In a dungeon (ROOM_MAZE), here and below, a
 * screen is a cell. */
void map_visit(Map *map, int room, int screen);
bool map_visited(const Map *map, int room, int screen);

/* Where a screen lies. Shops lie on the entrance that leads to them, and a double
 * on the room it copies. The shops in a dungeon lie on the cell he left. */
MapPlace map_place(const Map *map, int room, int screen);
MapSquare map_square(MapPlace place);

/* The next place on that side; the courtyard joins its own ends, and so do the dungeons. */
MapPlace map_beside(MapPlace place, int side);
bool map_wall(MapPlace place, int side);
/* A door on that side of a square. In a hidden double, only the double's own way
 * out counts: the doors of the room it copies are not there. In a dungeon, it is
 * the one he is in. */
bool map_door(const Map *map, MapPlace place, int side);

/* The dungeon whose entrance the player has found on this screen, or -1. */
int map_entrance(const Map *map, MapSquare square);

/* Whether that entrance leads to a shop and nothing else: two do in the original, until all bells are burned. */
bool map_only_shop(const Map *map, int dungeon);

/* Whether a shop he has been to has its door on this square; see shopdoors.h. */
bool map_shop_door(const Map *map, MapSquare square);

/* How much of a screen the maps may show. */
typedef enum {
    SEEN_NO,
    SEEN_ON_MAP, /* only on this dungeon's Map, or shown by the Fire Magic: drawn in grey */
    SEEN_VISITED
} MapSeen;
MapSeen map_seen(const Map *map, int room, int screen);

/* What the maps mark on a square of a dungeon: everything with its Compass; without it, shops
 * and treasures where he has been, and the exit once the Fire Magic has shown it. */
typedef enum { MARK_NONE, MARK_SHOP, MARK_ITEM, MARK_EXIT, MARK_TAKEN /* a chest he has broken */ } MapMark;
MapMark map_mark(const Map *map, MapSquare square);

/* Whether the Fire Magic has shown the way out of the dungeon he is in. */
bool map_exit_shown(const Map *map);

/* The Map or else the Compass that was dropped in a cell of the dungeon he is in; a DungeonFind. */
int map_find(const Map *map, int cell);

/* Whether a cell of the dungeon he is in is for a chest, broken or not: every dead end with
 * nothing else. */
bool map_chest_room(const Map *map, int cell);

/* Whether a chest stands there: until he breaks it. */
bool map_chest(const Map *map, int cell);

/* The room that this one is a hidden double of, else the room itself. */
int map_original(int room);

/* The room to draw where this one lies: the hidden double he is in takes the place of the room it copies. */
int map_room_shown(const Map *map, int room);
