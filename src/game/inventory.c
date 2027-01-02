#include "inventory.h"

#include "bells.h"
#include "chests.h"
#include "finds.h"
#include "game.h"
#include "treasures.h"
#include "world.h"

#include <string.h>

enum { COINS_MAX = 999, COINS_MAX_ORIGINAL = 250, PRICE_RISE = 2, MACE_REACH = 16, CURSE_LENGTH = 99 * 15 };

/* How far each spell counts, one for every four steps: 15 are a second. */
static const uint8_t spell_length[SPELL_COUNT] = {
    [SPELL_FREEZE] = 0x80, [SPELL_BLUE_NECKLACE] = 0xC0, [SPELL_MACE] = 0xF0, [SPELL_GREEN_NECKLACE] = 0x80, [SPELL_FIGURE] = 0xF0,
};

void inventory_start(Inventory *inv) {
    memset(inv, 0, sizeof *inv);
    inv->worn[WORN_SWORD] = ITEM_SHORT_SWORD;
    inv->mace_x = inv->mace_y = MACE_REACH;
}

int sword_kind(const Game *g) {
    return g->inv.worn[WORN_SWORD] - ITEM_SHORT_SWORD;
}

int carried_count(const Inventory *inv) {
    int count = 0;
    while (count < CARRY_MAX && inv->carried[count]) count++;
    return count;
}

bool item_curses(const Game *g, int item) {
    return item == ITEM_CURSED_SHIELD && change_on(g, CHANGE_CURSE);
}

bool is_cursed(const Game *g) {
    return g->inv.curse && change_on(g, CHANGE_CURSE);
}

bool item_take(Game *g, int item) {
    if (item_curses(g, item)) {
        g->inv.curse = CURSE_LENGTH;
        return true;
    }
    const int count = carried_count(&g->inv);
    if (count == CARRY_MAX) return false;
    g->inv.carried[count] = (uint8_t)item;
    return true;
}

void item_drop(Game *g, int slot) {
    if (slot < 0 || slot >= CARRY_MAX) return;
    for (int i = slot; i < CARRY_MAX - 1; i++) g->inv.carried[i] = g->inv.carried[i + 1];
    g->inv.carried[CARRY_MAX - 1] = ITEM_NONE;
}

int worn_place(int item) {
    if (item >= ITEM_CHAIN_HELMET && item <= ITEM_HYPER_HELMET) return WORN_HELMET;
    if ((item >= ITEM_SHIELD && item <= ITEM_KINGS_SHIELD) || item == ITEM_CURSED_SHIELD) return WORN_SHIELD;
    if (item >= ITEM_LEATHER_ARMOR && item <= ITEM_HYPER_ARMOR) return WORN_ARMOR;
    if (item >= ITEM_SHORT_SWORD && item <= ITEM_SPLENDOR) return WORN_SWORD;
    if (item == ITEM_DOUBLE_SHOT || item == ITEM_PARALLEL_SHOT) return WORN_SHOT;
    if (item >= ITEM_GLOVES && item <= ITEM_GAUNTLETS) return WORN_GLOVES;
    return -1;
}

int best_gloves(const Game *g) {
    int best = g->inv.worn[WORN_GLOVES];
    for (int i = 0; i < CARRY_MAX; i++) {
        const int item = g->inv.carried[i];
        if (worn_place(item) == WORN_GLOVES && item > best) best = item;
    }
    return best;
}

/* Within a place the items' numbers go from the weakest to the best, but the cursed shield counts as none. */
static int gear_rank(int item) {
    return item == ITEM_CURSED_SHIELD ? ITEM_SHIELD - 1 : item;
}

int shot_behind(const Game *g) {
    return change_on(g, CHANGE_BOTH_SHOTS) ? g->inv.spare_shot : ITEM_NONE;
}

