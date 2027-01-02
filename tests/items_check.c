/* Checks buying, carrying, wearing and dropping, and what differs from the original
 * on purpose.
 *
 * usage: items_check ROM */
#include "game/chests.h"
#include "game/game.h"
#include "game/item_art.h"
#include "game/render.h"
#include "game/status.h"
#include "game/treasures.h"
#include "game/world.h"
#include "view.h"

#include <stdio.h>
#include <stdlib.h>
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
    change_set(&g, CHANGE_ARMOR_TIER, false);
    change_set(&g, CHANGE_LATE_GEAR, false); /* the original's goods */
    check(shop_buy(&g, &rom, 0) == BUY_NO_SHOP, "nothing is sold in the hall");
    for (int room = 0x31; room <= 0x36; room += 5) {
        for (int bells = 0; bells <= BELL_COUNT; bells++) {
            g.bells_taken = (uint8_t)((1 << bells) - 1);
            for (int place = 0; place < SHOP_GOODS; place++) {
                const ShopGood good = shop_good(&rom, room == 0x31 ? 0 : 1, shop_stage(bells), place);
                const uint16_t price = (uint16_t)item_price(good.item);
                enter_shop(room);
                inventory_start(&g.inv);
                g.coins = price - 1;
                check(shop_buy(&g, &rom, place) == BUY_TOO_DEAR && !carried_count(&g.inv) && g.coins == price - 1, "too dear");
                g.coins = price;
                check(shop_buy(&g, &rom, place) == BUY_DONE && g.inv.carried[0] == good.item && g.coins == 0, "a sale");
                g.coins = 999;
                check(shop_buy(&g, &rom, place) == BUY_ONE_ONLY && g.coins == 999, "one thing a visit");
                enter_shop(room);
                check(shop_buy(&g, &rom, place) == BUY_DONE && carried_count(&g.inv) == 2, "and another the next time");
            }
        }
    }
    enter_shop(0x31);
    while (item_take(&g, ITEM_RED_DRINK)) continue;
    check(carried_count(&g.inv) == CARRY_MAX, "nine things at most");
    g.coins = 999;
    check(shop_buy(&g, &rom, 0) == BUY_FULL && g.coins == 999, "hands full");
    change_set(&g, CHANGE_ARMOR_TIER, true);
    change_set(&g, CHANGE_LATE_GEAR, true);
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
    change_set(&g, CHANGE_CURSE, false);
    item_take(&g, ITEM_CURSED_SHIELD);
    change_set(&g, CHANGE_BETTER_GEAR, false);
    check(item_use(&g, &rom, 0) && g.inv.defense == 0, "the cursed shield is none");
    change_set(&g, CHANGE_BETTER_GEAR, true);
    change_set(&g, CHANGE_CURSE, true);
    item_take(&g, ITEM_EVIL_BELL);
    check(!item_use(&g, &rom, 0) && carried_count(&g.inv) == 1, "the evil bell is not wasted");
    check(!item_use(&g, &rom, -1) && !item_use(&g, &rom, CARRY_MAX), "no such place");
}

/* It is never worn: his own shield does nothing for 99 seconds, and is as before after that. */
static void check_curse(void) {
    static Color before[VIEW_H][VIEW_W], during[VIEW_H][VIEW_W], after[VIEW_H][VIEW_W];
    static Game copy;
    for (int shield = ITEM_NONE; shield <= ITEM_KINGS_SHIELD; shield = shield ? shield + 1 : ITEM_SHIELD)
        for (int old = 0; old < 2; old++) {
            game_start(&g, &rom);
            game_step(&g, &rom, 0);
            g.inv.worn[WORN_HELMET] = ITEM_IRON_HELMET;
            g.inv.worn[WORN_ARMOR] = ITEM_PLATE_ARMOR;
            g.inv.worn[WORN_SHIELD] = (uint8_t)shield;
            defense_settle(&g, &rom);
            const int whole = defense_now(&g), bare = item_defense(&rom, ITEM_IRON_HELMET, ITEM_NONE, ITEM_PLATE_ARMOR);
            check(shield ? whole > bare : whole == bare, "what a shield is good for");
            render_status(&g, before);
            if (old) g.inv.carried[0] = ITEM_CURSED_SHIELD; /* from a save made when it could be carried */
            else memset(g.inv.carried, ITEM_RED_DRINK, sizeof g.inv.carried);
            check(old ? item_use(&g, &rom, 0) && !g.inv.carried[0] : item_take(&g, ITEM_CURSED_SHIELD), "it curses him, with full hands too");
            check(is_cursed(&g) && g.inv.worn[WORN_SHIELD] == shield && defense_now(&g) == bare && spell_seconds(&g, SPELL_CURSE) == 99, "his own stays on, and is no defense");
            render_status(&g, during);
            check(memcmp(before, during, sizeof before) != 0, "the status bar shows it");
            if (shield == ITEM_LION_SHIELD) {
                copy = g;
                item_take(&g, ITEM_KINGS_SHIELD);
                memset(g.inv.carried, 0, sizeof g.inv.carried);
                g.inv.carried[0] = ITEM_KINGS_SHIELD;
                check(item_use(&g, &rom, 0) && defense_now(&g) == bare, "a better one doesn't help");
                g = copy;
                change_set(&g, CHANGE_CURSE, false);
                check(defense_now(&g) == whole && !spell_left(&g, SPELL_CURSE), "no curse with the switch off");
                change_set(&g, CHANGE_CURSE, true);
            }
            int steps = 0;
            bool never = true;
            for (; is_cursed(&g) && steps < 9999; steps++) {
                memset(g.enemy, 0, sizeof g.enemy);
                game_step(&g, &rom, BTN_B);
                never &= !g.shield || !is_cursed(&g);
            }
            check(never, "he can't raise it");
            check(steps > 98 * 60 && steps <= 99 * 60, "for 99 seconds");
            check(defense_now(&g) == whole, "then it is as good as before");
            game_step(&g, &rom, BTN_B);
            check(!g.shield == !shield, "and goes up again");
            render_status(&g, after);
            check(memcmp(before, after, sizeof before) == 0, "and the bells are back");
        }
}

