/* The look "Royal ledger" for the status screen and "Shop counter" for the merchants'. */
#include "art.h"
#include "buttons.h"
#include "item_art.h"
#include "menu.h"
#include "menu_art.h"
#include "menu_draw.h"
#include "merchant.h"
#include "rich_art.h"
#include "rich_page.h"
#include "world.h"

#include <string.h>

static void draw_icon(const Game *g, const Rom *rom, int item, MenuSpot at, Color out[VIEW_H][VIEW_W]) {
    const ItemPicture *picture = item_picture(rom, item);
    for (int y = 0; y < ITEM_ART; y++)
        for (int x = 0; x < ITEM_ART; x++) out[at.y + y][at.x + x] = (*picture)[y][x] == ART_CLEAR ? 0x0F : (*picture)[y][x];
    if (art_rich(g)) rich_draw(rich_thing((*picture)[0], ITEM_ART, ITEM_ART, ITEM_ART, RICH_THING), 0, at.x, at.y, out);
}

/* The shot he has put away sits in a box of its own behind the slot, like a drop shadow: dark, and
 * lower to the right. What shows beside the slot is the right part of its picture. */
static void draw_behind(const Rom *rom, int item, MenuSpot at, Color out[VIEW_H][VIEW_W]) {
    enum { EDGE = 3, SIZE = ITEM_ART + EDGE * 2, RIGHT = 9, DOWN = 4, FRAME = 0x07, SHADE = 0x10, BLACK = 0x0F };
    const ItemPicture *picture = item_picture(rom, item);
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            if (x + RIGHT < SIZE && y + DOWN < SIZE) continue; /* the slot covers it */
            const bool side = x == 0 || x == SIZE - 1, level = y == 0 || y == SIZE - 1;
            if (side && level) continue;
            const int px = x - EDGE, py = y - EDGE;
            const uint8_t c = px >= 0 && px < ITEM_ART && py >= 0 && py < ITEM_ART ? (*picture)[py][px] : ART_CLEAR;
            out[at.y - EDGE + DOWN + y][at.x - EDGE + RIGHT + x] = side || level ? FRAME : c == ART_CLEAR || c == BLACK ? BLACK : c < SHADE ? c : (uint8_t)(c - SHADE);
        }
}

/* Four corners around the item, which move in and out. */
static void draw_highlight(MenuSpot at, unsigned clock, Color out[VIEW_H][VIEW_W]) {
    const int apart = clock >> 4 & 1 ? 4 : 5;
    for (int i = 0; i < 4; i++) {
        const bool right = i & 1, low = i & 2;
        menu_draw_tile(menu_bracket, GOLD, right ? at.x + 8 + apart : at.x - apart, low ? at.y + 8 + apart : at.y - apart, true, right, low, out);
    }
}

/* The original's shape, in new colors with the new graphics: two layers of sprites. Not below the line bottom. */
static void draw_merchant(const Game *g, const Rom *rom, unsigned clock, int x, int y, int bottom, Color out[VIEW_H][VIEW_W]) {
    static const uint8_t frames[2][2] = { { 0x7C, 0x80 }, { 0x7E, 0x82 } };
    const int picture = clock >> 5 & 1;
    uint8_t dots[32][16];
    for (int row = 0; row < 32; row++)
        for (int col = 0; col < 16; col++) {
            const int number = frames[picture][row / 16], old = sprite_pixel(&g->room, rom, number, col, row % 16);
            if (!g->new_art) {
                if (old && y + row < bottom) out[y + row][x + col] = (uint8_t)sprite_color(&g->room, rom, number, col, row % 16);
                continue;
            }
            const int c = (old + merchant_change[picture][row][col] - '0') % MERCHANT_COLORS;
            dots[row][col] = (uint8_t)c;
            if (c && y + row < bottom) out[y + row][x + col] = merchant_color[c];
        }
    if (!art_rich(g)) return;
    const RichPicture *rich = rich_merchant(dots[0]);
    if (y + 32 <= bottom) rich_shadow(x + 8, y + 30, out);
    for (int row = 0; row < 32 && y + row < bottom; row++)
        for (int col = 0; col < 16; col++) if (rich->dot[row][col]) out[y + row][x + col] = rich->dot[row][col];
}

