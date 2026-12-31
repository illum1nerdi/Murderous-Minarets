#include "shopdoors.h"

#include "art.h"
#include "item_art.h"
#include "ramps.h"
#include "rich_art.h"
#include "world.h"

#include <math.h>

const ShopDoor shop_doors[SHOP_DOORS] = {
    { 0x29, 2,  4,  6, 0x31, 0x42 },
    { 0x2E, 2, 23, 14, 0x36, 0x47 },
};

/* Sprites of 8x16 with one palette each: five for the board and three in the doorway. */
enum { BOARD_W = 36, BOARD_H = 18, BOARD_ABOVE = 17, BLACK = 0x0F };
static const uint8_t BOARD_COLORS[4] = { 0, 0x07, 0x27, 0x37 };
static const char BOARD[BOARD_H][BOARD_W + 1] = {
    ".....2........................2.....",
    ".....3........................3.....",
    ".....2........................2.....",
    ".....3........................3.....",
    ".....2........................2.....",
    ".2222222222222222222222222222222222.",
    "211111111111111111111111111111111112",
    "211111111111111111111111111111111112",
    "211333331133111331133333113333331112",
    "213311133133111331331113313311133112",
    "213311111133111331331113313311133112",
    "211333331133333331331113313333331112",
    "211111122122111221221112212211111112",
    "212211122122111221221112212211111112",
    "211222221122111221122222112211111112",
    "211111111111111111111111111111111112",
    "211111111111111111111111111111111112",
    ".2222222222222222222222222222222222.",
};

static const ShopDoor *door_of(const Game *g) {
    for (int i = 0; i < SHOP_DOORS && g->map.shop_doors; i++)
        if (shop_doors[i].room == g->room.id) return &shop_doors[i];
    return 0;
}

void shop_door_build(Game *g, const Rom *rom) {
    enum { BANK_ROOMS = 1, DOORWAY = 0x9EC5 }; /* the castle's own doorway, whose tiles all these rooms have */
    const ShopDoor *door = door_of(g);
    if (!door) return;
    g->room.shop_col = (uint8_t)(door->screen * SCREEN_COLS + door->col);
    g->room.shop_row = door->row;
    /* One has a window above it where the board hangs. The walls repeat every four rows. */
    for (int y = door->row - 2; y < door->row; y++)
        for (int x = 0; x < SHOP_DOOR_COLS; x++) g->room.tile[y][g->room.shop_col + x] = g->room.tile[y + 4][g->room.shop_col + x];
    for (int y = 0; y < SHOP_DOOR_ROWS; y++)
        for (int x = 0; x < SHOP_DOOR_COLS; x++) g->room.tile[door->row + y][g->room.shop_col + x] = rom_byte(rom, BANK_ROOMS, DOORWAY + (unsigned)(y * SHOP_DOOR_COLS + x));
}

bool shop_door_exit(const Game *g, const Rom *rom, Warp *warp) {
    if (!g->map.shop_doors) return false;
    for (int i = 0; i < SHOP_DOORS; i++) {
        const ShopDoor *door = &shop_doors[i];
        if (g->room.id == door->shop) { /* back in front of it */
            *warp = (Warp){ .mode = MODE_WIDE, .room = door->room, .screen = door->screen,
                            .x = (uint8_t)(door->col * 8 + 8), .y = (uint8_t)((door->row + SHOP_DOOR_ROWS) * 8) };
            return true;
        }
        if (g->room.id != door->room) continue;
        const Cell at = game_cell(g, g->x + 8, g->y + 8);
        const int col = at.col - door->screen * SCREEN_COLS - door->col, row = at.row - door->row;
        if (col < 0 || col >= SHOP_DOOR_COLS || row < 0 || row > SHOP_DOOR_ROWS) continue;
        *warp = link_record(rom, door->link);
        return true;
    }
    return false;
}

/* A red curtain hangs in the doorway's arch, and a mat lies in it. */
static int doorway_color(int x, int y) {
    enum { WIDTH = 20, TOP = 12, MAT = 36, BOTTOM = SHOP_DOOR_ROWS * 8 };
    const int edge = x < WIDTH / 2 ? x : WIDTH - 1 - x, long_ = edge < 3 ? 11 : edge < 6 ? 8 : x % 6 > 2 ? 7 : 6;
    if (y >= TOP && y < TOP + long_) return x % 5 == 4 ? BLACK : y == TOP + long_ - 1 ? 0x26 : 0x16;
    if (y >= MAT && y < BOTTOM) return y == MAT ? 0x17 : y >= BOTTOM - 3 ? 0x17 : 0x07;
    return BLACK;
}

/* The same with folds in the curtain, for the 16-bit graphics. */
static Color rich_doorway(int x, int y) {
    const int nes = doorway_color(x, y);
    if (nes == BLACK && x % 5 != 4) return color_rich(14, 12, 32);
    const bool curtain = y < 30;
    float c[3];
    if (curtain) ramp_at(&ramps[RAMP_RED], (nes == 0x26 ? .74f : .5f) + .24f * sinf((float)x * 1.2566f) - .02f * (float)(23 - y), c);
    else ramp_at(&ramps[RAMP_WOOD], nes == 0x17 ? .62f : (x + y) % 2 ? .42f : .34f, c);
    return color_rich(c[0], c[1], c[2]);
}

void render_shop_door(const Game *g, Color out[VIEW_H][VIEW_W]) {
    enum { LEFT = 6, WIDTH = 20 };
    const ShopDoor *door = door_of(g);
    if (!door || !g->room.shop_row) return;
    const int left = (door->screen - g->screen) * VIEW_W + door->col * 8 - g->scroll + ROOM_WIDTH, top = door->row * 8;
    for (int y = 0; y < SHOP_DOOR_ROWS * 8; y++)
        for (int x = 0; x < WIDTH; x++) {
            const int at = (left + LEFT + x) % ROOM_WIDTH;
            if (at < VIEW_W && color_dark(out[top + y][at])) out[top + y][at] = art_rich(g) ? rich_doorway(x, y) : (Color)doorway_color(x, y);
        }
    uint8_t board[BOARD_H][BOARD_W];
    for (int i = 0; i < BOARD_H * BOARD_W; i++) board[i / BOARD_W][i % BOARD_W] = BOARD[i / BOARD_W][i % BOARD_W] == '.' ? ART_CLEAR : BOARD_COLORS[BOARD[i / BOARD_W][i % BOARD_W] - '0'];
    const RichPicture *rich = art_rich(g) ? rich_thing(board[0], BOARD_W, BOARD_H, BOARD_W, RICH_THING) : 0;
    for (int y = 0; y < BOARD_H; y++)
        for (int x = 0; x < BOARD_W; x++) {
            const int at = (left + SHOP_DOOR_COLS * 4 - BOARD_W / 2 + x) % ROOM_WIDTH;
            if (board[y][x] != ART_CLEAR && at < VIEW_W) out[top - BOARD_ABOVE + y][at] = rich ? rich->dot[y][x] : board[y][x];
        }
}
