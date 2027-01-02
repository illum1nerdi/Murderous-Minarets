/* Plays the status screen and the merchants' with buttons, and checks what they do and
 * that every item's texts fit.
 *
 * usage: menu_check ROM [PICTURE_FOLDER | --merchant]
 * Writes pictures as raw NES color numbers. --merchant prints the original merchant's
 * two pictures for tools/art/merchant.py. */
#include "game/changes.h"
#include "game/links.h"
#include "game/menu.h"
#include "game/merchant.h"
#include "game/world.h"
#include "view.h"

#include <stdio.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static Menu m;
static Color view[VIEW_H][VIEW_W];
static const char *folder;
static int problems;
static bool old_floor; /* the next shop is as in the original */

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

static void save(const char *name) {
    render_game(&g, &rom, view);
    render_menu(&m, &g, &rom, view);
    if (!folder) return;
    char path[400];
    snprintf(path, sizeof path, "%s/%s.raw", folder, name);
    FILE *out = fopen(path, "wb");
    if (!out) return;
    write_view(view[0], VIEW_H * VIEW_W, out);
    fclose(out);
}

static void press(uint8_t buttons) {
    menu_step(&m, &g, &rom, buttons);
    menu_step(&m, &g, &rom, 0);
}

static void begin(int room) {
    game_start(&g, &rom);
    change_set(&g, CHANGE_SHOP_FLOOR, !old_floor);
    for (int link = 0; room >= 0 && link < 0x60; link++) { /* the way the original goes there */
        const Warp warp = link_record(&rom, link);
        if (warp.room != room) continue;
        game_enter(&g, &rom, warp);
        break;
    }
    for (int i = 0; i < 3; i++) game_step(&g, &rom, 0);
    m = (Menu){ .look = &menu_look_ledger };
}

static void open_status(void) {
    menu_open_status(&m, &g);
    menu_step(&m, &g, &rom, BTN_START); /* still down from opening it */
    menu_step(&m, &g, &rom, 0);
    check(m.open == MENU_STATUS, "Start opens the status screen, and only once");
}

/* Every place can be reached from every other. */
static void check_moves(MenuKind kind, int count) {
    static const uint8_t ways[4] = { BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT };
    for (int from = 0; from < count; from++) {
        bool seen[MENU_PLACES] = { false };
        seen[from] = true;
        for (int round = 0; round < count; round++)
            for (int at = 0; at < count; at++)
                for (int way = 0; seen[at] && way < 4; way++) {
                    m.open = kind;
                    m.place = (uint8_t)at;
                    press(ways[way]);
                    seen[m.place] = true;
                }
        for (int at = 0; at < count; at++) check(seen[at], "the highlight can't get everywhere");
    }
    m.place = 0;
}

