/* The world map's picture in the NES's own form, made by tools/art/worldmap.py. */
#pragma once
#include "world.h"

/* A dungeon's cave and the way to it are tiles laid over the picture. */
typedef struct {
    uint8_t dungeon;
    uint16_t cell; /* row * 32 + column */
    uint8_t tile;
} WorldmapPatch;

extern const uint8_t worldmap_palette[16];
extern const uint8_t worldmap_block[15 * 16]; /* a palette for each 16x16 block */
extern const uint8_t worldmap_name[30 * 32];
extern const uint8_t worldmap_tile[][16]; /* the letters first: space ' - 0 to 9, A to Z */
extern const WorldmapPatch worldmap_patch[];
extern const int worldmap_patch_count;
extern const uint8_t worldmap_cave[DUNGEON_COUNT][2]; /* upper left corner, 24 by 16 dots */
extern const uint8_t worldmap_tower_top[7];           /* the line its roof starts on */