/* Every piece over every other of its place: only a better one goes on, and none is lost. */
static void check_gear(void) {
    static const uint8_t gear[][5] = {
        { ITEM_CHAIN_HELMET, ITEM_IRON_HELMET, ITEM_HYPER_HELMET },
        { ITEM_CURSED_SHIELD, ITEM_SHIELD, ITEM_LION_SHIELD, ITEM_KINGS_SHIELD },
        { ITEM_LEATHER_ARMOR, ITEM_PLATE_ARMOR, ITEM_HYPER_ARMOR },
        { ITEM_SHORT_SWORD, ITEM_NORMAL_SWORD, ITEM_DRAGON_SLAYER, ITEM_SPLENDOR },
        { ITEM_GLOVES, ITEM_NORMAL_GLOVES, ITEM_GAUNTLETS },
    };
    for (size_t row = 0; row < sizeof gear / sizeof *gear; row++)
        for (int old = 0; gear[row][old]; old++)
            for (int new = 0; gear[row][new]; new++)
                for (int on = 0; on < 2; on++) {
                    const int place = worn_place(gear[row][old]), item = gear[row][new];
                    game_start(&g, &rom);
                    change_set(&g, CHANGE_BETTER_GEAR, on);
                    change_set(&g, CHANGE_CURSE, false);
                    g.inv.worn[place] = gear[row][old];
                    item_take(&g, item);
                    const bool goes = !on || new > old;
                    check(item_use(&g, &rom, 0) == goes, "only better gear goes on");
                    check(g.inv.worn[place] == (goes ? item : gear[row][old]) && g.inv.carried[0] == (goes ? ITEM_NONE : item), "what he wears and carries then");
                }
    change_set(&g, CHANGE_BETTER_GEAR, true);
    game_start(&g, &rom);
    item_take(&g, ITEM_CURSED_SHIELD);
    check(item_use(&g, &rom, 0), "the cursed shield goes on a bare arm");
    change_set(&g, CHANGE_CURSE, true);
    change_set(&g, CHANGE_BOTH_SHOTS, false);
    for (int i = 0; i < 4; i++) {
        const int shot = i & 1 ? ITEM_PARALLEL_SHOT : ITEM_DOUBLE_SHOT;
        item_take(&g, shot);
        check(item_use(&g, &rom, 0) && g.inv.worn[WORN_SHOT] == shot && !shot_behind(&g) && !shot_switch(&g), "the original's shots replace each other");
    }
    change_set(&g, CHANGE_BOTH_SHOTS, true);
    for (int first = ITEM_DOUBLE_SHOT; first <= ITEM_PARALLEL_SHOT; first++) {
        const int second = ITEM_DOUBLE_SHOT + ITEM_PARALLEL_SHOT - first;
        game_start(&g, &rom);
        item_take(&g, first);
        check(item_use(&g, &rom, 0) && !shot_behind(&g) && !shot_switch(&g), "nothing to switch to with one shot");
        item_take(&g, second);
        check(item_use(&g, &rom, 0) && g.inv.worn[WORN_SHOT] == second && shot_behind(&g) == first, "he keeps the first shot behind the second");
        check(shot_switch(&g) && g.inv.worn[WORN_SHOT] == first && shot_behind(&g) == second, "and switches back to it");
        for (int again = ITEM_DOUBLE_SHOT; again <= ITEM_PARALLEL_SHOT; again++) {
            item_take(&g, again);
            check(!item_use(&g, &rom, 0) && g.inv.carried[0] == again, "another of the same is not used up");
            item_drop(&g, 0);
        }
        g.leaving = LEAVE_DEAD;
        g.hp = 0;
        for (int i = 0; i < 3000 && !(g.hp && g.leaving == LEAVE_NO); i++) game_step(&g, &rom, BTN_START);
        check(g.hp && g.inv.worn[WORN_SHOT] == first && shot_behind(&g) == second, "dying takes neither");
    }
    /* A merchant's: he sells no gear that is no use, and takes no Ludder for it. */
    enter_shop(0x31);
    int place = 0;
    while (place < SHOP_GOODS && worn_place(shop_offer(&g, &rom, place).item) != WORN_HELMET) place++;
    check(place < SHOP_GOODS, "room 31 sells a helmet");
    g.coins = 999;
    g.inv.worn[WORN_HELMET] = ITEM_HYPER_HELMET;
    check(shop_buy(&g, &rom, place) == BUY_NO_BETTER && g.coins == 999 && !g.inv.bought && !carried_count(&g.inv), "no weaker gear is sold");
    g.inv.worn[WORN_HELMET] = ITEM_NONE;
    check(shop_buy(&g, &rom, place) == BUY_DONE, "but better gear is");
}

/* The dungeons' merchants: two things more, which no shop sells twice and which fit the others. */
static void check_extras(void) {
    game_start(&g, &rom);
    change_set(&g, CHANGE_ARMOR_TIER, false);
    change_set(&g, CHANGE_LATE_GEAR, false);
    bool sold[ITEM_COUNT] = { false }, met[SHOP_COUNT] = { false };
    int dearest = 0;
    for (int item = 0; item < ITEM_COUNT; item++) check(item_price(item) <= 999, "a price he can pay");
    for (int i = 0; i < SHOP_COUNT * SHOP_STAGES * SHOP_GOODS; i++) sold[shop_good(&rom, i / 9, i / 3 % 3, i % 3).item] = true;
    for (int item = 1; item < ITEM_COUNT; item++) {
        bool lies = false; /* what he missed in a tower is sold too */
        for (int room = 0x17; room <= 0x24; room++) lies |= treasure_in(&rom, room).item == item;
        check((sold[item] || lies) == (item_price(item) > 0), "a price for all that is sold, and for nothing else");
        check(sold[item] == shop_ever_sells(&rom, item), "what shops have on their lists");
        check(!lies || sold[item] || item_price(item) >= 600, "a high price for what he missed");
    }
    for (int cell = 0; cell < MAZE_CELLS; cell++) {
        game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .cell = (uint8_t)cell });
        enter_shop(ROOM_MAZE_SHOP); /* the cell decides which */
        const int shop = shop_here(&g);
        if (met[shop]) continue;
        met[shop] = true;
        for (int bells = 0; bells <= BELL_COUNT; bells++) {
            g.bells_taken = (uint8_t)((1 << bells) - 1);
            const int stage = shop_stage(bells);
            change_set(&g, CHANGE_MORE_GOODS, false);
            check(shop_goods(&g, &rom) == SHOP_GOODS && shop_check(&g, &rom, SHOP_GOODS) == BUY_NO_SHOP, "three things with the switch off");
            change_set(&g, CHANGE_MORE_GOODS, true);
            check(shop_goods(&g, &rom) == SHOP_MOST && shop_check(&g, &rom, SHOP_MOST) == BUY_NO_SHOP, "five things in a dungeon");
            for (int place = 0; place < SHOP_MOST; place++) {
                const ShopGood good = shop_offer(&g, &rom, place);
                if (place < SHOP_GOODS) {
                    const ShopGood old = shop_good(&rom, shop, stage, place);
                    check(good.item == old.item, "the original's goods are the same");
                    change_set(&g, CHANGE_ONE_PRICE, false);
                    check(shop_offer(&g, &rom, place).price == old.price * 2, "at twice the original's prices with the switch off");
                    change_set(&g, CHANGE_PRICES, false);
                    check(shop_offer(&g, &rom, place).price == old.price, "or the original's");
                    change_set(&g, CHANGE_ONE_PRICE, true);
                    check(shop_offer(&g, &rom, place).price == item_price(good.item) / 2, "or half of ours");
                    change_set(&g, CHANGE_PRICES, true);
                    check(good.price == item_price(good.item), "one price in every shop, whatever the bells");
                    continue;
                }
                for (int other = 0; other < place; other++) check(shop_offer(&g, &rom, other).item != good.item, "no shop sells a thing twice");
                check(good.price == item_price(good.item), "for the two things more as well");
                const int tier = gear_tier(good.item);
                check(sold[good.item] && (!tier || tier == (stage ? 2 : 1)), "a thing that merchants sell by then");
                if (good.price > dearest) dearest = good.price;
                inventory_start(&g.inv);
                g.coins = good.price - 1;
                check(shop_buy(&g, &rom, place) == BUY_TOO_DEAR && !g.inv.carried[0], "too dear");
                g.coins = good.price;
                check(shop_buy(&g, &rom, place) == BUY_DONE && g.inv.carried[0] == good.item && !g.coins, "a sale of one more thing");
                check(shop_buy(&g, &rom, 0) == BUY_ONE_ONLY, "still one thing a visit");
            }
        }
    }
    for (int shop = 0; shop < SHOP_COUNT; shop++) check(met[shop], "every shop is in a dungeon");
    check(dearest > 0 && dearest <= 999, "prices he can pay");
    g.bells_taken = 0;
    enter_shop(0x31);
    check(shop_goods(&g, &rom) == SHOP_GOODS, "three things at the castle's merchants");
    change_set(&g, CHANGE_ARMOR_TIER, true);
    change_set(&g, CHANGE_LATE_GEAR, true);
}