static void check_status(void) {
    static const uint8_t items[] = { ITEM_RED_DRINK, ITEM_ORANGE_DRINK, ITEM_LION_SHIELD, ITEM_DRAGON_SLAYER, ITEM_RED_CRYSTAL, ITEM_EVIL_BELL, ITEM_BLUE_NECKLACE, ITEM_FIRE_MAGIC };
    begin(-1);
    for (size_t i = 0; i < sizeof items; i++) item_take(&g, items[i]);
    g.hp = 30;
    g.coins = 127;
    g.bells_taken = 0x2D;
    g.bells_burned = 0x05;
    open_status();
    check_moves(MENU_STATUS, MENU_PLACES);
    save("status-first");
    press(BTN_A);
    check(g.hp == 80 && m.open && g.inv.carried[0] == ITEM_ORANGE_DRINK, "A drink heals, and the screen stays open");
    press(BTN_RIGHT);
    save("status-shield");
    char change[MENU_CHANGE_MAX];
    menu_change(&g, &rom, ITEM_LION_SHIELD, change);
    const int promised = change[0] ? change[strlen(change) - 1] - '0' : -1;
    press(BTN_A);
    check(g.inv.worn[WORN_SHIELD] == ITEM_LION_SHIELD && g.inv.defense % 10 == promised, "a shield is worn, and does what the screen said");
    press(BTN_A);
    check(g.inv.worn[WORN_SWORD] == ITEM_DRAGON_SLAYER && sword_kind(&g) == 2, "a sword is worn");
    press(BTN_RIGHT);
    press(BTN_B);
    save("status-drop");
    check(g.inv.carried[2] == ITEM_EVIL_BELL, "B asks first");
    press(BTN_A);
    check(g.inv.carried[2] == ITEM_EVIL_BELL && m.open, "A keeps it");
    press(BTN_A);
    check(g.inv.carried[2] == ITEM_EVIL_BELL && m.say == SAY_USELESS, "the Evil Bell does nothing");
    press(BTN_B);
    press(BTN_LEFT);
    press(BTN_RIGHT);
    press(BTN_B);
    check(g.inv.carried[2] == ITEM_EVIL_BELL, "moving away is a no");
    press(BTN_B);
    check(g.inv.carried[2] == ITEM_BLUE_NECKLACE, "B twice drops it");
    press(BTN_A);
    check(!m.open && g.inv.spell[SPELL_BLUE_NECKLACE] == 1, "a spell closes the screen");
    open_status();
    press(BTN_LEFT);
    check(m.place == MENU_WORN + WORN_ARMOR, "left goes to what he wears");
    press(BTN_LEFT);
    press(BTN_LEFT);
    press(BTN_DOWN);
    check(m.place == MENU_WORN + WORN_SWORD, "and on to the sword");
    save("status-sword");
    press(BTN_A);
    press(BTN_B);
    press(BTN_B);
    check(sword_kind(&g) == 2, "what he wears can't be dropped");
    press(BTN_START);
    check(!m.open, "Start closes the screen");
    m.open = MENU_CLOSED;
    g.leaving = LEAVE_FADE;
    menu_open_status(&m, &g);
    check(!m.open, "it does not open on the way out of a room");
}

/* Gear that is no better stays in his hands, and can be dropped. */
static void check_weaker(void) {
    begin(-1);
    g.inv.worn[WORN_SHIELD] = ITEM_KINGS_SHIELD;
    item_take(&g, ITEM_LION_SHIELD);
    item_take(&g, ITEM_SHORT_SWORD);
    open_status();
    check(!strncmp(menu_line(&m, &g, &rom), "Yours is better", 15), "the status screen says that his is better");
    press(BTN_A);
    check(g.inv.worn[WORN_SHIELD] == ITEM_KINGS_SHIELD && g.inv.carried[0] == ITEM_LION_SHIELD, "a weaker shield stays off");
    check(!strncmp(menu_line(&m, &g, &rom), "Yours is better", 15), "and the line still says why");
    save("status-weaker");
    press(BTN_RIGHT);
    check(!strncmp(menu_line(&m, &g, &rom), "Yours is as good", 16), "a second Short Sword is no better");
    save("status-same");
    press(BTN_LEFT);
    press(BTN_B);
    press(BTN_B);
    check(g.inv.carried[0] == ITEM_SHORT_SWORD, "weaker gear can be dropped");
}

