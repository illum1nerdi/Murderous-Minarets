/* The world map's picture in the NES's own form, made by tools/art/worldmap.py. */
#pragma once
#include "world.h"

/* The picture is taller than the screen and scrolls. The panel with the name stays still over it. */
enum { WORLDMAP_ROWS = 50, WORLDMAP_PANEL_ROWS = 4 };

/* A dungeon's cave and the way to it are tiles laid over the picture, and so is the
 * final tower's gate once it is open. An entrance that leads to a shop at first has a
 * second set, with only the way: the house at its end is drawn by worldmap.c. Last come
 * the checkmarks, each a tile over its cave. */
enum { WORLDMAP_OPEN_GATE = DUNGEON_COUNT, WORLDMAP_SHOP, WORLDMAP_DONE = WORLDMAP_SHOP + DUNGEON_COUNT };
typedef struct {
    uint8_t part; /* a dungeon, WORLDMAP_OPEN_GATE, or WORLDMAP_SHOP or WORLDMAP_DONE and the dungeon added */
    uint16_t cell; /* row * 32 + column */
    uint8_t tile;
} WorldmapPatch;

typedef struct {
    uint8_t x;
    uint16_t y; /* its middle */
} WorldmapCave;

extern const uint8_t worldmap_palette[16];
extern const uint8_t worldmap_block[WORLDMAP_ROWS / 2 * 16]; /* a palette for each 16x16 block */
extern const uint8_t worldmap_panel[WORLDMAP_PANEL_ROWS * 32]; /* all in the last palette */
extern const uint8_t worldmap_name[WORLDMAP_ROWS * 32];
extern const uint8_t worldmap_tile[][16]; /* the letters first: space ' - 0 to 9, A to Z, up and down arrows */
extern const WorldmapPatch worldmap_patch[];
extern const int worldmap_patch_count;
extern const WorldmapCave worldmap_cave[DUNGEON_COUNT];
