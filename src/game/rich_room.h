/* The rooms of the 16-bit graphics: the same stones as in scenery.c, with a ramp of colors
 * for each material, stones that differ a little, and light that fades smoothly. */
#pragma once
#include "colors.h"

#include <stdint.h>

/* Which part of the room a dot belongs to. */
typedef enum { FLOOR, WALL, LEFT, RIGHT, FRONT, FRONT_LEFT, FRONT_RIGHT, BROKEN, LOW_WALL, WATER, STAIRS, STAIRS_EDGE, ROUGH, BUTTRESS, VOID, RING_DARK, RING_LIGHT,
    MIXED /* each dot shows which it is; only while the room is being read */
} Kind;

/* What it is made of. All from MATTER_PLAIN on is furniture, laid over the stonework. */
typedef enum { MATTER_STONE, MATTER_CLIFF, MATTER_GRASS, MATTER_WATER,
    MATTER_PLAIN, MATTER_DOOR, MATTER_GLASS, MATTER_FIRE, MATTER_HOLY_FIRE, MATTER_MARBLE, MATTER_WOOD, MATTER_IRON, MATTER_BONE, MATTER_BUSH, MATTER_BOULDER, MATTER_MASONRY, MATTER_HOLE, MATTER_COUNT
} Matter;

typedef enum { LOOK_STONE, LOOK_LEDGE, LOOK_YARD, LOOK_HALL } RoomLook;

enum { MOST_FIRES = 32 };
typedef struct { int count; int16_t x[MOST_FIRES], y[MOST_FIRES], top[MOST_FIRES], bottom[MOST_FIRES]; } Fires;

/* The planes have a byte for each dot: its Kind, its palette, the shade its picture has, 0 to
 * 3, how many shades were taken off that since, and its Matter. */
typedef struct {
    int w, h;
    RoomLook look;
    const uint8_t *kind, *palette, *art, *dims, *matter;
    const uint8_t (*colors)[4]; /* the four palettes */
    const Fires *fires;
} RichRoom;

enum { RICH_ROOM_MOST = 8 * 256 * 240 };

/* Paints w * h dots. With again, out still has this room at another moment, and only what
 * looks different now is painted, by the same light: flames, or grass that flashes. */
void rich_room(const RichRoom *room, bool again, Color *out);