bool shot_switch(Game *g) {
    const int behind = shot_behind(g);
    if (!behind) return false;
    g->inv.spare_shot = g->inv.worn[WORN_SHOT];
    g->inv.worn[WORN_SHOT] = (uint8_t)behind;
    return true;
}

/* He has a shot for good, so another of the same is no use. */
static bool has_shot(const Game *g, int item) {
    return change_on(g, CHANGE_BOTH_SHOTS) && worn_place(item) == WORN_SHOT && (g->inv.worn[WORN_SHOT] == item || g->inv.spare_shot == item);
}

/* The one he used until now goes behind the new one, or is gone with the switch off. */
static void put_on_shot(Game *g, int item) {
    Inventory *inv = &g->inv;
    if (change_on(g, CHANGE_BOTH_SHOTS) && inv->worn[WORN_SHOT]) inv->spare_shot = inv->worn[WORN_SHOT];
    else if (inv->spare_shot == item) inv->spare_shot = ITEM_NONE; /* never the same twice */
    inv->worn[WORN_SHOT] = (uint8_t)item;
}

int defense_with(const Game *g, const Rom *rom, const uint8_t worn[WORN_COUNT]) {
    const int whole = item_defense(rom, worn[WORN_HELMET], worn[WORN_SHIELD], worn[WORN_ARMOR]);
    const int bare = item_defense(rom, worn[WORN_HELMET], ITEM_NONE, worn[WORN_ARMOR]);
    return (is_cursed(g) && bare < whole ? bare : whole) + g->inv.agate;
}

void defense_settle(Game *g, const Rom *rom) {
    Inventory *inv = &g->inv;
    const int bare = item_defense(rom, inv->worn[WORN_HELMET], ITEM_NONE, inv->worn[WORN_ARMOR]);
    inv->defense = (uint8_t)(item_defense(rom, inv->worn[WORN_HELMET], inv->worn[WORN_SHIELD], inv->worn[WORN_ARMOR]) + inv->agate);
    inv->unshielded = (uint8_t)(bare + inv->agate);
}

/* The original's table has a few combinations that are better without the shield: a curse must not help. */
int defense_now(const Game *g) {
    return is_cursed(g) && g->inv.unshielded < g->inv.defense ? g->inv.unshielded : g->inv.defense;
}

Gear gear_compare(const Game *g, int item) {
    const int place = worn_place(item);
    if (item_curses(g, item)) return GEAR_BETTER; /* no gear at all */
    if (has_shot(g, item)) return GEAR_SAME;
    if (!change_on(g, CHANGE_BETTER_GEAR) || place < 0 || place == WORN_SHOT || !g->inv.worn[place]) return GEAR_BETTER;
    const int rank = gear_rank(item), worn = gear_rank(g->inv.worn[place]);
    return rank > worn ? GEAR_BETTER : rank == worn ? GEAR_SAME : GEAR_WEAKER;
}

int gear_tier(int item) {
    if (item >= ITEM_CHAIN_HELMET && item <= ITEM_HYPER_HELMET) return item - ITEM_CHAIN_HELMET + 1;
    if (item >= ITEM_SHIELD && item <= ITEM_KINGS_SHIELD) return item - ITEM_SHIELD + 1;
    if (item >= ITEM_LEATHER_ARMOR && item <= ITEM_HYPER_ARMOR) return item - ITEM_LEATHER_ARMOR + 1;
    if (item >= ITEM_GLOVES && item <= ITEM_GAUNTLETS) return item - ITEM_GLOVES + 1;
    switch (item) {
    case ITEM_SHORT_SWORD: return 1;
    case ITEM_NORMAL_SWORD: case ITEM_CURSED_SHIELD: return 2; /* the shield is sold beside the Lion Shield */
    case ITEM_DRAGON_SLAYER: case ITEM_SPLENDOR: return 3;
    default: return 0;
    }
}

