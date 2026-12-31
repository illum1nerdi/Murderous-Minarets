/* The map of the world: its areas, the rooms in them and how they connect.
 * For anything that draws or looks up a map; the rules in links.c decide where
 * the prince really goes, and tests/world.c checks that the two agree. map.h lays
 * the same rooms out as squares. */
#pragma once
#include "links.h"

typedef enum {
    AREA_CASTLE,
    AREA_COURTYARD,
    AREA_TOWER_1, AREA_TOWER_2, AREA_TOWER_3, AREA_TOWER_4, AREA_TOWER_5, AREA_TOWER_6, AREA_TOWER_7, AREA_TOWER_8,
    /* Numbered by how far up the castle their entrances are. */
    AREA_DUNGEON_1, AREA_DUNGEON_2, AREA_DUNGEON_3, AREA_DUNGEON_4, AREA_DUNGEON_5,
    AREA_DUNGEON_6, AREA_DUNGEON_7, AREA_DUNGEON_8, AREA_DUNGEON_9, AREA_DUNGEON_10,
    AREA_SHOP,
    AREA_UNUSED, /* in the original's data, but nothing leads there */
    AREA_COUNT
} AreaId;

enum { ROOM_MAZE = 0x38, ROOM_MAZE_SHOP = 0x3D }; /* shared by all the dungeons */

extern const char *const area_name[AREA_COUNT]; /* names.c */

/* The area a room is in. A tower's side rooms and hidden doubles count as part of
 * it; room 1C joins Towers 1 and 5, and counts as Tower 1. The dungeons share
 * ROOM_MAZE, which gives AREA_DUNGEON_1: add the index of the dungeon he is in. */
AreaId world_area(int room);
RoomMode world_mode(int room);
int world_screens(int room); /* how many screens of it are in use, from screen 0 */

/* The seven bells in tower order: Tower 1's first. This order is the one to use
 * wherever bells are shown or counted. */
enum { BELL_COUNT = 7 };
typedef struct {
    uint8_t room;     /* the room at the top of the tower, where it hangs */
    uint8_t original; /* the original's bit for it at 01B1; bit 1 is unused there */
} Bell;
extern const Bell world_bells[BELL_COUNT];

typedef enum {
    WAY_DOOR,
    WAY_EDGE,   /* walk off the bottom of the screen */
    WAY_CLIMB,  /* a tower's dark doorway: terrain is a pit */
    WAY_DUNGEON /* unmarked floor; leads to an entry in the dungeon list */
} WayKind;

/* When a way is there. */
typedef enum {
    WHEN_ALWAYS,
    WHEN_BELL_LEFT,  /* a tower's front door, gone once its bell is taken */
    WHEN_BELLS_BURNED /* the gate to the last tower */
} WayWhen;

/* One way out of a screen. Ways are listed from both ends, except one-way ones. */
typedef struct {
    uint8_t room, screen;
    uint8_t col, row;   /* its upper left tile, on that screen */
    uint8_t side;       /* SIDES (none) for WAY_DUNGEON */
    uint8_t kind, when;
    uint8_t exit;       /* the terrain number link_exit wants; 0 at an edge */
    uint8_t to, to_screen; /* room and screen; for WAY_DUNGEON, the dungeon's index */
} Way;

extern const Way world_ways[];
extern const int world_way_count;

/* Dungeons. Each is a grid of 16 by 16 cells that wraps around at its edges.
 * Nothing but a starting number is stored: the original works out each cell when
 * the prince walks in, and so does maze_cell. A cell's number is row * 16 + column,
 * with row 0 at the bottom. The new dungeons (switch "newdungeons") are parts of those
 * mazes with the same numbers, so a saved game fits both. */
enum { DUNGEON_COUNT = ENTRANCE_COUNT, MAZE_SIZE = 16, MAZE_WAY_OUT = 0xFF /* the original's */ };

typedef struct {
    bool shop_first;                /* in the original leads to a shop until the seven bells are burned */
    Warp out;                       /* where its way out comes up */
    Maze maze;
    uint8_t start;                  /* the cell he falls into */
} Dungeon;

/* The spot in the castle that drops him in. */
const Way *dungeon_entrance(int index);

/* As the original has it, all from the ROM, or with its new plan. */
void dungeon_load(Dungeon *dungeon, const Rom *rom, int index, bool planned);

typedef enum {
    MAZE_PLAIN,
    MAZE_PILLARS,    /* two, from floor to ceiling */
    MAZE_WINDOWS     /* two, in the back wall */
} MazeInside;

typedef enum {
    RING_NONE,
    RING_BLIND, /* leads nowhere */
    RING_SHOP,
    RING_OUT    /* leads back to the castle */
} MazeRing;

typedef struct {
    bool open[4]; /* by side */
    uint8_t inside;   /* MazeInside */
    uint8_t ring;     /* MazeRing */
    uint8_t shop;     /* 0-7: which goods its shop sells */
    uint8_t value[4]; /* the numbers of the cells beside it, which also pick its walls and colors */
} MazeCell;

uint8_t maze_neighbor(uint8_t cell, int side);
MazeCell maze_cell(Maze maze, uint8_t cell);

/* The cell its way out is in, whether it has a cell at all, and where that lies in it:
 * columns from its left and rows from its bottom. */
uint8_t maze_out(Maze maze);
bool maze_has(Maze maze, uint8_t cell);
void maze_place(Maze maze, uint8_t cell, int *col, int *row);
void maze_size(Maze maze, int *cols, int *rows);

/* Whether that side of the cell is one of its outer walls. */
bool maze_edge(Maze maze, uint8_t cell, int side);

/* The enemies in a cell: all of one kind, and there again every time he comes in. */
enum { MAZE_ENEMIES = 8, MAZE_HELPERS_APART = 11 };
typedef struct { uint8_t x, y; } Spot;
typedef struct {
    uint8_t type; /* the original's number, as in the rooms' lists */
    uint8_t count, helpers;
    /* Some kinds have a second set of sprites: the upper halves of tall ones, or
     * the tail of a long one. Their numbers follow the others', or start from
     * MAZE_HELPERS_APART if helpers_apart. */
    bool helpers_apart;
    Spot at[MAZE_ENEMIES], helper[MAZE_ENEMIES];
    uint8_t colors[3]; /* of the enemies' palette */
} MazeEnemies;

MazeEnemies maze_enemies(const Rom *rom, Maze maze, uint8_t cell);

/* The side of a cell that the shortest way to maze_out leaves by; -1 in that cell, or if none leads there. */
int maze_way(Maze maze, uint8_t cell);

/* Marks the cells that can be walked to from the start, one bit for each. */
void maze_reach(Maze maze, uint8_t start, uint8_t reach[MAZE_CELLS / 8]);