/* Any health at all lights at least one pixel. */
static void draw_gauge(const Game *g, int col, int row, Color out[VIEW_H][VIEW_W]) {
    enum { TILES = 11, PIXELS = 82, END = 5 /* pixels in the tile at either end */ };
    int lit = g->hp_max ? (g->hp * PIXELS + g->hp_max - 1) / g->hp_max : 0;
    for (int i = 0; i < TILES; i++) {
        const int part = i == 0 ? 0 : i == TILES - 1 ? 2 : 1;
        const int room = part == 1 ? 8 : END, here = lit < room ? lit : room;
        menu_draw_tile(menu_gauge[part][here], RED, (col + i) * 8, row * 8, false, false, false, out);
        lit -= here;
    }
}

/* First tower first: still up there, carried, or burned. Two bells take three tiles. */
static void draw_bells(const Game *g, int col, int row, Color out[VIEW_H][VIEW_W]) {
    for (int i = 0; i < BELL_COUNT; i++) {
        const uint16_t *bell = menu_bell[g->bells_burned >> i & 1 ? 2 : g->bells_taken >> i & 1 ? 1 : 0];
        const int first = i & 1, count = i & 1 ? 2 : 1;
        for (int part = first; part < first + count; part++)
            menu_draw_tile(bell[part], RED, (col + i / 2 * 3 + part) * 8, row * 8, false, false, false, out);
    }
}

static void draw_status(const Menu *m, const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    enum { LEFT = 2, RIGHT = 18, TOP = 4, GAUGE = 6, HEAD = 9, ATTACK = 18, DEFENSE = 20, NUMBERS = 13, NAME = 23, HELP = 25, LINE = 28 };
    menu_draw_screen(menu_ledger_name, menu_ledger_block, out);
    menu_draw_words("HP", LEFT, TOP, GOLD_TEXT, out);
    menu_draw_number(g->hp, LEFT + 6, TOP, out);
    menu_draw_words("/", LEFT + 6, TOP, WHITE_TEXT, out);
    menu_draw_number(g->hp_max, LEFT + 10, TOP, out);
    draw_gauge(g, LEFT, GAUGE, out);
    menu_draw_words("LUDDER", RIGHT, TOP, GOLD_TEXT, out);
    menu_draw_number(g->coins, RIGHT + 10, TOP, out);
    draw_bells(g, RIGHT, GAUGE, out);
    menu_draw_words("EQUIPPED", 4, HEAD, GOLD_TEXT, out);
    menu_draw_words("ITEMS", 21, HEAD, GOLD_TEXT, out);
    menu_draw_words("ATTACK", 3, ATTACK, GOLD_TEXT, out);
    menu_draw_number(sword_strength(rom, sword_kind(g)), NUMBERS, ATTACK, out);
    menu_draw_words("DEFENSE", 3, DEFENSE, GOLD_TEXT, out);
    menu_draw_number(defense_now(g), NUMBERS, DEFENSE, out);

    for (int i = 0; i < MENU_PLACES; i++) {
        const int item = menu_item_at(m, g, rom, i);
        if (i == MENU_WORN + WORN_SHOT && shot_behind(g)) draw_behind(rom, shot_behind(g), m->look->status_spot[i], out);
        if (item) draw_icon(g, rom, item, m->look->status_spot[i], out);
    }
    if (m->away) { /* the highlight is on the row of buttons above */
        menu_draw_words("Inventory", TEXT_COL, NAME, GOLD_TEXT, out);
        menu_draw_help("Down goes to what he wears and carries.", HELP, out);
        return;
    }
    draw_highlight(m->look->status_spot[m->place], m->clock, out);

    const int item = menu_item(m, g, rom);
    menu_draw_words(menu_line(m, g, rom), TEXT_COL, LINE, GOLD_TEXT, out);
    if (!item) {
        static const char *const none[WORN_COUNT] = { "No Helmet", "No Shield", "No Armor", "No Sword", "One Sword at a Time", "Bare Hands" };
        menu_draw_words(m->place < MENU_WORN ? "Nothing" : none[m->place - MENU_WORN], TEXT_COL, NAME, GOLD_TEXT, out);
        return;
    }
    char change[MENU_CHANGE_MAX];
    menu_change(g, rom, item, change);
    menu_draw_words(item_name(rom, item), TEXT_COL, NAME, GOLD_TEXT, out);
    menu_draw_words(change, TEXT_COL + ITEM_HELP_WIDTH - menu_text_length(change), NAME, WHITE_TEXT, out);
    menu_draw_help(item_help(rom, item), HELP, out);
}