bool armor_complete(const Game *g) {
    bool has[WORN_COUNT] = { false };
    for (int i = 0; i < WORN_COUNT + CARRY_MAX; i++) {
        const int item = i < WORN_COUNT ? g->inv.worn[i] : g->inv.carried[i - WORN_COUNT];
        const int place = worn_place(item);
        if (place >= 0 && item != ITEM_CURSED_SHIELD) has[place] = true;
    }
    return has[WORN_HELMET] && has[WORN_SHIELD] && has[WORN_ARMOR];
}

bool item_wanted(const Game *g, int item) {
    const int place = worn_place(item);
    const bool for_good = item == ITEM_MAGIC_KEY || item == ITEM_HYPER_BOOTS || item == ITEM_AGATE_NECKLACE;
    if (item_curses(g, item)) return !g->inv.curse;
    if (gear_compare(g, item) != GEAR_BETTER) return false;
    if ((item == ITEM_MAGIC_KEY && g->inv.magic_key) || (item == ITEM_HYPER_BOOTS && g->inv.boots) || (item == ITEM_AGATE_NECKLACE && g->inv.agate)) return false;
    for (int i = 0; i < CARRY_MAX; i++) {
        const int carried = g->inv.carried[i];
        if (carried == item && (place >= 0 || for_good)) return false;
        if (place >= 0 && place != WORN_SHOT && worn_place(carried) == place && gear_rank(carried) >= gear_rank(item)) return false;
    }
    return true;
}

static void drink(Game *g, int amount) {
    g->hp = (uint16_t)(g->hp + amount < g->hp_max ? g->hp + amount : g->hp_max);
}

/* To another cell of the dungeon he is in; elsewhere the item is wasted. */
static void go_to_cell(Game *g, const Rom *rom, int cell) {
    if (g->room.id != ROOM_MAZE) return;
    while (!maze_has(g->map.maze, (uint8_t)cell)) cell++; /* the next one that a smaller dungeon has */
    Warp warp = { .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = g->map.dungeon, .cell = (uint8_t)cell };
    if (change_on(g, CHANGE_LANDING)) { /* which leaves him where he stood, though that may be a wall now */
        warp.x = 0x78;
        warp.y = 0x87;
    }
    game_enter(g, rom, warp);
}

/* The Blue Scroll goes to the dungeon's chests, unless they or that are switched off. */
static bool scroll_finds_chests(const Game *g) {
    return change_on(g, CHANGE_CHEST_SCROLL) && !g->map.no_chests;
}

/* The unbroken chests of the dungeon he is in, but for one in his own cell. The cell of the
 * one with this number goes to *cell. */
static int chests_elsewhere(const Game *g, int number, int *cell) {
    int count = 0;
    for (int i = 0; i < MAZE_CELLS; i++)
        if (i != g->map.cell && map_chest(&g->map, i) && count++ == number) *cell = i;
    return count;
}

/* To a chest, or out of the dungeon as by its way out when none is left. */
static void go_to_chest(Game *g, const Rom *rom) {
    if (g->room.id != ROOM_MAZE && g->room.id != ROOM_MAZE_SHOP) return;
    int cell = 0;
    const int count = chests_elsewhere(g, -1, &cell);
    if (!count) {
        Dungeon dungeon;
        dungeon_load(&dungeon, rom, g->map.dungeon, change_on(g, CHANGE_NEW_DUNGEONS));
        game_leave(g, dungeon.out);
        return;
    }
    const uint32_t mixed = (g->seed + g->clock) * 1103515245u + 12345u;
    chests_elsewhere(g, (int)((mixed >> 16) % (unsigned)count), &cell);
    /* Before the chest, where he can strike it at once. */
    const ChestPlace at = chest_place(g, cell);
    game_enter(g, rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = g->map.dungeon, .cell = (uint8_t)cell, .x = at.stand.x, .y = at.stand.y });
}

uint16_t coins_most(const Game *g) {
    return change_on(g, CHANGE_PURSE) ? COINS_MAX : COINS_MAX_ORIGINAL;
}