/* Both shots: the second goes behind the first, and A changes them over where they are shown. */
static void check_shots(void) {
    for (int first = ITEM_DOUBLE_SHOT; first <= ITEM_PARALLEL_SHOT; first++) {
        begin(-1);
        item_take(&g, first);
        item_take(&g, ITEM_DOUBLE_SHOT + ITEM_PARALLEL_SHOT - first);
        open_status();
        press(BTN_A);
        m.place = MENU_WORN + WORN_SHOT;
        check(!strcmp(menu_line(&m, &g, &rom), "In use"), "one shot can't be switched");
        press(BTN_A);
        check(g.inv.worn[WORN_SHOT] == first, "nor does A do anything");
        save(first == ITEM_DOUBLE_SHOT ? "shots-one-double" : "shots-one-parallel");
        m.place = 0;
        press(BTN_A);
        m.place = MENU_WORN + WORN_SHOT;
        check(g.inv.worn[WORN_SHOT] != first && strstr(menu_line(&m, &g, &rom), "Switch to"), "with both, the screen says he can switch");
        check(strlen(menu_line(&m, &g, &rom)) <= ITEM_HELP_WIDTH, "a line on switching is too long");
        press(BTN_A);
        check(g.inv.worn[WORN_SHOT] == first && m.open, "A switches, and the screen stays open");
        save(first == ITEM_DOUBLE_SHOT ? "shots-double" : "shots-parallel");
        m.place = 0;
        save(first == ITEM_DOUBLE_SHOT ? "shots-double-away" : "shots-parallel-away");
    }
}

static void walk(uint8_t buttons, int steps) {
    while (steps--) game_step(&g, &rom, buttons);
}

/* On foot from the door to the merchant, around him, and out again. */
static void check_room(void) {
    static const int rooms[3] = { 0x31, 0x36, ROOM_MAZE_SHOP };
    for (int i = 0; i < 3; i++) {
        begin(rooms[i]);
        check(merchant_alone(&g) && !merchant_near(&g), "at the door he is too far away to trade");
        menu_open_shop(&m, &g);
        check(!m.open, "A does nothing there");
        save("room-door");
        walk(BTN_DOWN, 32);
        while (!merchant_near(&g) && g.x > 0x20) walk(BTN_LEFT, 1);
        check(g.x - MERCHANT_X == 32, "the hint comes a tile away from him");
        save("room-near");
        walk(BTN_LEFT, 100);
        check(g.x > MERCHANT_X + 8 && merchant_near(&g), "he can't walk through the merchant");
        save("room-beside");
        walk(BTN_DOWN, 40);
        walk(BTN_LEFT, 40);
        check(g.x < MERCHANT_X && merchant_behind(&g), "but he can walk by before him");
        walk(BTN_RIGHT, 16);
        save("room-before");
        walk(BTN_LEFT, 12);
        walk(BTN_UP, 45);
        walk(BTN_RIGHT, 34);
        check(g.x > MERCHANT_X && !merchant_behind(&g), "and behind him");
        save("room-behind");
        walk(BTN_DOWN, 12);
        walk(BTN_RIGHT, 100);
        check(!merchant_near(&g) && g.x > 0x90, "and cross the floor where the goods lay");
        save("room-floor");
        for (int y = 0; y < SCREEN_ROWS; y++)
            for (int x = 0; x < SCREEN_COLS; x++) check(g.room.tile[y][x] != 0xFF, "the cloth is gone");
        walk(BTN_UP, 60);
        while (g.x > 0x70) walk(BTN_LEFT, 1);
        check(!merchant_near(&g), "no hint at the ladder");
        for (int step = 0; step < 400 && g.leaving == LEAVE_NO; step++) game_step(&g, &rom, BTN_UP);
        check(g.leaving != LEAVE_NO, "he can leave");
    }
    old_floor = true;
    begin(0x31);
    check(!merchant_alone(&g) && merchant_near(&g), "the switch brings the goods back");
    save("room-old");
    old_floor = false;
}

static void approach(void) {
    walk(BTN_DOWN, 32);
    while (!merchant_near(&g)) walk(BTN_LEFT, 1);
}