/* The four torches don't flicker together. */
static void draw_flames(unsigned clock, Color out[VIEW_H][VIEW_W]) {
    static const uint8_t torch_x[4] = { 24, 64, 176, 216 }, offset[4] = { 0, 5, 11, 3 };
    enum { TORCH_Y = 56 };
    for (int i = 0; i < 4; i++)
        for (int part = 0; part < 4; part++)
            menu_draw_tile(menu_flame[(clock + offset[i]) >> 3 & 1][part], RED, torch_x[i] + part % 2 * 8, TORCH_Y + part / 2 * 8, false, false, false, out);
}

static void draw_rich_counter(const Menu *m, const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    enum { PURSE_RIGHT = 72, PURSE_BOTTOM = 32, SLOT_EDGE = 12, FLAMES = 4, FLAME_Y = 56 };
    static const uint8_t flame_x[FLAMES] = { 24, 64, 176, 216 }, offset[FLAMES] = { 0, 5, 11, 3 };
    static Color purse[PURSE_BOTTOM][PURSE_RIGHT];
    uint8_t slots[SHOP_MOST];
    for (int y = 0; y < PURSE_BOTTOM; y++) memcpy(purse[y], out[y], sizeof purse[y]);
    const int count = shop_goods(g, rom) > SHOP_GOODS ? SHOP_MOST : SHOP_GOODS;
    for (int i = 0; i < count; i++) slots[i] = (uint8_t)(menu_shop_spots(m, g, rom)[i].x - SLOT_EDGE);
    rich_counter(slots, count, out);
    for (int y = 0; y < PURSE_BOTTOM; y++) memcpy(out[y] + 8, purse[y] + 8, sizeof purse[y] - 8 * sizeof(Color));
    for (int i = 0; i < FLAMES; i++) {
        uint8_t dots[16][16];
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                const uint8_t *tile = menu_tile[menu_flame[(m->clock + offset[i]) >> 3 & 1][y / 8 * 2 + x / 8]];
                dots[y][x] = (uint8_t)((tile[y % 8] >> (7 - x % 8) & 1) | (tile[y % 8 + 8] >> (7 - x % 8) & 1) << 1);
            }
        rich_flame(dots, flame_x[i], FLAME_Y, out);
    }
}

