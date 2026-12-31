#include "room.h"

#include <string.h>

/* Where the original keeps its room data (CPU addresses). */
enum {
    BANK_CODE = 0,
    BANK_ROOMS = 1,
    BANK_SPRITES = 2,
    BANK_TILES = 3,

    ROOM_FIRST_SCREEN = 0x8127, /* by room: index into SCREEN_LIST */
    SCREEN_LIST = 0xCFBD,
    PTR_SCREENS = 0x806E, /* 64 block numbers per screen */
    PTR_BLOCKS_A = 0x8070, /* 16 tile numbers per block */
    PTR_BLOCKS_B = 0x8072,
    ROOM_BLOCK_SET = 0x8697,
    ROOM_COLOR_MODE = 0x8729, /* 0, 1: by block; 2: by screen row */
    BLOCK_COLORS = 0xCDBD,
    ROOM_ROW_COLORS = 0x87B7,
    ROOM_PALETTE = 0x8804,
    SPRITE_PALETTE = 0x892D,
    ROOM_SPRITE_TINT = 0x88B1,
    SPRITE_TINTS = 0x8911,

    ROOM_TERRAIN = 0x92AE,
    ROOM_TILESET = 0x8231,

    TILE_LISTS = 0x811C,

    SPRITE_LISTS = 0x8041,
    SPRITES_PRINCE = 0x4A,
    KINDS_END = 0xFF,

    ITEM_TILES = 9, /* list with the pictures of all items */
    ITEM_PICTURES = 0xF324, /* by item: tile number in that list */
    ITEM_HEART = 0x7F,
    ITEM_BELL = 0x12,
    ITEM_PLACE = 0x10C0,
    MACE_TILES = 13, /* list with the magic mace */
    MACE_PLACE = 0x0E00
};

void room_menu_picture(const Rom *rom, int tile, uint8_t out[PICTURE_BYTES]) {
    uint8_t all[CHR_SIZE] = { 0 };
    rom_unpack_tiles(rom, BANK_TILES, rom_word(rom, BANK_TILES, TILE_LISTS + ITEM_TILES * 2), all);
    memcpy(out, all + 0x1000 + tile * 16, PICTURE_BYTES);
}

void room_item_tiles(const Rom *rom, int item, uint8_t tile[4][16]) {
    room_menu_picture(rom, rom_byte(rom, BANK_CODE, ITEM_PICTURES + (unsigned)item * 2), tile[0]);
}

/* The room's item, copied to where its sprite looks for it. */
void room_load_item(Room *room, const Rom *rom, int item) {
    room_menu_picture(rom, rom_byte(rom, BANK_CODE, ITEM_PICTURES + (unsigned)item * 2), room->chr + ITEM_PLACE);
}

void room_load_heart(Room *room, const Rom *rom) {
    enum { SHOT_AND_HEART = 13 };
    rom_unpack_tiles(rom, BANK_TILES, rom_word(rom, BANK_TILES, TILE_LISTS + SHOT_AND_HEART * 2), room->chr);
}

/* The original leaves the mace in video memory from an earlier room; ours start clean. */
static void load_mace(Room *room, const Rom *rom) {
    uint8_t all[CHR_SIZE] = { 0 };
    rom_unpack_tiles(rom, BANK_TILES, rom_word(rom, BANK_TILES, TILE_LISTS + MACE_TILES * 2), all);
    memcpy(room->chr + MACE_PLACE, all + MACE_PLACE, 64);
}

void room_load_sprites(Room *room, const Rom *rom, int kind) {
    rom_unpack_tiles(rom, BANK_SPRITES, rom_word(rom, BANK_SPRITES, SPRITE_LISTS + (unsigned)kind * 2), room->chr);
}

static void load_tiles(Room *room, const Rom *rom) {
    /* Compressed lists that make up each tile set; -1 ends a row. The 13 is the
     * enemies' shot and the hidden heart, which the original adds later in some rooms. */
    static const int8_t sets[][6] = {
        { 0, 1, 4, 10, 13, -1 }, { 0, 1, 5, 10, 13, -1 }, { 0, 1, 6, 10, 13, -1 }, { 0, 1, 7, 10, -1 }, { 0, 1, 8, 10, 13, -1 },
    };
    memset(room->chr, 0, sizeof room->chr);
    load_mace(room, rom);
    const int8_t *set = sets[rom_byte(rom, BANK_CODE, ROOM_TILESET + room->id)];
    for (int i = 0; set[i] >= 0; i++)
        rom_unpack_tiles(rom, BANK_TILES, rom_word(rom, BANK_TILES, TILE_LISTS + set[i] * 2), room->chr);
    const bool bell = room->id == 0 || (room->id >= 0x0F && room->id <= 0x15);
    room_load_item(room, rom, bell ? ITEM_BELL : ITEM_HEART);
    room_load_sprites(room, rom, SPRITES_PRINCE);
}