static void check_shop(void) {
    begin(-1);
    menu_open_shop(&m, &g);
    check(!m.open, "no merchant in the hall");
    begin(0x31);
    approach();
    g.coins = 999;
    save("shop-room");
    menu_open_shop(&m, &g);
    check(m.open == MENU_SHOP, "A opens the merchant's screen");
    menu_step(&m, &g, &rom, BTN_A);
    check(!g.inv.bought, "the press that opens it buys nothing");
    menu_step(&m, &g, &rom, 0);
    check_moves(MENU_SHOP, SHOP_GOODS);
    save("shop-first");
    press(BTN_RIGHT);
    save("shop-second");
    const ShopGood good = shop_offer(&g, &rom, 1);
    press(BTN_A);
    save("shop-sold");
    check(g.coins == 999 - good.price && g.inv.carried[0] == good.item && m.say == SAY_SOLD, "he buys the second thing");
    press(BTN_A);
    check(g.coins == 999 - good.price && m.say == SAY_ONE_ONLY, "only one thing a visit");
    press(BTN_B);
    check(!m.open, "B leaves");
    begin(ROOM_MAZE_SHOP);
    approach();
    save("shop-maze-room");
    menu_open_shop(&m, &g);
    check(m.open == MENU_SHOP, "the dungeons' shop opens too");
    menu_step(&m, &g, &rom, 0);
    check_moves(MENU_SHOP, SHOP_MOST);
    save("shop-maze");
    g.coins = 999;
    for (int i = 0; i < SHOP_MOST - 1; i++) press(BTN_RIGHT);
    check(m.place == SHOP_MOST - 1, "right goes along all five");
    save("shop-maze-last");
    const int last = menu_item(&m, &g, &rom);
    press(BTN_A);
    check(g.inv.carried[0] == last && m.say == SAY_SOLD, "he buys the fifth thing");
    press(BTN_B);
    /* With all that lay in the towers missed, the counter is longer than the screen. */
    for (int sixteen = 0; sixteen < 2; sixteen++) {
        enum { MISSED = 9, GOODS = SHOP_GOODS + MISSED };
        begin(0x31);
        approach();
        g.new_art = true, g.sixteen = sixteen;
        g.coins = 999;
        g.bells_taken = (1 << BELL_COUNT) - 1;
        g.hearts_taken = ~(uint64_t)0x1FFFF800000;
        menu_open_shop(&m, &g);
        menu_step(&m, &g, &rom, 0);
        check_moves(MENU_SHOP, GOODS);
        m.first = 0;
        for (int i = 0; i < GOODS; i++) {
            check(m.place == i && m.first <= i && i < m.first + SHOP_MOST && m.first + SHOP_MOST <= GOODS, "the counter moves along with the highlight");
            save(sixteen ? (i == 0 ? "missed-first-16" : i == 6 ? "missed-middle-16" : "missed-last-16") : i == 0 ? "missed-first" : i == 6 ? "missed-middle" : "missed-last");
            press(BTN_RIGHT);
        }
        check(m.place == GOODS - 1, "and ends there");
        const int missed = menu_item(&m, &g, &rom);
        press(BTN_A);
        check(g.inv.carried[0] == missed && m.say == SAY_SOLD && menu_item(&m, &g, &rom) == missed, "he buys what he missed");
        for (int i = 0; i < GOODS; i++) press(BTN_LEFT);
        check(m.place == 0 && m.first == 0, "and back");
    }
    begin(0x31);
    approach();
    g.coins = 999;
    g.inv.worn[WORN_HELMET] = ITEM_HYPER_HELMET;
    menu_open_shop(&m, &g);
    menu_step(&m, &g, &rom, 0);
    for (int i = 0; i < SHOP_GOODS && worn_place(menu_item(&m, &g, &rom)) != WORN_HELMET; i++) press(BTN_RIGHT);
    char change[MENU_CHANGE_MAX];
    menu_change(&g, &rom, menu_item(&m, &g, &rom), change);
    check(!strncmp(menu_line(&m, &g, &rom), "Yours is better", 15) && !change[0], "the merchant's screen says that his is better");
    press(BTN_A);
    check(g.coins == 999 && !g.inv.carried[0] && !strncmp(menu_line(&m, &g, &rom), "Yours is better", 15), "and sells him none");
    save("shop-weaker");
    begin(0x36);
    approach();
    g.coins = 0;
    menu_open_shop(&m, &g);
    menu_step(&m, &g, &rom, 0);
    press(BTN_A);
    check(m.say == SAY_TOO_DEAR && !g.inv.carried[0], "he can't buy without money");
    save("shop-dear");
    while (item_take(&g, ITEM_RED_DRINK)) {}
    press(BTN_A);
    check(m.say == SAY_FULL, "he can't buy with full hands");
}