static void take_effect(Game *g, const Rom *rom, int item) {
    Inventory *inv = &g->inv;
    switch (item) {
    case ITEM_MAGIC_KEY: inv->magic_key = true; break;
    case ITEM_FIRE_MAGIC:
        inv->fire_magic = true;
        if (g->room.id == ROOM_MAZE || g->room.id == ROOM_MAZE_SHOP) g->map.exits_shown |= (uint16_t)(1u << g->map.dungeon);
        break;
    case ITEM_HYPER_BOOTS: inv->boots = true; break;
    case ITEM_FIGURE: inv->spell[SPELL_FIGURE] = 1; break;
    case ITEM_BLUE_CRYSTAL: inv->blue_crystal = true; break;
    case ITEM_GREEN_CRYSTAL: inv->spell[SPELL_FREEZE] = 1; break;
    case ITEM_ORANGE_CRYSTAL: inv->orange_crystal = true; break;
    case ITEM_RED_CRYSTAL: go_to_cell(g, rom, maze_out(g->map.maze)); break;
    case ITEM_BLUE_SCROLL:
        if (scroll_finds_chests(g)) go_to_chest(g, rom);
        else go_to_cell(g, rom, g->clock);
        break;
    case ITEM_GREEN_SCROLL: game_leave(g, (Warp){ .mode = MODE_WIDE, .room = ROOM_START, .spawn = 0x3C, .screen = 1 }); break;
    case ITEM_ORANGE_SCROLL: game_leave(g, (Warp){ .mode = MODE_WIDE, .room = 0x00, .spawn = 0x16, .screen = 1 }); break;
    case ITEM_RED_SCROLL:
        if (g->room.id == ROOM_MAZE) enemies_clear(g);
        break;
    case ITEM_BLUE_NECKLACE: inv->spell[SPELL_BLUE_NECKLACE] = 1; inv->necklace_broke = false; break;
    case ITEM_GREEN_NECKLACE: inv->spell[SPELL_GREEN_NECKLACE] = 1; break;
    case ITEM_AGATE_NECKLACE: inv->agate = true; break;
    case ITEM_BLUE_DRINK: drink(g, g->hp_max); break;
    case ITEM_GREEN_DRINK: drink(g, 200); break;
    case ITEM_ORANGE_DRINK: drink(g, 100); break;
    case ITEM_RED_DRINK: drink(g, 50); break;
    case ITEM_MAGIC_MACE: inv->spell[SPELL_MACE] = 1; break;
    case ITEM_FULL_CUP: g->coins = coins_most(g); break;
    case ITEM_EMPTY_CUP: g->coins = 0; break;
    case ITEM_CURSED_SHIELD: inv->curse = CURSE_LENGTH; break;
    default: break;
    }
}

bool item_use(Game *g, const Rom *rom, int slot) {
    if (slot < 0 || slot >= CARRY_MAX || !g->inv.carried[slot] || g->leaving != LEAVE_NO) return false;
    const int item = g->inv.carried[slot], place = item_curses(g, item) ? -1 : worn_place(item);
    /* These two do nothing; the original lets him waste them. */
    if (change_on(g, CHANGE_NO_WASTE) && (item == ITEM_EVIL_BELL || item == ITEM_RED_NECKLACE)) return false;
    if (change_on(g, CHANGE_DEATH_SAVE) && item == ITEM_RED_NECKLACE) return false; /* it works by itself */
    if (change_on(g, CHANGE_BLUE_CRYSTAL) && item == ITEM_BLUE_CRYSTAL && !enemies_in_crystals_reach(g)) return false;
    if (item == ITEM_BLUE_SCROLL && scroll_finds_chests(g) && chest_here(g) && !chests_elsewhere(g, -1, &(int){ 0 })) return false; /* he is at the last one */
    if (gear_compare(g, item) != GEAR_BETTER) return false;
    item_drop(g, slot);
    if (place == WORN_SHOT) put_on_shot(g, item);
    else if (place >= 0) g->inv.worn[place] = (uint8_t)item;
    else take_effect(g, rom, item);
    defense_settle(g, rom);
    return true;
}