/* The gear on sale goes by the dungeon, and the armor also by what he wears: every mix of nothing and the
 * three tiers, in every shop he can walk to, with any number of bells and with lategear on and off. */
static void check_gear_on_sale(void) {
    static const uint8_t first[5] = { ITEM_CHAIN_HELMET, ITEM_SHIELD, ITEM_LEATHER_ARMOR, ITEM_SHORT_SWORD, ITEM_GLOVES };
    static const int part[3] = { WORN_HELMET, WORN_SHIELD, WORN_ARMOR };
    game_start(&g, &rom);
    for (int run = 0; run < 2 * (BELL_COUNT + 1); run++) {
        const int bells = run / 2;
        const bool late = run % 2;
        bool low[5] = { false }, high[5] = { false }; /* sold in the first tier, and in the second */
        change_set(&g, CHANGE_LATE_GEAR, late);
        for (int at = -2; at < DUNGEON_COUNT * MAZE_CELLS; at++) { /* the castle's two, then the dungeons' */
            const int dungeon = at < 0 ? -1 : at / MAZE_CELLS, cell = at < 0 ? 0 : at % MAZE_CELLS;
            if (at >= 0) {
                game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)dungeon, .cell = (uint8_t)cell });
                if (g.map.cell != cell || !(g.map.maze_reach[cell / 8] >> cell % 8 & 1) || maze_cell(g.map.maze, (uint8_t)cell).ring != RING_SHOP) continue;
            }
            g.bells_taken = (uint8_t)((1 << bells) - 1);
            enter_shop(at < 0 ? (at == -2 ? 0x31 : 0x36) : ROOM_MAZE_SHOP);
            const int shop = shop_here(&g), stage = shop_stage(bells);
            const bool second = !late || dungeon >= 4;
            check(shop_sells_second(&g) == second, "the second tier only from Dungeon 5 on");
            for (int mix = 0; mix < 64; mix++) {
                bool all = true;
                inventory_start(&g.inv);
                for (int i = 0; i < 3; i++) {
                    const int tier = mix >> i * 2 & 3;
                    g.inv.worn[part[i]] = (uint8_t)(tier ? first[i] + tier - 1 : ITEM_NONE);
                    all = all && tier;
                    if (!tier) g.inv.carried[i] = first[i]; /* to own it is not enough */
                }
                check(armor_on_sale(&g) == (all ? 2 : 1), "the next tier once he wears one of each");
                for (int place = 0; place < shop_goods(&g, &rom); place++) {
                    const ShopGood good = shop_offer(&g, &rom, place);
                    const int old = (place < SHOP_GOODS ? shop_good(&rom, shop, stage, place) : shop_extra(shop, stage, place - SHOP_GOODS)).item;
                    int kind = 0;
                    while (kind < 5 && (old < first[kind] || old > first[kind] + 1)) kind++;
                    int want = old;
                    if (kind < 3) want = first[kind] + (all && second);
                    else if (kind < 5 && late) want = second ? first[kind] + 1 : old == ITEM_NORMAL_SWORD ? ITEM_ORANGE_DRINK : first[kind];
                    check(good.item == want, "the gear of this dungeon, and nothing else changes");
                    check(good.price == item_price(good.item), "at its own price");
                    if (kind < 5 && good.item == first[kind]) low[kind] = true;
                    if (kind < 5 && good.item == first[kind] + 1) high[kind] = true;
                    for (int other = 0; other < place; other++) check(shop_offer(&g, &rom, other).item != good.item, "and still nothing twice");
                }
            }
        }
        for (int kind = 0; kind < 5 && late; kind++) {
            check(high[kind], "all of the second tier is within reach, whatever the bells");
            check(low[kind] || kind == 3, "and all of the first but the sword he has");
        }
    }
    /* The worn cursed Shield of an older save is no shield. */
    for (int i = 0; i < 3; i++) g.inv.worn[part[i]] = first[i];
    g.inv.worn[WORN_SHIELD] = ITEM_CURSED_SHIELD;
    check(armor_on_sale(&g) == 1, "a cursed Shield doesn't count");
    /* With the original's prices, a piece the original doesn't have there still has a fair one. */
    change_set(&g, CHANGE_ONE_PRICE, false);
    g.bells_taken = 0x7F;
    enter_shop(0x31);
    inventory_start(&g.inv);
    for (int place = 0; place < SHOP_GOODS; place++) {
        const ShopGood good = shop_offer(&g, &rom, place);
        if (good.item == ITEM_CHAIN_HELMET) check(good.price == item_price(ITEM_CHAIN_HELMET), "the helmet's own price");
    }
    change_set(&g, CHANGE_ONE_PRICE, true);
    g.bells_taken = 0;
}

static void check_crystal(void) {
    game_start(&g, &rom);
    item_take(&g, ITEM_BLUE_CRYSTAL);
    memset(g.enemy, 0, sizeof g.enemy);
    check(!item_use(&g, &rom, 0) && g.inv.carried[0] == ITEM_BLUE_CRYSTAL, "the crystal is not wasted on an empty room");
    for (int i = 0; i < 6; i++) g.enemy[i] = (Enemy){ .built = true, .twin = -1, .body = -1, .type = 0x0B, .hp = 100, .hidden = i == 0, .view_x = 10, .view_y = 10 };
    check(item_use(&g, &rom, 0) && !carried_count(&g.inv), "using the crystal");
    g.arriving = false;
    g.buttons = 0;
    enemies_struck(&g, &rom);
    int struck = 0;
    for (int i = 0; i < 6; i++) struck += g.enemy[i].hp < 100;
    check(struck == 4 && g.enemy[0].hp == 100 && !g.inv.blue_crystal, "the crystal strikes four in sight, once");
}

/* Every item has a picture, with at most three colors and black in each of its tiles. */
static void check_pictures(void) {
    for (int item = ITEM_NONE + 1; item < ITEM_COUNT; item++) {
        const ItemPicture *p = item_picture(&rom, item);
        int dots = 0;
        for (int tile = 0; tile < 4; tile++) {
            uint64_t colors = 0;
            int count = 0;
            for (int i = 0; i < 64; i++) {
                const uint8_t c = (*p)[tile / 2 * 8 + i / 8][tile % 2 * 8 + i % 8];
                if (c != ART_CLEAR && c != 0x0F) colors |= (uint64_t)1 << c, dots++;
            }
            for (; colors; colors &= colors - 1) count++;
            check(count <= 3, "three colors to a tile");
        }
        check(!item_name(&rom, item) || dots > 20, "a picture for every item");
    }
}

