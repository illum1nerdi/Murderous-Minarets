/* The look "Royal ledger" for the status screen and "Portrait and price list" for the merchants'. */
#include "menu.h"
#include "menu_art.h"
#include "world.h"

enum { WHITE_TEXT, NAME_TEXT, GOLD_TEXT };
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
    for (int i = 0; i < count; i++) draw_tile(menu_font[font][text[i] - ' '], GOLD, (col + i) * 8, row * 8, false, false, false, out);
}

static void draw_words(const char *text, int col, int row, int font, uint8_t out[VIEW_H][VIEW_W]) {
    draw_text(text, length(text), col, row, font, out);
}

/* Ends just before the column. */
static void draw_number(int value, int end, int row, int font, uint8_t out[VIEW_H][VIEW_W]) {
    do {
        const char digit = (char)('0' + value % 10);
        draw_text(&digit, 1, --end, row, font, out);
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
    draw_words("HP", LEFT, 1, NAME_TEXT, out);
    draw_number(g->hp, LEFT + 6, 1, WHITE_TEXT, out);
    draw_words("/", LEFT + 6, 1, WHITE_TEXT, out);
    draw_number(g->hp_max, LEFT + 10, 1, WHITE_TEXT, out);
    draw_gauge(g, LEFT, 3, out);
    draw_words("LUDDER", RIGHT, 1, NAME_TEXT, out);
    draw_number(g->coins, RIGHT + 10, 1, WHITE_TEXT, out);
    draw_bells(g, RIGHT, 3, out);
    draw_words("EQUIPPED", 4, HEAD, NAME_TEXT, out);
    draw_words("ITEMS", 21, HEAD, NAME_TEXT, out);
    draw_words("ATTACK", 3, ATTACK, NAME_TEXT, out);
    draw_number(sword_strength(rom, sword_kind(g)), NUMBERS, ATTACK, WHITE_TEXT, out);
    draw_words("DEFENSE", 3, DEFENSE, NAME_TEXT, out);
    draw_number(g->inv.defense, NUMBERS, DEFENSE, WHITE_TEXT, out);

    for (int i = 0; i < MENU_PLACES; i++) {
        const int item = menu_item_at(m, g, rom, i);
        if (item) draw_icon(item, m->look->status_spot[i], out);
    }
    draw_highlight(m->look->status_spot[m->place], m->clock, out);

    const int item = menu_item(m, g, rom);
    draw_words(menu_line(m, g, rom), TEXT_COL, LINE, NAME_TEXT, out);
    if (!item) {
        static const char *const none[WORN_COUNT] = { "No Helmet", "No Shield", "No Armor", "No Sword", "One Sword at a Time", "Bare Hands" };
        draw_words(m->place < MENU_WORN ? "Nothing" : none[m->place - MENU_WORN], TEXT_COL, NAME, NAME_TEXT, out);
        return;
    }
    char change[MENU_CHANGE_MAX];
    menu_change(g, rom, item, change);
    draw_words(item_name[item], TEXT_COL, NAME, NAME_TEXT, out);
    draw_words(change, TEXT_COL + ITEM_HELP_WIDTH - length(change), NAME, WHITE_TEXT, out);
    draw_help(item_help[item], HELP, 2, out);
}

static void draw_cells(const MenuCell *cell, int count, bool see_through, uint8_t out[VIEW_H][VIEW_W]) {
    for (int i = 0; i < count; i++) draw_tile(cell[i].tile, RED, cell[i].cell % COLS * 8, cell[i].cell / COLS * 8, see_through, false, false, out);
}

/* An item's name on two lines, broken at the space, and its price. */
static void draw_good(ShopGood good, MenuSpot at, bool chosen, uint8_t out[VIEW_H][VIEW_W]) {
    enum { NAME_COL = 19, PRICE_END = 30 };
    const char *name = item_name[good.item];
    const int font = chosen ? WHITE_TEXT : GOLD_TEXT;
    int first = 0;
    while (name[first] && name[first] != ' ') first++;
    draw_icon(good.item, at, out); /* on the console a blue one is sprites: violet has its palette here */
    draw_text(name, first, NAME_COL, at.y / 8, font, out);
    if (name[first]) draw_words(name + first + 1, NAME_COL, at.y / 8 + 1, font, out);
    draw_number(good.price, PRICE_END, at.y / 8, font, out);
}

static void draw_shop(const Menu *m, const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    enum { LUDDER_COL = 17, MONEY = 2, NAME = 18, HELP = 20, TALK = 24, LINE = 27, WINK_EVERY = 256, WINK = 8 };
    draw_screen(menu_shop_name, menu_shop_block, out);
    const bool wink = m->clock % WINK_EVERY >= WINK_EVERY - WINK;
    if (wink) draw_cells(menu_wink, menu_wink_count, false, out);
    draw_cells(wink ? menu_wink_beard : menu_beard, menu_beard_count, true, out);
    draw_words("LUDDER", LUDDER_COL, MONEY, NAME_TEXT, out);
    draw_number(g->coins, LUDDER_COL + 12, MONEY, WHITE_TEXT, out);
    for (int i = 0; i < SHOP_GOODS; i++) draw_good(shop_offer(g, rom, i), m->look->shop_spot[i], i == m->place, out);
    draw_highlight(m->look->shop_spot[m->place], m->clock, out);

    const int item = menu_item(m, g, rom);
    char change[MENU_CHANGE_MAX];
    menu_change(g, rom, item, change);
    draw_words(item_name[item], TEXT_COL, NAME, NAME_TEXT, out);
    draw_words(change, TEXT_COL + ITEM_HELP_WIDTH - length(change), NAME, WHITE_TEXT, out);
    draw_help(item_help[item], HELP, 2, out);

    Menu quiet = *m; /* for the buttons, while the merchant says what has happened */
    quiet.say = SAY_NOTHING;
    draw_words(m->say != SAY_NOTHING ? menu_line(m, g, rom) : g->inv.bought ? "Safe travels, my prince!" : "Welcome! What will it be?", TEXT_COL, TALK, GOLD_TEXT, out);
    draw_words(menu_line(&quiet, g, rom), TEXT_COL, LINE, NAME_TEXT, out);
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
        draw_number(good.price, at.x / 8 + (good.price < 100 ? 2 : 3), PRICE, WHITE_TEXT, out);
    }
    static const char hint[] = " Press A to trade ";
    draw_words(hint, (COLS - (int)sizeof hint + 1) / 2, HINT, WHITE_TEXT, out);
}

const MenuLook menu_look_ledger = {
    .status_spot = {
        { 144, 64 }, { 176, 64 }, { 208, 64 }, { 144, 96 }, { 176, 96 }, { 208, 96 }, { 144, 128 }, { 176, 128 }, { 208, 128 },
        [MENU_WORN + WORN_HELMET] = { 24, 64 }, [MENU_WORN + WORN_SHIELD] = { 56, 64 }, [MENU_WORN + WORN_ARMOR] = { 88, 64 },
        [MENU_WORN + WORN_SWORD] = { 24, 96 }, [MENU_WORN + WORN_GLOVES] = { 56, 96 }, [MENU_WORN + WORN_SHOT] = { 88, 96 },
    },
    .shop_spot = { { 128, 48 }, { 128, 80 }, { 128, 112 } },
    .draw_status = draw_status, .draw_shop = draw_shop, .draw_shop_room = draw_shop_room,
};
