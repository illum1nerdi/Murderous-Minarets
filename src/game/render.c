#include "render.h"

#include "maze.h"

/* Sprite tables in the original's code bank, by sprite number. */
enum { TILE_LEFT = 0xD514, FLAGS_LEFT = 0xD600, TILE_RIGHT = 0xD6EC, FLAGS_RIGHT = 0xD7D8, SWORD_FRAMES = 0x9512 };

static int pattern(const Room *room, unsigned tile_addr, int x, int y) {
    unsigned a = tile_addr + (unsigned)y;
    return (room->chr[a] >> (7 - x) & 1) | (room->chr[a + 8] >> (7 - x) & 1) << 1;
}

static void sprite_8x16(const Room *room, int tile, int flags, int left, int top, uint8_t out[VIEW_H][VIEW_W]) {
    unsigned base = (tile & 1) * 0x1000u + (tile & 0xFE) * 16u;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 8; x++) {
            int px = left + x, py = top + y;
            if (px < 0 || px >= VIEW_W || py < 0 || py >= VIEW_H) continue;
            int sy = flags & 0x80 ? 15 - y : y, sx = flags & 0x40 ? 7 - x : x;
            int c = pattern(room, base + (sy & 8) * 2u, sx, sy & 7);
            if (c) out[py][px] = room->palette[16 + (flags & 3) * 4 + c];
        }
    }
}

/* The blink steps through the sprite palettes. */
static void sprite_16x16(const Room *room, const Rom *rom, int number, int blink, int x, int y, uint8_t out[VIEW_H][VIEW_W]) {
    sprite_8x16(room, rom_byte(rom, 0, TILE_LEFT + number), rom_byte(rom, 0, FLAGS_LEFT + number) + (blink & 3), x, y, out);
    sprite_8x16(room, rom_byte(rom, 0, TILE_RIGHT + number), rom_byte(rom, 0, FLAGS_RIGHT + number) + (blink & 3), x + 8, y, out);
}

static void number(const Room *room, int value, int x, uint8_t out[VIEW_H][VIEW_W]) {
    for (int div = 100; div; div /= 10, x += 8) sprite_8x16(room, 0xE8 + value / div % 10 * 2, 0, x, 0x11, out);
}

void render_game(const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    const Room *room = &g->room;
    for (int y = 0; y < VIEW_H; y++) {
        for (int x = 0; x < VIEW_W; x++) {
            const Cell at = game_cell(g, x, y);
            const int px = (room->mode == MODE_TALL ? x : x + g->scroll) & 7, py = (room->mode == MODE_TALL ? y + g->scroll : y) & 7;
            const int c = pattern(room, 0x1000u + room->tile[at.row][at.col] * 16u, px, py);
            out[y][x] = room->palette[c ? room->palette_of[at.row / 2][at.col / 2] * 4 + c : 0];
        }
    }
    render_entrances(g, out);
    for (int i = ENEMY_MAX - 1; i >= 0; i--) {
        const Enemy *e = &g->enemy[i];
        if (e->built && !e->hidden) sprite_16x16(room, rom, e->frame, e->stun, e->view_x, e->view_y, out);
    }
    const int reel = g->hurt ? g->clock - 1 : 0;
    if (g->sword.active)
        sprite_16x16(room, rom, rom_byte(rom, 0, SWORD_FRAMES + g->sword.dir), 0, g->sword.x, g->sword.y, out);
    sprite_16x16(room, rom, g->frame_top, reel, g->x, g->y - 16, out);
    sprite_16x16(room, rom, g->frame_bottom, reel, g->x, g->y, out);
    number(room, g->hp, 0x60, out);
    sprite_8x16(room, 0xFC, 0, 0x78, 0x11, out);
    number(room, g->hp_max, 0x80, out);

    /* Each fade step takes one level of brightness off every NES color. */
    if (g->fade)
        for (int y = 0; y < VIEW_H; y++)
            for (int x = 0; x < VIEW_W; x++) out[y][x] = out[y][x] >= g->fade * 16 ? out[y][x] - g->fade * 16 : 0x0F;
}