/* The Red Necklace: a deadly hit, then a second one, then a fall. */
static void strike_dead(void) {
    memset(g.enemy, 0, sizeof g.enemy);
    g.enemy[0] = (Enemy){ .built = true, .twin = -1, .body = -1, .type = 0x00, .damage = 250, .hp = 1, .view_x = g.x, .view_y = g.y };
    g.hurt = 0;
}

static void check_death_save(void) {
    game_start(&g, &rom);
    game_step(&g, &rom, 0);
    g.hp_max = 180;
    g.hp = 90;
    g.coins = 301;
    item_take(&g, ITEM_RED_DRINK);
    item_take(&g, ITEM_RED_NECKLACE);
    check(!item_use(&g, &rom, 1) && carried_count(&g.inv) == 2, "the red necklace is not used by hand");
    strike_dead();
    game_step(&g, &rom, 0);
    check(g.hp == 90 && g.leaving == LEAVE_NO && carried_count(&g.inv) == 1 && g.found_item == ITEM_RED_NECKLACE, "the red necklace saves him, and breaks");
    check(g.coins == 301, "being saved costs no Ludder");
    while (g.found_clock) game_step(&g, &rom, 0);
    int safe = 0;
    while (g.leaving == LEAVE_NO && safe < 1000) {
        strike_dead();
        game_step(&g, &rom, 0);
        safe++;
    }
    check(safe > 170 && safe < 210 && g.leaving == LEAVE_DEAD && g.hp == 0, "safe for 3 seconds, then no second time");
    for (int i = 0; i < 400 && g.hp == 0; i++) game_step(&g, &rom, 0);
    check(g.hp == 100 && g.room.id == ROOM_START && g.coins == 151, "dying sends him to the start with half his Ludder");

    change_set(&g, CHANGE_FALL, false); /* fall_check tries ours */
    for (int with = 0; with < 2; with++) {
        game_start(&g, &rom);
        game_enter(&g, &rom, (Warp){ .mode = MODE_TALL, .room = 0x1C });
        game_step(&g, &rom, 0);
        const int x = g.x, y = g.y;
        if (with) item_take(&g, ITEM_RED_NECKLACE);
        g.x += 20;
        g.leaving = LEAVE_PLUNGE;
        for (int i = 0; i < 300 && g.leaving == LEAVE_PLUNGE; i++) game_step(&g, &rom, 0);
        if (with) check(g.leaving == LEAVE_NO && g.room.id == 0x1C && g.x == x && g.y == y && g.hp == 50 && !carried_count(&g.inv), "saved from a fall, back where he came in");
        else check(g.leaving == LEAVE_DEAD, "the original's fall is deadly without it");
    }
    change_set(&g, CHANGE_FALL, true);
    change_set(&g, CHANGE_DEATH_SAVE, false);
    item_take(&g, ITEM_RED_NECKLACE);
    check(!necklace_saves(&g) && g.inv.carried[0] == ITEM_RED_NECKLACE, "no saving with the switch off");
    change_set(&g, CHANGE_DEATH_SAVE, true);
}

/* The Red Necklace beside the health bar: there while it can save him, and at any health. */
static void check_necklace_shown(void) {
    static Color without[VIEW_H][VIEW_W], with[VIEW_H][VIEW_W];
    game_start(&g, &rom);
    game_step(&g, &rom, 0);
    render_status(&g, without);
    item_take(&g, ITEM_RED_NECKLACE);
    render_status(&g, with);
    check(memcmp(without, with, sizeof with) != 0, "the necklace beside his health");
    int lit = 0;
    for (g.hp = 0; g.hp <= g.hp_max; g.hp++) {
        int red = 0;
        render_status(&g, with);
        for (int x = 0; x < 95; x++) red += with[STATUS_TOP + 21][x] == 0x16;
        check(red >= lit && red <= 74 && (red > 0) == (g.hp > 0) && (red == 74) == (g.hp * 74 > g.hp_max * 73), "the shorter gauge");
        lit = red;
    }
    g.hp = g.hp_max;
    change_set(&g, CHANGE_DEATH_SAVE, false);
    render_status(&g, with);
    check(memcmp(without, with, sizeof with) == 0, "no necklace shown with the switch off");
    change_set(&g, CHANGE_DEATH_SAVE, true);
    item_drop(&g, 0);
    render_status(&g, with);
    check(memcmp(without, with, sizeof with) == 0, "no necklace shown once it is gone");
}

static int mace_steps(uint8_t clock) {
    int steps = 0;
    game_start(&g, &rom);
    game_step(&g, &rom, 0);
    g.clock = clock;
    item_take(&g, ITEM_MAGIC_MACE);
    item_use(&g, &rom, 0);
    for (; g.inv.spell[SPELL_MACE] && steps < 2000; steps++) {
        memset(g.enemy, 0, sizeof g.enemy);
        game_step(&g, &rom, 0);
    }
    return steps;
}

static Enemy target(int dx) {
    return (Enemy){ .built = true, .twin = -1, .body = -1, .type = 0x00, .hp = 250, .view_x = (int16_t)(g.x + dx), .view_y = g.y };
}

/* The Magic Mace: swords fly beside it, both strike, and with its switch off it is the
 * original's again, which takes the sword's place for 16 seconds. */