static void draw_shop(const Menu *m, const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    enum { SELLER_X = 120, SELLER_Y = 97, COUNTER = 128, MORE = 17, PRICE = 20, NAME = 23, HELP = 25, LINE = 28 };
    const MenuSpot *spot = menu_shop_spots(m, g, rom);
    const int shown = menu_shop_shown(g, rom);
    if (shown > SHOP_GOODS) menu_draw_screen(menu_long_counter_name, menu_long_counter_block, out);
    else menu_draw_screen(menu_counter_name, menu_counter_block, out);
    if (art_rich(g)) draw_rich_counter(m, g, rom, out);
    else draw_flames(m->clock, out);
    draw_merchant(g, rom, m->clock, SELLER_X, SELLER_Y, COUNTER, out);
    menu_draw_words("LUDDER", 2, 1, GOLD_TEXT, out);
    menu_draw_number(g->coins, 6, 2, out);
    for (int i = 0; i < shown; i++) {
        const MenuSpot at = spot[i];
        const ShopGood good = shop_offer(g, rom, m->first + i);
        draw_icon(g, rom, good.item, at, out); /* on the console some are sprites, for want of palettes */
        menu_draw_number(good.price, at.x / 8 + (good.price < 100 ? 2 : 3), PRICE, out);
    }
    if (m->first) menu_draw_words("<", 0, MORE, WHITE_TEXT, out);
    if (m->first + shown < shop_goods(g, rom)) menu_draw_words(">", COLS - 1, MORE, WHITE_TEXT, out);
    draw_highlight(spot[m->place - m->first], m->clock, out);

    const int item = menu_item(m, g, rom);
    char change[MENU_CHANGE_MAX];
    menu_change(g, rom, item, change);
    menu_draw_words(item_name(rom, item), TEXT_COL, NAME, GOLD_TEXT, out);
    menu_draw_words(change, TEXT_COL + ITEM_HELP_WIDTH - menu_text_length(change), NAME, WHITE_TEXT, out);
    menu_draw_help(item_help(rom, item), HELP, out);
    menu_draw_words(menu_line(m, g, rom), TEXT_COL, LINE, GOLD_TEXT, out);
    if (art_rich(g)) rich_page(out[0], VIEW_W, VIEW_H, VIEW_W, RICH_WEAVE);
}

/* The original's goods lie on a black cloth beside him. It has no room for ours. */
static void draw_cloth(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    enum { GOODS_X = 80, GOODS_Y = 0x92, APART = 32, PRICE = 21 };
    for (int i = 0; i < SHOP_GOODS; i++) {
        const ShopGood good = shop_offer(g, rom, i);
        const MenuSpot at = { (uint8_t)(GOODS_X + i * APART), GOODS_Y };
        draw_icon(g, rom, good.item, at, out);
        menu_draw_number(good.price, at.x / 8 + (good.price < 100 ? 2 : 3), PRICE, out);
    }
}

static void draw_shop_room(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    enum { HINT = 6 };
    if (g->fade || g->arriving) return;
    const bool alone = merchant_alone(g);
    draw_merchant(g, rom, g->clock, alone ? MERCHANT_X : MERCHANT_OLD_X, MERCHANT_Y, VIEW_H, out);
    if (!alone) draw_cloth(g, rom, out);
    if (merchant_behind(g)) render_prince(g, rom, out);
    if (!merchant_near(g)) return;
    static const char hint[] = " Press " SIGN_OK " to trade ";
    const int col = (COLS - (int)sizeof hint + 1) / 2;
    menu_draw_words(hint, col, HINT, WHITE_TEXT, out);
    if (art_rich(g)) rich_page(&out[HINT * 8][col * 8], ((int)sizeof hint - 1) * 8, 8, VIEW_W, RICH_DARK);
}

const MenuLook menu_look_ledger = {
    .status_spot = {
        { 144, 88 }, { 176, 88 }, { 208, 88 }, { 144, 120 }, { 176, 120 }, { 208, 120 }, { 144, 152 }, { 176, 152 }, { 208, 152 },
        [MENU_WORN + WORN_HELMET] = { 24, 88 }, [MENU_WORN + WORN_SHIELD] = { 56, 88 }, [MENU_WORN + WORN_ARMOR] = { 88, 88 },
        [MENU_WORN + WORN_SWORD] = { 24, 120 }, [MENU_WORN + WORN_GLOVES] = { 56, 120 }, [MENU_WORN + WORN_SHOT] = { 88, 120 },
    },
    .shop_spot = { { 56, 136 }, { 120, 136 }, { 184, 136 } },
    .long_shop_spot = { { 24, 136 }, { 72, 136 }, { 120, 136 }, { 168, 136 }, { 216, 136 } },
    .draw_status = draw_status, .draw_shop = draw_shop, .draw_shop_room = draw_shop_room,
};