/* Every text in every place it can be shown, and a held button. */
static void check_texts(void) {
    begin(0x31);
    for (int item = 0; item < ITEM_COUNT; item++) {
        if (!item_name(&rom, item)) continue;
        char change[MENU_CHANGE_MAX];
        menu_change(&g, &rom, item, change);
        check(strlen(item_name(&rom, item)) + 1 + strlen(change) <= ITEM_HELP_WIDTH, item_name(&rom, item));
        const char *help = item_help(&rom, item);
        int lines = 0;
        while (*help) {
            size_t count = strlen(help);
            if (count > ITEM_HELP_WIDTH)
                for (count = ITEM_HELP_WIDTH; count > 1 && help[count] != ' '; count--) {}
            help += count;
            if (*help == ' ') help++;
            lines++;
        }
        check(lines <= ITEM_HELP_LINES, item_name(&rom, item));
    }
    m.open = MENU_SHOP;
    for (int say = 0; say <= SAY_TOO_DEAR; say++) {
        m.say = (uint8_t)say;
        check(strlen(menu_line(&m, &g, &rom)) <= ITEM_HELP_WIDTH, "a line is too long");
    }
    for (int kind = MENU_STATUS; kind <= MENU_SHOP; kind++)
        for (int worn = 0; worn < 2; worn++) {
            m = (Menu){ .look = &menu_look_ledger, .open = (MenuKind)kind };
            const int item = g.inv.carried[0] = (uint8_t)menu_item_at(&(Menu){ .open = MENU_SHOP }, &g, &rom, 1);
            g.inv.worn[worn_place(item)] = (uint8_t)(item + worn);
            m.place = kind == MENU_SHOP;
            check(strlen(menu_line(&m, &g, &rom)) <= ITEM_HELP_WIDTH, "a line on gear is too long");
        }
    m.open = MENU_STATUS;
    m.place = 0;
    for (int i = 0; i < 60; i++) menu_step(&m, &g, &rom, BTN_RIGHT);
    check(m.place == 2, "holding a direction moves on, to the end of the row");
}

/* All the icons, nine at a time, and every shop's goods. */
static void draw_everything(void) {
    begin(0x31);
    for (int sheet = 0; sheet * CARRY_MAX < ITEM_COUNT; sheet++) {
        for (int i = 0; i < CARRY_MAX; i++) {
            const int item = sheet * CARRY_MAX + i;
            g.inv.carried[i] = item < ITEM_COUNT && item_name(&rom, item) ? (uint8_t)item : ITEM_NONE;
        }
        m = (Menu){ .look = &menu_look_ledger, .open = MENU_STATUS, .place = 4 };
        char name[20];
        snprintf(name, sizeof name, "icons-%d", sheet);
        save(name);
    }
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: menu_check ROM [PICTURE_FOLDER | --merchant]\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    if (argc > 2 && strcmp(argv[2], "--merchant") == 0) {
        static const uint8_t frames[4] = { 0x7C, 0x80, 0x7E, 0x82 };
        begin(0x31);
        for (int i = 0; i < 4; i++)
            for (int y = 0; y < 16; y++, puts(""))
                for (int x = 0; x < 16; x++) putchar('0' + sprite_pixel(&g.room, &rom, frames[i], x, y));
        return 0;
    }
    folder = argc > 2 ? argv[2] : NULL;
    check_status();
    check_weaker();
    check_shots();
    check_room();
    check_shop();
    check_texts();
    draw_everything();
    printf("%d problems\n", problems);
    return problems > 0;
}
