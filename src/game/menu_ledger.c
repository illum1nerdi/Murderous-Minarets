/* The look "Royal ledger" for the status screen and "Shop counter" for the merchants'. */
#include "buttons.h"
#include "item_art.h"
#include "menu.h"
#include "menu_art.h"
#include "merchant.h"
#include "world.h"

enum { WHITE_TEXT, GOLD_TEXT };
enum { GOLD = 0, RED = 1, ROWS = 30, COLS = 32, TEXT_COL = 2 };

static void draw_tile(int number, int palette, int x, int y, bool see_through, bool flip_x, bool flip_y, uint8_t out[VIEW_H][VIEW_W]) {
    const uint8_t *tile = menu_tile[number];
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 8; col++) {
            const int sy = flip_y ? 7 - row : row, sx = flip_x ? 7 - col : col;
            const int c = (tile[sy] >> (7 - sx) & 1) | (tile[sy + 8] >> (7 - sx) & 1) << 1;
            if (c || !see_through) out[y + row][x + col] = menu_palette[palette][c];
        }
}

static void draw_screen(const uint16_t name[], const uint8_t block[], uint8_t out[VIEW_H][VIEW_W]) {
    for (int i = 0; i < ROWS * COLS; i++) draw_tile(name[i], block[i], i % COLS * 8, i / COLS * 8, false, false, false, out);
}

static int length(const char *text) {
    int n = 0;
    while (text[n]) n++;
    return n;
}

static void draw_text(const char *text, int count, int col, int row, int font, uint8_t out[VIEW_H][VIEW_W]) {
    for (int i = 0; i < count; i++) draw_tile(menu_font[font][buttons_letter(text[i]) - ' '], GOLD, (col + i) * 8, row * 8, false, false, false, out);
    buttons_draw(text, count, col * 8, row * 8, out);
}

static void draw_words(const char *text, int col, int row, int font, uint8_t out[VIEW_H][VIEW_W]) {
    draw_text(text, length(text), col, row, font, out);
}

/* Ends just before the column. */
static void draw_number(int value, int end, int row, uint8_t out[VIEW_H][VIEW_W]) {
    do {
        const char digit = (char)('0' + value % 10);
        draw_text(&digit, 1, --end, row, WHITE_TEXT, out);
    } while (value /= 10);
}

/* The explanation, broken between words. */
static void draw_help(const char *text, int row, int row_step, uint8_t out[VIEW_H][VIEW_W]) {
    while (*text) {
        int count = length(text);
        if (count > ITEM_HELP_WIDTH)
            for (count = ITEM_HELP_WIDTH; count > 1 && text[count] != ' '; count--) {}
        draw_text(text, count, TEXT_COL, row, WHITE_TEXT, out);
        text += count;
        if (*text == ' ') text++;
        row += row_step;
    }
}

static void draw_icon(const Rom *rom, int item, MenuSpot at, uint8_t out[VIEW_H][VIEW_W]) {
    const ItemPicture *picture = item_picture(rom, item);
    for (int y = 0; y < ITEM_ART; y++)
        for (int x = 0; x < ITEM_ART; x++) out[at.y + y][at.x + x] = (*picture)[y][x] == ART_CLEAR ? 0x0F : (*picture)[y][x];
}

/* Four corners around the item, which move in and out. */
static void draw_highlight(MenuSpot at, unsigned clock, uint8_t out[VIEW_H][VIEW_W]) {
    const int apart = clock >> 4 & 1 ? 4 : 5;
    for (int i = 0; i < 4; i++) {
        const bool right = i & 1, low = i & 2;
        draw_tile(menu_bracket, GOLD, right ? at.x + 8 + apart : at.x - apart, low ? at.y + 8 + apart : at.y - apart, true, right, low, out);
    }
}

/* The original's shape, in new colors with the new graphics: two layers of sprites. Not below the line bottom. */
static void draw_merchant(const Game *g, const Rom *rom, unsigned clock, int x, int y, int bottom, uint8_t out[VIEW_H][VIEW_W]) {
    static const uint8_t frames[2][2] = { { 0x7C, 0x80 }, { 0x7E, 0x82 } };
    const int picture = clock >> 5 & 1;
    for (int row = 0; row < 32 && y + row < bottom; row++)
        for (int col = 0; col < 16; col++) {
            const int number = frames[picture][row / 16], old = sprite_pixel(&g->room, rom, number, col, row % 16);
            if (!g->new_art) {
                if (old) out[y + row][x + col] = (uint8_t)sprite_color(&g->room, rom, number, col, row % 16);
                continue;
            }
            const int c = (old + merchant_change[picture][row][col] - '0') % MERCHANT_COLORS;
            if (c) out[y + row][x + col] = merchant_color[c];
        }
}