/* Where he carries the Red Necklace that would save him, or -1. */
static int saving_necklace(const Game *g) {
    if (change_on(g, CHANGE_DEATH_SAVE))
        for (int i = 0; i < CARRY_MAX; i++)
            if (g->inv.carried[i] == ITEM_RED_NECKLACE) return i;
    return -1;
}

bool necklace_guards(const Game *g) {
    return saving_necklace(g) >= 0;
}

bool necklace_saves(Game *g) {
    enum { SAFE = 45 }; /* 3 seconds, as spells count */
    const int slot = saving_necklace(g);
    if (slot < 0) return false;
    item_drop(g, slot);
    g->hp = g->hp_max / 2;
    g->hurt = g->hit_safe = 0; /* the necklace's own safe time takes over */
    g->inv.spell[SPELL_BLUE_NECKLACE] = (uint8_t)(spell_length[SPELL_BLUE_NECKLACE] - SAFE);
    g->inv.necklace_broke = true;
    g->effect = SOUND_USE;
    finds_show_item(g, ITEM_RED_NECKLACE);
    return true;
}

int shop_here(const Game *g) {
    switch (g->room.id) {
    case 0x31: return 0;
    case 0x36: return 1;
    case ROOM_MAZE_SHOP: return maze_cell(g->map.maze, g->map.cell).shop;
    default: return -1;
    }
}

int shop_goods(const Game *g, const Rom *rom) {
    uint8_t missed[MISSED_MOST];
    if (g->room.id == ROOM_MAZE_SHOP) return change_on(g, CHANGE_MORE_GOODS) ? SHOP_MOST : SHOP_GOODS;
    return SHOP_GOODS + treasures_missed(g, rom, missed);
}

/* The room that a thing on a castle merchant's counter lay in, or 0 if it is one of his own. */
static int missed_room(const Game *g, const Rom *rom, int place) {
    uint8_t missed[MISSED_MOST];
    if (g->room.id == ROOM_MAZE_SHOP || place < SHOP_GOODS) return 0;
    return place - SHOP_GOODS < treasures_missed(g, rom, missed) ? missed[place - SHOP_GOODS] : 0;
}

int armor_on_sale(const Game *g) {
    static const Worn part[] = { WORN_HELMET, WORN_SHIELD, WORN_ARMOR };
    for (int i = 0; i < 3; i++)
        if (!g->inv.worn[part[i]] || g->inv.worn[part[i]] == ITEM_CURSED_SHIELD) return 1;
    return 2;
}

/* The cursed Shield is no armor: it stays where the original has it. */
static bool is_armor(int item) {
    const int place = worn_place(item);
    return item != ITEM_CURSED_SHIELD && (place == WORN_HELMET || place == WORN_SHIELD || place == WORN_ARMOR);
}

bool shop_sells_second(const Game *g) {
    return !change_on(g, CHANGE_LATE_GEAR) || (g->room.id == ROOM_MAZE_SHOP && g->map.dungeon + 1 >= SECOND_TIER_DUNGEON);
}

/* What stands on the counter in place of a thing from the shops' lists: gear of the tier that is sold here now. */
static int on_sale(const Game *g, int item) {
    const int place = worn_place(item), had = gear_tier(item);
    int tier = had;
    if (is_armor(item)) {
        if (change_on(g, CHANGE_ARMOR_TIER)) tier = armor_on_sale(g);
    } else if (place != WORN_SWORD && place != WORN_GLOVES) return item;
    else if (change_on(g, CHANGE_LATE_GEAR)) tier = 2;
    if (!shop_sells_second(g)) tier = 1;
    if (place == WORN_SWORD && tier < had) return ITEM_ORANGE_DRINK; /* he has set out with the Short Sword */
    return item - had + tier; /* the tiers follow each other */
}

