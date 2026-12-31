/* A room: up to eight 256x240 screens built from 32x32 blocks. Wide rooms place
 * them left to right. Tall rooms stack them, with screen 0 at the bottom. */
#pragma once
#include "rom.h"

enum {
    ROOM_START = 0x26, /* the castle hall where the game begins */
    ROOM_LAST_BOSSES = 0x3A, ROOM_LAST = 0x3C, /* the top of the Final Tower */
    ROOM_THRONE = 0x3E,
    ROOM_COUNT = 0x3E,
    ROOM_SCREENS = 8,
    SCREEN_COLS = 32,
    SCREEN_ROWS = 30,
    ROOM_COLS = ROOM_SCREENS * SCREEN_COLS,
    ROOM_WIDTH = ROOM_COLS * 8
};

typedef enum { MODE_WIDE, MODE_TALL, MODE_SINGLE } RoomMode;

/* What a background tile does to someone walking on it. */
enum {
    TERRAIN_WALL = 0,
    TERRAIN_FLOOR = 1,
    TERRAIN_DOORWAY = 2, /* passable only when walking straight up or down */
    TERRAIN_PIT = 3,
    TERRAIN_SLOW = 4,
    TERRAIN_EXIT = 5, /* this and above: exits and other special tiles */
    TERRAIN_DEADLY = 8, /* the broken edge of a castle floor */
    TERRAIN_FLAME = 10  /* the Holy Flame */
};

typedef struct Room {
    int id;
    RoomMode mode;
    uint8_t tile[SCREEN_ROWS][ROOM_COLS];
    uint8_t palette_of[SCREEN_ROWS / 2][ROOM_COLS / 2]; /* 0-3 for each 16x16 cell */
    uint8_t terrain[256];                               /* by tile number */
    uint8_t palette[32];                                /* NES color numbers */
    uint8_t chr[CHR_SIZE];                              /* sprites, then background */
    uint8_t shop_col, shop_row; /* the upper left tile of a doorway from shopdoors.h; row 0 where there is none */
} Room;

/* fixed_screen is the screen to show in a MODE_SINGLE room. */
void room_load(Room *room, const Rom *rom, int id, RoomMode mode, int fixed_screen);

/* Adds the pictures of a kind of enemy. */
void room_load_sprites(Room *room, const Rom *rom, int kind);

/* Puts another picture in place of one of its screens. */
void room_show_screen(Room *room, const Rom *rom, int screen, int shown);

/* One of the menus' pictures by its first tile: four tiles, down the left and then the right. */
enum { PICTURE_BYTES = 64 };
void room_menu_picture(const Rom *rom, int tile, uint8_t out[PICTURE_BYTES]);

/* Adds the pictures for the ending. */
void room_load_ending(Room *room, const Rom *rom);

/* Adds those for a list of kinds, which starts with the sword. */
void room_load_kinds(Room *room, const Rom *rom, unsigned kinds);

/* The four tiles of an ItemId's picture: upper and lower left, upper and lower right. */
void room_item_tiles(const Rom *rom, int item, uint8_t tile[4][16]);

/* The picture of an ItemId lying in the room; one at a time. */
void room_load_heart(Room *room, const Rom *rom); /* the hidden heart's, for a room that has none */
void room_load_item(Room *room, const Rom *rom, int item);