static void check_mace(void) {
    static Color view[VIEW_H][VIEW_W], other[VIEW_H][VIEW_W];
    for (int shot = 0; shot < 3; shot++)
        for (int on = 0; on < 2; on++) {
            game_start(&g, &rom);
            change_set(&g, CHANGE_MACE, on);
            for (int i = 0; i < 20; i++) memset(g.enemy, 0, sizeof g.enemy), game_step(&g, &rom, BTN_RIGHT);
            g.inv.worn[WORN_SHOT] = (uint8_t)(shot == 0 ? 0 : shot == 1 ? ITEM_DOUBLE_SHOT : ITEM_PARALLEL_SHOT);
            g.inv.worn[WORN_SHIELD] = ITEM_SHIELD;
            item_take(&g, ITEM_MAGIC_MACE);
            item_use(&g, &rom, 0);
            game_step(&g, &rom, 0);
            check(on ? g.mace.active && !g.sword.active : !g.mace.active && g.sword.active, "where the mace is");
            g.effect = SOUND_NONE;
            game_step(&g, &rom, BTN_A);
            /* The original's Double Shot still throws its second sword, which is gone in the next step. */
            const bool blinks = !on && shot == 1;
            check(g.effect == (on || blinks ? SOUND_THROW : SOUND_NONE), "a throw is heard");
            game_step(&g, &rom, 0);
            game_step(&g, &rom, BTN_A);
            check(g.second.active == ((on && shot) || blinks), "the second sword");
            if (!on) continue;
            const int x = g.sword.x;
            for (int i = 0; i < 10; i++) {
                memset(g.enemy, 0, sizeof g.enemy);
                game_step(&g, &rom, 0);
                const int dx = g.mace.x - g.x, dy = g.mace.y - (g.y - 8);
                check(g.mace.active && dx * dx + dy * dy < 40 * 40, "the mace stays by him");
            }
            check(g.sword.active && g.sword.x > x, "while the sword flies on");
            if (shot == 1) g.second.y += 20; /* a first throw may send both at once, one behind the other */
            for (int art = 0; art < 2; art++) {
                g.new_art = art;
                render_game(&g, &rom, view);
                Sword *const each[] = { &g.sword, &g.second, &g.mace };
                for (int i = 0; i < 3; i++) {
                    const Sword was = *each[i];
                    each[i]->active = false;
                    render_game(&g, &rom, other);
                    check((memcmp(view, other, sizeof view) != 0) == was.active, "each is drawn");
                    *each[i] = was;
                }
            }
            game_step(&g, &rom, BTN_B);
            check(!g.shield, "no shield meanwhile");
            /* One enemy in the sword's way, and one in the mace's. */
            memset(g.enemy, 0, sizeof g.enemy);
            g.enemy[1] = target(0), g.enemy[1].view_x = g.sword.x, g.enemy[1].view_y = g.sword.y;
            g.enemy[2] = target(0), g.enemy[2].view_x = g.mace.x, g.enemy[2].view_y = g.mace.y;
            enemies_struck(&g, &rom);
            check(g.enemy[1].hp < 250 && !g.sword.active, "the sword strikes");
            check(g.enemy[2].hp < 250, "and so does the mace");
            memset(g.enemy, 0, sizeof g.enemy);
            game_step(&g, &rom, 0);
            check(g.mace.active, "which whirls on");
            /* Flipped on the way, neither gets stuck. */
            change_set(&g, CHANGE_MACE, false);
            game_step(&g, &rom, 0);
            check(!g.mace.active && g.sword.active && !g.second.active, "switched off, it takes the sword's place");
            change_set(&g, CHANGE_MACE, true);
            g.inv.spell[SPELL_MACE] = 0;
            for (int i = 0; i < 300; i++) memset(g.enemy, 0, sizeof g.enemy), game_step(&g, &rom, 0);
            check(!g.mace.active && !g.sword.active && !g.second.active, "all gone in the end");
        }
    int least = 2000, most = 0;
    for (int clock = 0; clock < 256; clock++) {
        const int steps = mace_steps((uint8_t)clock);
        if (steps < least) least = steps;
        if (steps > most) most = steps;
    }
    printf("the mace lasts %d to %d steps\n", least, most);
    check(least >= 1180 && most <= 1212, "the mace lasts 20 seconds");
    change_set(&g, CHANGE_MACE, false);
    const int old = mace_steps(0);
    check(old > 945 && old <= 960, "or 16 with the switch off");
    change_set(&g, CHANGE_MACE, true);
}

/* The countdown against the clock: it says how many seconds are left, and the bells are back
 * in the status bar once the spell is gone. */
static void check_timers(void) {
    static const struct { uint8_t item, spell, seconds; } timed[] = {
        { ITEM_GREEN_CRYSTAL, SPELL_FREEZE, 9 }, { ITEM_BLUE_NECKLACE, SPELL_BLUE_NECKLACE, 13 }, { ITEM_MAGIC_MACE, SPELL_MACE, 20 },
        { ITEM_GREEN_NECKLACE, SPELL_GREEN_NECKLACE, 9 }, { ITEM_FIGURE, SPELL_FIGURE, 16 },
    };
    enum { TIMED = sizeof timed / sizeof *timed };
    static Color bells[VIEW_H][VIEW_W], bar[TIMED][VIEW_H][VIEW_W], last[VIEW_H][VIEW_W];
    for (int i = 0; i < TIMED; i++) {
        game_start(&g, &rom);
        game_step(&g, &rom, 0);
        render_status(&g, bells);
        item_take(&g, timed[i].item);
        item_use(&g, &rom, 0);
        check(spell_seconds(&g, timed[i].spell) == timed[i].seconds, "a spell's seconds");
        render_status(&g, bar[i]);
        check(memcmp(bells, bar[i], sizeof bells) != 0, "the status bar shows a spell");
        for (int k = 0; k < i; k++) check(memcmp(bar[i], bar[k], sizeof bells) != 0, "each spell looks its own way");
        int steps = 0;
        bool right = true;
        for (; g.inv.spell[timed[i].spell] && steps < 2000; steps++) {
            const int shown = spell_seconds(&g, timed[i].spell);
            memset(g.enemy, 0, sizeof g.enemy);
            game_step(&g, &rom, 0);
            right &= spell_seconds(&g, timed[i].spell) == shown || spell_seconds(&g, timed[i].spell) == shown - 1;
        }
        check(right && steps > (timed[i].seconds - 1) * 60 && steps <= timed[i].seconds * 60, "the countdown keeps time");
        render_status(&g, last);
        check(memcmp(bells, last, sizeof bells) == 0, "the bells are back after a spell");
    }
    /* Of all five the three that end first are shown, so the other two change nothing. */
    for (int i = 0; i < SPELL_COUNT; i++) g.inv.spell[i] = (uint8_t)(40 + i);
    render_status(&g, last);
    g.inv.spell[SPELL_MACE] = g.inv.spell[SPELL_FIGURE] = 0;
    render_status(&g, bar[0]);
    check(memcmp(last, bar[0], sizeof last) == 0, "three spells at most");
}

/* Beside his health: the Agate Necklace he has used and the Red one he carries, on their own and
 * together, each taking a tile off the gauge, which is still full when he is. */
static void check_necklaces_shown(void) {
    enum { FIRST = 16, TILE = 8, TILES = 11, TOP = STATUS_TOP + 16, LIT = STATUS_TOP + 22, RED = 0x16 };
    static Color seen[4][VIEW_H][VIEW_W], off[VIEW_H][VIEW_W];
    for (int have = 0; have < 4; have++) {
        game_start(&g, &rom);
        if (have & 1) {
            item_take(&g, ITEM_AGATE_NECKLACE);
            render_status(&g, off);
            check(memcmp(off, seen[0], sizeof off) == 0, "not before he uses it");
            check(item_use(&g, &rom, 0), "the Agate Necklace");
        }
        if (have & 2) item_take(&g, ITEM_RED_NECKLACE);
        for (int hp = g.hp_max; hp; hp = hp > 1 ? hp / 2 : 0) {
            g.hp = (uint16_t)hp;
            render_status(&g, off);
            const int tiles = TILES - (have & 1) - (have >> 1), whole = (tiles - 2) * TILE + 10;
            int lit = 0;
            for (int x = FIRST; x < FIRST + tiles * TILE; x++) lit += off[LIT][x] == RED;
            check(lit == (hp * whole + g.hp_max - 1) / g.hp_max, "the gauge shows his part of the most");
            if (hp == g.hp_max) memcpy(seen[have], off, sizeof off);
        }
        for (int other = 0; other < have; other++) check(memcmp(seen[have], seen[other], sizeof off) != 0, "each pair looks its own way");
    }
    const int last = FIRST + (TILES - 1) * TILE;
    for (int y = TOP; y < TOP + 12; y++) {
        check(memcmp(&seen[3][y][last], &seen[2][y][last], TILE * sizeof(Color)) == 0, "the Red one stays in its place");
        check(memcmp(&seen[3][y][last - TILE], &seen[1][y][last], TILE * sizeof(Color)) == 0, "and the Agate one is left of it");
    }
    change_set(&g, CHANGE_AGATE_ICON, false);
    render_status(&g, off);
    g.hp = g.hp_max;
    render_status(&g, off);
    check(memcmp(off, seen[2], sizeof off) == 0, "only the Red one with the switch off");
    change_set(&g, CHANGE_AGATE_ICON, true);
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

/* Every cell the original's scroll and the crystal may take him to must have room to stand. */
static void check_cells(void) {
    for (int i = 0; i < DUNGEON_COUNT; i++)
        for (int cell = 0; cell < 256; cell++) {
            game_start(&g, &rom);
            change_set(&g, cell & 1 ? CHANGE_CHEST_SCROLL : CHANGE_CHESTS, false);
            game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)i, .x = 0x34, .y = 0x90 });
            g.clock = (uint8_t)cell;
            item_take(&g, ITEM_BLUE_SCROLL);
            item_use(&g, &rom, 0);
            uint8_t there = (uint8_t)cell;
            while (!maze_has(g.map.maze, there)) there++;
            bool open = g.map.cell == there;
            for (int corner = 0; corner < 4; corner++) open &= g.room.terrain[game_tile_under(&g, corner)] == TERRAIN_FLOOR;
            check(open, "a cell with no room to stand");
            change_set(&g, CHANGE_CHEST_SCROLL, true);
            change_set(&g, CHANGE_CHESTS, true);
        }
}