void room_load_ending(Room *room, const Rom *rom) {
    static const uint8_t lists[] = { 3, 2, 14, 15 }; /* the fire, then the throne room */
    for (size_t i = 0; i < (room->id == ROOM_THRONE ? sizeof lists : 2); i++) rom_unpack_tiles(rom, BANK_TILES, rom_word(rom, BANK_TILES, TILE_LISTS + lists[i] * 2u), room->chr);
}

void room_load_kinds(Room *room, const Rom *rom, unsigned kinds) {
    for (int kind; (kind = rom_byte(rom, BANK_SPRITES, kinds)) != KINDS_END; kinds++) room_load_sprites(room, rom, kind);
}

static void load_palette(Room *room, const Rom *rom) {
    unsigned colors = rom_word(rom, BANK_ROOMS, ROOM_PALETTE + room->id * 2);
    for (int i = 0; i < 16; i++) {
        room->palette[i] = rom_byte(rom, BANK_ROOMS, colors + i);
        room->palette[16 + i] = rom_byte(rom, BANK_ROOMS, SPRITE_PALETTE + i);
    }
    unsigned tint = SPRITE_TINTS + rom_byte(rom, BANK_ROOMS, ROOM_SPRITE_TINT + room->id) * 4u;
    for (int i = 0; i < 4; i++) room->palette[16 + 5 + i * 2] = rom_byte(rom, BANK_ROOMS, tint + i);
}

void room_show_screen(Room *room, const Rom *rom, int s, int shown) {
    const int id = room->id;
    const unsigned screens = rom_word(rom, BANK_ROOMS, PTR_SCREENS);
    const unsigned blocks = rom_word(rom, BANK_ROOMS, rom_byte(rom, BANK_ROOMS, ROOM_BLOCK_SET + id) ? PTR_BLOCKS_B : PTR_BLOCKS_A);
    const int color_mode = rom_byte(rom, BANK_ROOMS, ROOM_COLOR_MODE + id);
    const unsigned screen = screens + (unsigned)shown * 64u;
    for (int b = 0; b < 64; b++) {
        int block = rom_byte(rom, BANK_ROOMS, screen + b);
        int col = s * SCREEN_COLS + b % 8 * 4, row = b / 8 * 4;
        unsigned colors;
        if (color_mode == 2)
            colors = rom_byte(rom, BANK_ROOMS, rom_word(rom, BANK_ROOMS, ROOM_ROW_COLORS + (id - 0x26) * 2) + b / 8);
        else
            colors = rom_byte(rom, BANK_ROOMS, BLOCK_COLORS + color_mode * 256 + block);
        for (int i = 0; i < 16 && row + i / 4 < SCREEN_ROWS; i++)
            room->tile[row + i / 4][col + i % 4] = rom_byte(rom, BANK_ROOMS, blocks + block * 16u + i);
        for (int i = 0; i < 4 && row / 2 + i / 2 < SCREEN_ROWS / 2; i++)
            room->palette_of[row / 2 + i / 2][col / 2 + i % 2] = colors >> (i * 2) & 3;
    }
}

void room_load(Room *room, const Rom *rom, int id, RoomMode mode, int fixed_screen) {
    room->id = id;
    room->mode = mode;
    room->shop_col = room->shop_row = 0;
    load_tiles(room, rom);
    load_palette(room, rom);

    unsigned terrain = rom_word(rom, BANK_CODE, ROOM_TERRAIN + id * 2);
    for (int i = 0; i < 256; i++) room->terrain[i] = rom_byte(rom, BANK_CODE, terrain + i);

    const unsigned first = rom_byte(rom, BANK_ROOMS, ROOM_FIRST_SCREEN + id);
    for (int s = 0; s < ROOM_SCREENS; s++)
        room_show_screen(room, rom, s, mode == MODE_SINGLE ? fixed_screen : rom_byte(rom, BANK_ROOMS, SCREEN_LIST + first + s));
}