/* Any health at all lights at least one pixel. */
static void draw_gauge(const Game *g, int col, int row, uint8_t out[VIEW_H][VIEW_W]) {
    enum { TILES = 11, PIXELS = 82, END = 5 /* pixels in the tile at either end */ };
    int lit = g->hp_max ? (g->hp * PIXELS + g->hp_max - 1) / g->hp_max : 0;
    for (int i = 0; i < TILES; i++) {
        const int part = i == 0 ? 0 : i == TILES - 1 ? 2 : 1;
        const int room = part == 1 ? 8 : END, here = lit < room ? lit : room;
        draw_tile(menu_gauge[part][here], RED, (col + i) * 8, row * 8, false, false, false, out);
        lit -= here;
    }
}

/* First tower first: still up there, carried, or burned. Two bells take three tiles. */
static void draw_bells(const Game *g, int col, int row, uint8_t out[VIEW_H][VIEW_W]) {
    for (int i = 0; i < BELL_COUNT; i++) {
        const uint16_t *bell = menu_bell[g->bells_burned >> i & 1 ? 2 : g->bells_taken >> i & 1 ? 1 : 0];
        const int first = i & 1, count = i & 1 ? 2 : 1;
        for (int part = first; part < first + count; part++)
            draw_tile(bell[part], RED, (col + i / 2 * 3 + part) * 8, row * 8, false, false, false, out);
    }
}

static void draw_status(const Menu *m, const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    enum { LEFT = 2, RIGHT = 18, HEAD = 6, ATTACK = 15, DEFENSE = 17, NUMBERS = 13, NAME = 20, HELP = 22, LINE = 27 };
    draw_screen(menu_ledger_name, menu_ledger_block, out);
    draw_words("HP", LEFT, 1, GOLD_TEXT, out);
    draw_number(g->hp, LEFT + 6, 1, out);
    draw_words("/", LEFT + 6, 1, WHITE_TEXT, out);
    draw_number(g->hp_max, LEFT + 10, 1, out);
    draw_gauge(g, LEFT, 3, out);
    draw_words("LUDDER", RIGHT, 1, GOLD_TEXT, out);
    draw_number(g->coins, RIGHT + 10, 1, out);
    draw_bells(g, RIGHT, 3, out);
    draw_words("EQUIPPED", 4, HEAD, GOLD_TEXT, out);
    draw_words("ITEMS", 21, HEAD, GOLD_TEXT, out);
    draw_words("ATTACK", 3, ATTACK, GOLD_TEXT, out);
    draw_number(sword_strength(rom, sword_kind(g)), NUMBERS, ATTACK, out);
    draw_words("DEFENSE", 3, DEFENSE, GOLD_TEXT, out);
    draw_number(g->inv.defense, NUMBERS, DEFENSE, out);

    for (int i = 0; i < MENU_PLACES; i++) {
        const int item = menu_item_at(m, g, rom, i);
        if (item) draw_icon(rom, item, m->look->status_spot[i], out);
    }
    draw_highlight(m->look->status_spot[m->place], m->clock, out);

    const int item = menu_item(m, g, rom);
    draw_words(menu_line(m, g, rom), TEXT_COL, LINE, GOLD_TEXT, out);
    if (!item) {
        static const char *const none[WORN_COUNT] = { "No Helmet", "No Shield", "No Armor", "No Sword", "One Sword at a Time", "Bare Hands" };
        draw_words(m->place < MENU_WORN ? "Nothing" : none[m->place - MENU_WORN], TEXT_COL, NAME, GOLD_TEXT, out);
        return;
    }
    char change[MENU_CHANGE_MAX];
    menu_change(g, rom, item, change);
    draw_words(item_name[item], TEXT_COL, NAME, GOLD_TEXT, out);
    draw_words(change, TEXT_COL + ITEM_HELP_WIDTH - length(change), NAME, WHITE_TEXT, out);
    draw_help(item_help[item], HELP, 2, out);
}