ShopGood shop_offer(const Game *g, const Rom *rom, int place) {
    const int shop = shop_here(g), stage = shop_stage(bells_taken(g)), room = missed_room(g, rom, place);
    if (room) {
        const int item = treasure_in(rom, room).item;
        return (ShopGood){ (uint8_t)item, (uint16_t)(change_on(g, CHANGE_PRICES) ? item_price(item) : item_price(item) / PRICE_RISE) };
    }
    ShopGood good = place < SHOP_GOODS ? shop_good(rom, shop, stage, place) : shop_extra(shop, stage, place - SHOP_GOODS);
    const int item = on_sale(g, good.item);
    const bool ours = change_on(g, CHANGE_ONE_PRICE) || item != good.item; /* the price was for the other one */
    good.item = (uint8_t)item;
    const int price = ours ? item_price(item) : 0;
    const bool risen = change_on(g, CHANGE_PRICES); /* he can hold more coins too */
    if (price) good.price = (uint16_t)(risen ? price : price / PRICE_RISE);
    else if (risen) good.price *= PRICE_RISE;
    return good;
}

Buy shop_check(const Game *g, const Rom *rom, int place) {
    if (shop_here(g) < 0 || place < 0 || place >= shop_goods(g, rom)) return BUY_NO_SHOP;
    if (g->inv.bought) return BUY_ONE_ONLY;
    const ShopGood good = shop_offer(g, rom, place);
    if (gear_compare(g, good.item) != GEAR_BETTER) return BUY_NO_BETTER;
    if (carried_count(&g->inv) == CARRY_MAX) return BUY_FULL;
    return good.price > g->coins ? BUY_TOO_DEAR : BUY_DONE;
}

Buy shop_buy(Game *g, const Rom *rom, int place) {
    const Buy answer = shop_check(g, rom, place);
    if (answer != BUY_DONE) return answer;
    const ShopGood good = shop_offer(g, rom, place);
    const int room = missed_room(g, rom, place);
    g->coins -= good.price;
    if (room) treasure_sold(g, room);
    item_take(g, good.item);
    g->inv.bought = true;
    g->inv.bought_room = (uint8_t)room;
    return BUY_DONE;
}

/* The mace lasts a quarter longer than its count, which has to fit in a byte: it leaves out
 * every fifth turn, and so also goes on from a save made when it was shorter. */
static bool mace_lasts(const Game *g) { return change_on(g, CHANGE_MACE); }

int spell_left(const Game *g, Spell spell) {
    if (spell == SPELL_CURSE) return is_cursed(g) ? g->inv.curse : 0;
    const int left = g->inv.spell[spell] ? spell_length[spell] - g->inv.spell[spell] : 0;
    return spell == SPELL_MACE && mace_lasts(g) ? (left * 5 + 3) / 4 : left;
}

int spell_seconds(const Game *g, Spell spell) {
    enum { A_SECOND = 15 };
    return (spell_left(g, spell) + A_SECOND - 1) / A_SECOND;
}

void inventory_tick(Game *g) {
    if (g->clock & 3) return;
    if (g->inv.curse) g->inv.curse--;
    const bool mace_waits = mace_lasts(g) && (g->clock >> 2) % 5 == 0;
    for (int i = 0; i < SPELL_COUNT; i++)
        if (g->inv.spell[i] && !(i == SPELL_MACE && mace_waits) && ++g->inv.spell[i] == spell_length[i]) g->inv.spell[i] = 0;
}

void inventory_enter(Game *g) {
    g->inv.bought = false;
    g->inv.bought_room = 0;
    if (g->room.id != ROOM_MAZE && g->room.id != ROOM_MAZE_SHOP) g->inv.fire_magic = g->inv.orange_crystal = false;
}