static int chests_left(void) {
    int count = 0;
    for (int cell = 0; cell < MAZE_CELLS; cell++) count += map_chest(&g.map, cell);
    return count;
}

static bool read_scroll(void) {
    item_take(&g, ITEM_BLUE_SCROLL);
    const bool used = item_use(&g, &rom, 0);
    if (!used) item_drop(&g, 0);
    return used;
}

/* The scroll takes him to every chest of a dungeon, where he only has to strike, and then out. */
static void check_chest_scroll(void) {
    int first_cells = 0, hit_at_once = 0, all = 0;
    for (int d = 0; d < DUNGEON_COUNT; d++) {
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, d, true);
        const Warp in = { .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)d, .cell = dungeon.start, .x = 0x78, .y = 0xA0 };
        bool seen[MAZE_CELLS] = { false };
        for (int i = 0; i < 200; i++) {
            game_start(&g, &rom);
            game_enter(&g, &rom, in);
            for (int k = 0; k < i % 7; k++) game_step(&g, &rom, 0);
            if (i & 1) g.room.id = ROOM_MAZE_SHOP; /* it works there too */
            check(read_scroll() && chest_here(&g) && !carried_count(&g.inv), "the scroll finds a chest");
            first_cells += !seen[g.map.cell];
            seen[g.map.cell] = true;
        }
        game_start(&g, &rom);
        game_enter(&g, &rom, in);
        for (int left = chests_left(), before = -1; left > 0; left--) {
            all++;
            check(read_scroll() && chest_here(&g) && g.map.cell != before, "on to the next chest");
            before = g.map.cell;
            bool open = true;
            for (int corner = 0; corner < 4; corner++) open &= g.room.terrain[game_tile_under(&g, corner)] == TERRAIN_FLOOR;
            check(open, "room to stand at a chest");
            for (int i = 0; i < 10; i++) game_step(&g, &rom, 0);
            hit_at_once += g.hp < g.hp_max;
            if (left > 1) {
                check(read_scroll() && chest_here(&g) && g.map.cell != before, "from an unbroken chest to another");
                before = g.map.cell;
            } else {
                check(!read_scroll() && g.map.cell == before && g.leaving == LEAVE_NO, "the scroll is not wasted at the last chest");
            }
            const ChestPlace at = chest_place(&g, g.map.cell);
            const uint8_t to_chest = at.x + 24 < g.x ? BTN_LEFT : at.x > g.x + 16 ? BTN_RIGHT : at.y > g.y ? BTN_DOWN : BTN_UP;
            enemies_clear(&g);
            for (int i = 0; i < 100 && chest_here(&g); i++) {
                g.hp = g.hp_max;
                game_step(&g, &rom, to_chest | (i & 8 ? BTN_A : 0));
            }
            check(!chest_here(&g) && chests_left() == left - 1, "a blow from there breaks the chest");
        }
        check(read_scroll() && g.leaving != LEAVE_NO, "the scroll takes him out when no chest is left");
        for (int i = 0; i < 300 && g.room.id == ROOM_MAZE; i++) game_step(&g, &rom, 0);
        static Game out;
        out = g;
        game_enter(&out, &rom, dungeon.out);
        check(g.room.id == dungeon.out.room && g.room.id != ROOM_MAZE && g.x == out.x && g.y == out.y && g.screen == out.screen, "to where the way out leads");
    }
    printf("the Blue Scroll: %d chests, %d different ones in 2000 tries, hit within 10 steps at %d\n", all, first_cells, hit_at_once);
    game_start(&g, &rom);
    check(read_scroll() && g.room.id == ROOM_START && g.leaving == LEAVE_NO, "the scroll is wasted outside a dungeon");
}

/* The Red Crystal takes him to the way out, wherever the dungeon has it. */
static void check_red_crystal(void) {
    for (int i = 0; i < DUNGEON_COUNT * 2; i++) {
        game_start(&g, &rom);
        change_set(&g, CHANGE_NEW_DUNGEONS, i % 2);
        Dungeon dungeon;
        dungeon_load(&dungeon, &rom, i / 2, i % 2);
        game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)(i / 2), .cell = dungeon.start, .x = 0x78, .y = 0xA0 });
        item_take(&g, ITEM_RED_CRYSTAL);
        check(item_use(&g, &rom, 0) && maze_cell(g.map.maze, g.map.cell).ring == RING_OUT, "the Red Crystal takes him to the way out");
    }
    change_set(&g, CHANGE_NEW_DUNGEONS, true);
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

