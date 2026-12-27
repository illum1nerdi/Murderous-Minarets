/* Checks buying, carrying, wearing and dropping, and what differs from the original
 * on purpose.
 *
 * usage: items_check ROM */
#include "game/game.h"
#include "game/world.h"

#include <stdio.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game g;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

static void enter_shop(int room) {
    game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = (uint8_t)room });
}

static void check_buying(void) {
    game_start(&g, &rom);
    check(shop_buy(&g, &rom, 0) == BUY_NO_SHOP, "nothing is sold in the hall");
    for (int room = 0x31; room <= 0x36; room += 5) {
        for (int bells = 0; bells <= BELL_COUNT; bells++) {
            g.bells_burned = (uint8_t)((1 << bells) - 1);
            for (int place = 0; place < SHOP_GOODS; place++) {
                const ShopGood good = shop_good(&rom, room == 0x31 ? 0 : 1, shop_stage(bells), place);
                enter_shop(room);
                inventory_start(&g.inv);
                g.coins = good.price - 1;
                check(shop_buy(&g, &rom, place) == BUY_TOO_DEAR && !carried_count(&g.inv) && g.coins == good.price - 1, "too dear");
                g.coins = good.price;
                check(shop_buy(&g, &rom, place) == BUY_DONE && g.inv.carried[0] == good.item && g.coins == 0, "a sale");
                g.coins = 250;
                check(shop_buy(&g, &rom, place) == BUY_ONE_ONLY && g.coins == 250, "one thing a visit");
                enter_shop(room);
                check(shop_buy(&g, &rom, place) == BUY_DONE && carried_count(&g.inv) == 2, "and another the next time");
            }
        }
    }
    enter_shop(0x31);
    while (item_take(&g, ITEM_RED_DRINK)) continue;
    check(carried_count(&g.inv) == CARRY_MAX, "nine things at most");
    g.coins = 250;
    check(shop_buy(&g, &rom, 0) == BUY_FULL && g.coins == 250, "hands full");
}

static void check_using(void) {
    game_start(&g, &rom);
    check(sword_kind(&g) == 0 && !item_use(&g, &rom, 0), "a new game");
    item_take(&g, ITEM_SHIELD);
    item_take(&g, ITEM_RED_DRINK);
    item_take(&g, ITEM_DRAGON_SLAYER);
    item_drop(&g, 1);
    check(g.inv.carried[0] == ITEM_SHIELD && g.inv.carried[1] == ITEM_DRAGON_SLAYER && carried_count(&g.inv) == 2, "dropping closes the gap");
    check(item_use(&g, &rom, 1) && sword_kind(&g) == 2 && carried_count(&g.inv) == 1, "wearing a sword");
    check(item_use(&g, &rom, 0) && g.inv.worn[WORN_SHIELD] == ITEM_SHIELD && g.inv.defense > 0, "wearing a shield");
    item_take(&g, ITEM_CURSED_SHIELD);
    check(item_use(&g, &rom, 0) && g.inv.defense == 0, "the cursed shield is none");
    item_take(&g, ITEM_EVIL_BELL);
    check(!item_use(&g, &rom, 0) && carried_count(&g.inv) == 1, "the evil bell is not wasted");
    check(!item_use(&g, &rom, -1) && !item_use(&g, &rom, CARRY_MAX), "no such place");
}

static void check_crystal(void) {
    game_start(&g, &rom);
    item_take(&g, ITEM_BLUE_CRYSTAL);
    item_use(&g, &rom, 0);
    memset(g.enemy, 0, sizeof g.enemy);
    for (int i = 0; i < 6; i++) g.enemy[i] = (Enemy){ .built = true, .twin = -1, .body = -1, .type = 0x0B, .hp = 100, .hidden = i == 0, .view_x = 10, .view_y = 10 };
    g.arriving = false;
    enemies_struck(&g, &rom);
    check(g.enemy[1].hp == 100, "the crystal waits for B");
    g.buttons = BTN_B;
    enemies_struck(&g, &rom);
    int struck = 0;
    for (int i = 0; i < 6; i++) struck += g.enemy[i].hp < 100;
    check(struck == 4 && g.enemy[0].hp == 100 && !g.inv.blue_crystal, "the crystal strikes four in sight, once");
}

/* The necklaces and the defense against a hit of 20. */
static int loss(int item) {
    game_start(&g, &rom);
    if (item) {
        item_take(&g, item);
        item_use(&g, &rom, 0);
    }
    memset(g.enemy, 0, sizeof g.enemy);
    g.enemy[0] = (Enemy){ .built = true, .twin = -1, .body = -1, .type = 0x00, .damage = 20, .hp = 1, .view_x = g.x, .view_y = g.y };
    enemies_touch(&g);
    return g.hp_max - g.hp;
}

/* Every cell the scrolls and the crystal may take him to must have room to stand. */
static void check_cells(void) {
    for (int i = 0; i < DUNGEON_COUNT; i++)
        for (int cell = 0; cell < 256; cell++) {
            game_start(&g, &rom);
            game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)i, .x = 0x34, .y = 0x90 });
            g.clock = (uint8_t)cell;
            item_take(&g, ITEM_BLUE_SCROLL);
            item_use(&g, &rom, 0);
            bool open = g.map.cell == cell;
            for (int corner = 0; corner < 4; corner++) open &= g.room.terrain[game_tile_under(&g, corner)] == TERRAIN_FLOOR;
            check(open, "a cell with no room to stand");
        }
}

static void check_red_scroll(void) {
    game_start(&g, &rom);
    game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .cell = 0x35, .x = 0x78, .y = 0x87 });
    int before = 0, after = 0;
    for (int i = 0; i < ENEMY_MAX; i++) before += g.enemy[i].built;
    item_take(&g, ITEM_RED_SCROLL);
    item_use(&g, &rom, 0);
    for (int i = 0; i < 60; i++) game_step(&g, &rom, 0);
    for (int i = 0; i < ENEMY_MAX; i++) after += g.enemy[i].built;
    check(before > 0 && after == 0 && g.hp == g.hp_max, "the red scroll empties the room");
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: items_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    check_buying();
    check_using();
    check_crystal();
    check(loss(ITEM_NONE) == 20 && loss(ITEM_BLUE_NECKLACE) == 0 && loss(ITEM_GREEN_NECKLACE) == 12 && loss(ITEM_AGATE_NECKLACE) == 19, "the necklaces");
    check_cells();
    check_red_scroll();
    printf("%d problems\n", problems);
    return problems > 0;
}
