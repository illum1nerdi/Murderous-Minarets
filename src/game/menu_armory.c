/* The look "Armory" for the status screen and "Shop counter" for the merchants'. */
#include "menu.h"
#include "menu_art.h"

enum { WHITE_TEXT, GOLD_TEXT };
enum { GOLD = 0, RED = 1, PRINCE_X = 96, PRINCE_Y = 8, ROWS = 30, COLS = 32, TEXT_COL = 2 };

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
    for (int i = 0; i < count; i++) draw_tile(menu_font[font][text[i] - ' '], GOLD, (col + i) * 8, row * 8, false, false, false, out);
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

static void draw_icon(int item, MenuSpot at, uint8_t out[VIEW_H][VIEW_W]) {
    const MenuIcon *icon = &menu_icon[item];
    for (int i = 0; i < 4; i++) draw_tile(icon->tile[i], icon->palette, at.x + i % 2 * 8, at.y + i / 2 * 8, false, false, false, out);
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

static void draw_status(const Menu *m, const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    enum { STATS = 12, LEFT = 2, RIGHT = 24, NAME = 21, HELP = 23, LINE = 27 };
    draw_screen(menu_armory_name, menu_armory_block, out);
    for (int i = 0; i < 14 * 8; i++) draw_tile(menu_prince[i], RED, PRINCE_X + i % 8 * 8, PRINCE_Y + i / 8 * 8, true, false, false, out);
    draw_words("HP", LEFT, STATS, GOLD_TEXT, out);
    draw_number(g->hp, LEFT + 7, STATS, out);
    draw_words("MAX", LEFT, STATS + 1, GOLD_TEXT, out);
    draw_number(g->hp_max, LEFT + 7, STATS + 1, out);
    draw_words("DEF", LEFT, STATS + 3, GOLD_TEXT, out);
    draw_number(g->inv.defense, LEFT + 7, STATS + 3, out);
    draw_words("ATK", RIGHT, STATS, GOLD_TEXT, out);
    draw_number(sword_strength(rom, sword_kind(g)), RIGHT + 6, STATS, out);
    draw_words("LUDDER", RIGHT, STATS + 2, GOLD_TEXT, out);
    draw_number(g->coins, RIGHT + 6, STATS + 3, out);

    for (int i = 0; i < MENU_PLACES; i++) {
        const int item = menu_item_at(m, g, rom, i);
        const MenuSpot at = m->look->status_spot[i];
        if (item) draw_icon(item, at, out);
        else
            for (int y = 7; y < 9; y++)
                for (int x = 6; x < 10; x++) out[at.y + y][at.x + x] = menu_palette[GOLD][1];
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

static void draw_shop(const Menu *m, const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    enum { MERCHANT_X = 120, MERCHANT_Y = 97, COUNTER = 128, PRICE = 20, NAME = 23, HELP = 25, LINE = 28 };
    draw_screen(menu_counter_name, menu_counter_block, out);
    draw_merchant(g, rom, m->clock, MERCHANT_X, MERCHANT_Y, COUNTER, out);
    draw_words("LUDDER", 2, 1, GOLD_TEXT, out);
    draw_number(g->coins, 6, 2, out);
    for (int i = 0; i < SHOP_GOODS; i++) {
        const MenuSpot at = m->look->shop_spot[i];
        const ShopGood good = shop_offer(g, rom, i);
        draw_icon(good.item, at, out); /* on the console the blue ones are sprites: the shop has no blue */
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

/* As in the original's shops: he stands beside a black cloth with the goods on it. */
static void draw_shop_room(const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    enum { MERCHANT_X = 0x38, MERCHANT_Y = 0x90, GOODS_X = 80, APART = 32, PRICE = 21, HINT = 6 };
    if (g->fade || g->arriving) return;
    draw_merchant(g, rom, g->clock, MERCHANT_X, MERCHANT_Y, VIEW_H, out);
    for (int i = 0; i < SHOP_GOODS; i++) {
        const ShopGood good = shop_offer(g, rom, i);
        const MenuSpot at = { (uint8_t)(GOODS_X + i * APART), 0x92 };
        draw_icon(good.item, at, out);
        draw_number(good.price, at.x / 8 + (good.price < 100 ? 2 : 3), PRICE, out);
    }
    static const char hint[] = " Press A to trade ";
    draw_words(hint, (COLS - (int)sizeof hint + 1) / 2, HINT, WHITE_TEXT, out);
}

const MenuLook menu_look_armory = {
    .status_spot = {
        { 24, 136 }, { 48, 136 }, { 72, 136 }, { 96, 136 }, { 120, 136 }, { 144, 136 }, { 168, 136 }, { 192, 136 }, { 216, 136 },
        [MENU_WORN + WORN_HELMET] = { 32, 8 }, [MENU_WORN + WORN_SHIELD] = { 32, 40 }, [MENU_WORN + WORN_ARMOR] = { 32, 72 },
        [MENU_WORN + WORN_SWORD] = { 208, 8 }, [MENU_WORN + WORN_GLOVES] = { 208, 40 }, [MENU_WORN + WORN_SHOT] = { 208, 72 },
    },
    .shop_spot = { { 56, 136 }, { 120, 136 }, { 184, 136 } },
    .draw_status = draw_status, .draw_shop = draw_shop, .draw_shop_room = draw_shop_room,
};