/* What he left in towers that are shut is at the castle's merchants, until he has it. */
static void check_missed(void) {
    static const struct { uint8_t tower, room, item; uint16_t price; } all[] = {
        { 0, 0x19, ITEM_FULL_CUP, 900 }, { 1, 0x17, ITEM_DOUBLE_SHOT, 750 }, { 1, 0x21, ITEM_DRAGON_SLAYER, 950 }, { 2, 0x1E, ITEM_KINGS_SHIELD, 700 },
        { 3, 0x18, ITEM_PARALLEL_SHOT, 850 }, { 4, 0x1A, ITEM_HYPER_HELMET, 600 }, { 5, 0x1B, ITEM_HYPER_ARMOR, 800 }, { 5, 0x20, ITEM_BLUE_NECKLACE, 600 }, { 6, 0x24, ITEM_GAUNTLETS, 650 },
    };
    enum { ALL = sizeof all / sizeof *all };
    const uint64_t boss_hearts = (uint64_t)0x7F << 0x0F;
    for (int shut = 0; shut < 1 << BELL_COUNT; shut++)
        for (int castle = 0; castle < 2; castle++) {
            game_start(&g, &rom);
            g.bells_taken = (uint8_t)shut;
            g.hearts_taken |= boss_hearts;
            enter_shop(castle ? 0x31 : 0x36);
            int place = SHOP_GOODS;
            for (int i = 0; i < ALL; i++) {
                if (!(shut >> all[i].tower & 1)) continue;
                const ShopGood good = shop_offer(&g, &rom, place++);
                check(good.item == all[i].item && good.price == all[i].price, "what he missed, at its price");
            }
            check(shop_goods(&g, &rom) == place, "and nothing of the towers that are open");
            check(shop_check(&g, &rom, place) == BUY_NO_SHOP, "nothing after the last");
        }
    const uint8_t every = (1 << BELL_COUNT) - 1;
    /* A tower stays open until the heart its boss left is taken. */
    game_start(&g, &rom);
    g.bells_taken = every;
    enter_shop(0x31);
    check(shop_goods(&g, &rom) == (change_on(&g, CHANGE_BOSS_HEARTS) ? SHOP_GOODS : SHOP_GOODS + ALL), "nothing while the towers are still open");
    g.hearts_taken |= boss_hearts;
    /* Each can be bought once, stays until he leaves, and is gone from its room as well. */
    for (int i = 0; i < ALL; i++) {
        enter_shop(i & 1 ? 0x31 : 0x36);
        const int goods = shop_goods(&g, &rom);
        int place = SHOP_GOODS;
        while (place < goods && shop_offer(&g, &rom, place).item != all[i].item) place++;
        check(place < goods, "it waits for him");
        g.coins = all[i].price - 1;
        check(shop_buy(&g, &rom, place) == BUY_TOO_DEAR && !(g.hearts_taken >> all[i].room & 1), "too dear");
        g.coins = all[i].price;
        memset(g.inv.carried, ITEM_RED_DRINK, sizeof g.inv.carried);
        check(shop_buy(&g, &rom, place) == BUY_FULL && g.coins == all[i].price, "not with full hands");
        memset(g.inv.carried, 0, sizeof g.inv.carried);
        check(shop_buy(&g, &rom, place) == BUY_DONE && g.inv.carried[0] == all[i].item && !g.coins, "he buys it");
        check(shop_goods(&g, &rom) == goods && shop_offer(&g, &rom, place).item == all[i].item, "the counter stays as it is while he is there");
        check(g.hearts_taken >> all[i].room & 1, "as good as taken where it lay");
        memset(g.inv.carried, 0, sizeof g.inv.carried);
        enter_shop(0x31);
        check(shop_goods(&g, &rom) == goods - 1, "sold once");
    }
    /* What is no use to him isn't there. */
    g.hearts_taken = boss_hearts;
    g.inv.worn[WORN_HELMET] = ITEM_HYPER_HELMET;
    g.inv.worn[WORN_SWORD] = ITEM_SPLENDOR;
    g.inv.carried[0] = ITEM_HYPER_ARMOR;
    check(shop_goods(&g, &rom) == SHOP_GOODS + ALL - 3, "not what he wears or carries, nor weaker");
    change_set(&g, CHANGE_PRICES, false);
    check(shop_offer(&g, &rom, SHOP_GOODS).price == 450, "half with the switch prices off");
    change_set(&g, CHANGE_PRICES, true);
    change_set(&g, CHANGE_MISSED, false);
    check(shop_goods(&g, &rom) == SHOP_GOODS, "nothing with the switch off");
    change_set(&g, CHANGE_MISSED, true);
    for (int cell = 0; cell < MAZE_CELLS; cell++) {
        game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .cell = (uint8_t)cell });
        enter_shop(ROOM_MAZE_SHOP);
        check(shop_goods(&g, &rom) == SHOP_MOST, "the dungeons' merchants have none");
    }
}

/* Goes to every treasure in play, takes it, and comes back. */
static void check_treasures(void) {
    int count = 0;
    for (int room = 0; room < 0x3E; room++) {
        if (room == ROOM_MAZE) continue;
        const Warp in = { .mode = (uint8_t)world_mode(room), .room = (uint8_t)room };
        game_start(&g, &rom);
        game_enter(&g, &rom, in);
        const Treasure t = treasure_here(&g, &rom);
        if (!t.item) continue;
        count++;
        enemies_clear(&g); /* leaves the treasure */
        Enemy *e = &g.enemy[HEART_SLOT];
        bool seen = false;
        for (int screen = 0; screen < world_screens(room) && !seen; screen++)
            for (int scroll = 0; scroll < 240 && !seen; scroll += 8) {
                g.screen = (uint8_t)screen;
                g.scroll = (uint8_t)scroll;
                enemies_settle(&g, &rom);
                seen = !e->hidden && e->view_y > 48 && e->view_y < 200;
            }
        check(seen, "a treasure is never in the picture");
        g.x = e->view_x;
        g.y = e->view_y;
        while (item_take(&g, ITEM_RED_DRINK)) {}
        enemies_touch(&g);
        check(g.hands_full && e->built, "a treasure stays when his hands are full");
        item_drop(&g, 0);
        enemies_touch(&g);
        check(!g.hands_full && !e->built && g.found_item == t.item && g.inv.carried[CARRY_MAX - 1] == t.item, "he takes a treasure");
        check(g.found == FOUND_TREASURE && g.jingle == SOUND_START, "with the tune");
        if (getenv("PICTURES")) {
            static Color view[VIEW_H][VIEW_W];
            char path[300];
            for (int i = 0; i < 2; i++) {
                if (i) game_enter(&g, &rom, in), g.found_item = 0, g.hearts_taken = 0;
                if (i) treasure_place(&g, &rom, t), enemies_settle(&g, &rom), g.x = 0x20, g.y = 0x80;
                render_game(&g, &rom, view);
                snprintf(path, sizeof path, "%s/treasure%02X-%d.raw", getenv("PICTURES"), (unsigned)room, i);
                FILE *out = fopen(path, "wb");
                if (out) write_view(view[0], VIEW_H * VIEW_W, out), fclose(out);
            }
            continue;
        }
        game_enter(&g, &rom, in);
        check(e->type != KIND_TREASURE || !e->built, "a treasure can be taken once");
    }
    check(count == 13, "13 treasures");
    /* The same works in a dungeon, though none has any so far; its enemies leave the slot free, which the last cell has its heart in. */
    for (int cell = 0; cell < 256; cell++) {
        game_start(&g, &rom);
        game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .cell = (uint8_t)cell, .x = 0x78, .y = 0x87 });
        check(g.enemy[HEART_SLOT].built == (g.map.cell == maze_out(g.map.maze)), "the slot for a treasure is free in a dungeon");
    }
    const Treasure t = { .item = ITEM_RED_DRINK, .x = g.x, .y = g.y };
    treasure_place(&g, &rom, t);
    enemies_settle(&g, &rom);
    enemies_touch(&g);
    check(g.inv.carried[0] == ITEM_RED_DRINK, "he takes a treasure in a dungeon");
    treasure_place(&g, &rom, t);
    check(!g.enemy[HEART_SLOT].built, "a dungeon's treasure can be taken once");
}

/* The status bar shows the sword he has put on. */
static void check_bar(void) {
    static Color bar[4][VIEW_H][VIEW_W];
    for (int i = 0; i < 4; i++) {
        game_start(&g, &rom);
        item_take(&g, ITEM_SHORT_SWORD + i);
        item_use(&g, &rom, 0);
        render_status(&g, bar[i]);
        for (int k = 0; k < i; k++) check(memcmp(bar[i], bar[k], sizeof bar[i]) != 0, "each sword looks its own way in the status bar");
    }
}