/* The four torches don't flicker together. */
static void draw_flames(unsigned clock, uint8_t out[VIEW_H][VIEW_W]) {
    static const uint8_t torch_x[4] = { 24, 64, 176, 216 }, offset[4] = { 0, 5, 11, 3 };
    enum { TORCH_Y = 56 };
    for (int i = 0; i < 4; i++)
        for (int part = 0; part < 4; part++)
            draw_tile(menu_flame[(clock + offset[i]) >> 3 & 1][part], RED, torch_x[i] + part % 2 * 8, TORCH_Y + part / 2 * 8, false, false, false, out);
}

static void draw_shop(const Menu *m, const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    enum { SELLER_X = 120, SELLER_Y = 97, COUNTER = 128, PRICE = 20, NAME = 23, HELP = 25, LINE = 28 };
    draw_screen(menu_counter_name, menu_counter_block, out);
    draw_flames(m->clock, out);
    draw_merchant(g, rom, m->clock, SELLER_X, SELLER_Y, COUNTER, out);
    draw_words("LUDDER", 2, 1, GOLD_TEXT, out);
    draw_number(g->coins, 6, 2, out);
    for (int i = 0; i < SHOP_GOODS; i++) {
        const MenuSpot at = m->look->shop_spot[i];
        const ShopGood good = shop_offer(g, rom, i);
        draw_icon(rom, good.item, at, out); /* on the console some are sprites, for want of palettes */
        draw_number(good.price, at.x / 8 + (good.price < 100 ? 2 : 3), PRICE, out);
    }
    draw_highlight(m->look->shop_spot[m->place], m->clock, out);

    const int item = menu_item(m, g, rom);
    char change[MENU_CHANGE_MAX];
    menu_change(g, rom, item, change);
    draw_words(item_name[item], TEXT_COL, NAME, GOLD_TEXT, out);
    draw_words(change, TEXT_COL + ITEM_HELP_WIDTH - length(change), NAME, WHITE_TEXT, out);
    draw_help(item_help[item], HELP, 1, out);
    draw_words(menu_line(m, g, rom), TEXT_COL, LINE, GOLD_TEXT, out);
}

/* The original's goods lie on a black cloth beside him. */
static void draw_cloth(const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    enum { GOODS_X = 80, GOODS_Y = 0x92, APART = 32, PRICE = 21 };
    for (int i = 0; i < SHOP_GOODS; i++) {
        const ShopGood good = shop_offer(g, rom, i);
        const MenuSpot at = { (uint8_t)(GOODS_X + i * APART), GOODS_Y };
        draw_icon(rom, good.item, at, out);
        draw_number(good.price, at.x / 8 + (good.price < 100 ? 2 : 3), PRICE, out);
    }
}

static void draw_shop_room(const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    enum { HINT = 6 };
    if (g->fade || g->arriving) return;
    const bool alone = merchant_alone(g);
    draw_merchant(g, rom, g->clock, alone ? MERCHANT_X : MERCHANT_OLD_X, MERCHANT_Y, VIEW_H, out);
    if (!alone) draw_cloth(g, rom, out);
    if (merchant_behind(g)) render_prince(g, rom, out);
    if (!merchant_near(g)) return;
    static const char hint[] = " Press " SIGN_OK " to trade ";
    draw_words(hint, (COLS - (int)sizeof hint + 1) / 2, HINT, WHITE_TEXT, out);
}

const MenuLook menu_look_ledger = {
    .status_spot = {
        { 144, 64 }, { 176, 64 }, { 208, 64 }, { 144, 96 }, { 176, 96 }, { 208, 96 }, { 144, 128 }, { 176, 128 }, { 208, 128 },
        [MENU_WORN + WORN_HELMET] = { 24, 64 }, [MENU_WORN + WORN_SHIELD] = { 56, 64 }, [MENU_WORN + WORN_ARMOR] = { 88, 64 },
        [MENU_WORN + WORN_SWORD] = { 24, 96 }, [MENU_WORN + WORN_GLOVES] = { 56, 96 }, [MENU_WORN + WORN_SHOT] = { 88, 96 },
    },
    .shop_spot = { { 56, 136 }, { 120, 136 }, { 184, 136 } },
    .draw_status = draw_status, .draw_shop = draw_shop, .draw_shop_room = draw_shop_room,
};