/* A hidden heart or a treasure: all waits for as long as the tune plays, then the room's music is back. */
static void put_treasure(void) {
    memset(g.enemy, 0, sizeof g.enemy);
    g.enemy[HEART_SLOT] = (Enemy){ .built = true, .twin = -1, .body = -1, .type = KIND_TREASURE, .view_x = g.x, .view_y = g.y, .timer = ITEM_SPLENDOR };
}

static void put_heart(void) {
    memset(g.enemy, 0, sizeof g.enemy);
    g.enemy[HEART_SLOT] = (Enemy){ .built = true, .twin = -1, .body = -1, .type = KIND_HEART, .view_x = g.x, .view_y = g.y };
}

static void heart_sound(Sound *s) {
    sound_music(s, &rom, g.jingle);
    sound_music(s, &rom, g.music);
    sound_effect(s, &rom, g.effect);
    g.jingle = g.music = g.effect = SOUND_NONE;
    sound_step(s, &rom);
}

/* Which rooms have their hidden heart, by his most health: all until taken, or as in the original. */
static void check_heart_rooms(void) {
    static const uint8_t rooms[] = { 0x02, 0x03, 0x04, 0x06, 0x07, 0x08, 0x0B, 0x0C, 0x0D, 0x28, 0x2A, 0x2B, 0x2D };
    static const struct { uint16_t most; int once, original; } want[] = { { 100, 13, 13 }, { 199, 13, 13 }, { 200, 13, 9 }, { 256, 13, 4 }, { 299, 13, 4 } };
    game_start(&g, &rom);
    change_set(&g, CHANGE_MOVED_HEARTS, false); /* see hearts_check for where they are now */
    for (int once = 0; once < 2; once++) {
        change_set(&g, CHANGE_HEARTS_ONCE, once);
        for (size_t i = 0; i < sizeof want / sizeof want[0]; i++)
            for (int taken = 0; taken < 2; taken++) {
                int count = 0;
                g.hp_max = want[i].most;
                g.hearts_taken = taken ? ~(uint64_t)0 : 0;
                for (size_t r = 0; r < sizeof rooms; r++) {
                    game_enter(&g, &rom, (Warp){ .mode = (uint8_t)world_mode(rooms[r]), .room = rooms[r] });
                    count += g.enemy[HEART_SLOT].type == KIND_HEART && g.enemy[HEART_SLOT].built;
                }
                check(count == (taken ? 0 : once ? want[i].once : want[i].original), "which hidden hearts are there");
            }
    }
    change_set(&g, CHANGE_MOVED_HEARTS, true);
}

static void check_heart(void) {
    static Sound s;
    for (int way = 0; way < 8; way++) {
        const bool arranged = way & 1, flows = way & 2, treasure = way & 4;
        sound_init(&s);
        s.clean = true, s.arranged = arranged, s.flows = flows;
        game_start(&g, &rom);
        change_set(&g, CHANGE_NEW_MUSIC, arranged);
        change_set(&g, CHANGE_MUSIC, flows);
        game_enter(&g, &rom, (Warp){ .mode = MODE_TALL, .room = 0x01, .spawn = 0x01 });
        g.jingle = SOUND_NONE;
        const int music = g.music;
        for (int i = 0; i < 50; i++) memset(g.enemy, 0, sizeof g.enemy), game_step(&g, &rom, 0), heart_sound(&s);
        if (treasure) put_treasure();
        else put_heart();
        g.enemy[0] = (Enemy){ .built = true, .twin = -1, .body = -1, .type = 0x00, .hp = 1, .x = 0x40, .y = 0x40 };
        game_step(&g, &rom, 0);
        check(!g.effect && (treasure ? g.found == FOUND_TREASURE && g.found_item == ITEM_SPLENDOR && g.hp_max == 100 : g.found == FOUND_HEART && g.hp_max == 110), "it is announced");
        heart_sound(&s);
        check(s.music.id == SOUND_START, "with the tune of a new game");
        const Enemy enemy = g.enemy[0];
        const int x = g.x, y = g.y;
        int held = 0;
        bool whole = true, still = true;
        while (g.found_clock && held < 1000) {
            whole &= s.music.id == SOUND_START && s.music.playing;
            game_step(&g, &rom, BTN_LEFT | BTN_B);
            heart_sound(&s);
            still &= g.x == x && g.y == y && !g.sword.active && !memcmp(&enemy, &g.enemy[0], sizeof enemy);
            held++;
        }
        check(still, "all waits for it");
        check(whole && held > 100 && held < 200, "until it has been played to its end");
        for (int i = 0; i < 3; i++) game_step(&g, &rom, 0), heart_sound(&s);
        check(!g.found && !g.found_item && s.music.id == music && s.music.playing, "and the room's music is back");
        game_step(&g, &rom, BTN_LEFT);
        check(g.x != x || g.y != y || g.shown_dir == FACE_LEFT, "and he can move again");
    }
    game_start(&g, &rom);
    game_step(&g, &rom, 0);
    put_heart();
    g.hp_max = 400;
    game_step(&g, &rom, 0);
    check(g.hp_max == 400 && !g.found_clock && g.effect == SOUND_FOUND, "no sign when there is nothing to gain");
    change_set(&g, CHANGE_FANFARE, false);
    g.hp_max = 100;
    g.jingle = SOUND_NONE;
    put_heart();
    game_step(&g, &rom, 0);
    check(g.hp_max == 110 && !g.found_clock && !g.jingle && g.effect == SOUND_FOUND, "switched off, a heart is taken as in the original");
    put_treasure();
    g.effect = SOUND_NONE;
    game_step(&g, &rom, 0);
    check(!g.found && g.found_item == ITEM_SPLENDOR && !g.jingle && g.effect == SOUND_FOUND, "and a treasure as before");
    while (g.found_clock) game_step(&g, &rom, 0);
    change_set(&g, CHANGE_FANFARE, true);
    for (int item = 1; item < ITEM_COUNT; item++) check(!item_name(&rom, item) || strlen(item_name(&rom, item)) + strlen("ACQUIRED ") <= VIEW_W / 8 - 2, "every name fits on the sign");
    put_heart();
    g.hp = 1;
    g.enemy[HEART_SLOT + 1] = (Enemy){ .built = true, .twin = -1, .body = -1, .type = 0x00, .damage = 250, .hp = 1, .view_x = g.x, .view_y = g.y };
    game_step(&g, &rom, 0);
    check(g.leaving == LEAVE_DEAD && !g.found_clock && g.jingle == SOUND_DEATH, "death comes first");
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: items_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    check_buying();
    check_extras();
    check_gear_on_sale();
    check_using();
    check_gear();
    check_curse();
    check_crystal();
    check_mace();
    check_pictures();
    check_death_save();
    check_heart_rooms();
    check_heart();
    check_timers();
    check_necklaces_shown();
    check_necklace_shown();
    check(loss(ITEM_NONE) == 20 && loss(ITEM_BLUE_NECKLACE) == 0 && loss(ITEM_GREEN_NECKLACE) == 12 && loss(ITEM_AGATE_NECKLACE) == 19, "the necklaces");
    check_cells();
    check_chest_scroll();
    check_red_scroll();
    check_red_crystal();
    check_missed();
    check_treasures();
    check_bar();
    printf("%d problems\n", problems);
    return problems > 0;
}
