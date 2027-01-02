/* The things to buy, wear and use, and what the shops sell. */
#pragma once
#include "rom.h"

/* The original's numbers. tests/compare_items.py and compare_dungeon_enemies.py check
 * what each does. */
typedef enum {
    ITEM_NONE,
    /* Worn. The original's table at F07C gives the defense for each combination of
     * helmet, shield and armor; 1, 5 and 9 stand for wearing none. */
    ITEM_CHAIN_HELMET = 0x02, ITEM_IRON_HELMET, ITEM_HYPER_HELMET,
    ITEM_SHIELD = 0x06, ITEM_LION_SHIELD, ITEM_KINGS_SHIELD,
    ITEM_LEATHER_ARMOR = 0x0A, ITEM_PLATE_ARMOR, ITEM_HYPER_ARMOR,

    ITEM_SHORT_SWORD,   /* strength 6; 4 in the Japanese release */
    ITEM_NORMAL_SWORD,  /* 9; 8 there */
    ITEM_DRAGON_SLAYER, /* 16 */
    ITEM_SPLENDOR,      /* 24 */

    ITEM_MAGIC_KEY,     /* the sliding doors in room 2C (enemy kinds 29 and 2A) stay open */
    ITEM_EVIL_BELL,     /* nothing when used */
    ITEM_FIRE_MAGIC,    /* in a dungeon, until he leaves it: the maps show its way out */
    ITEM_HYPER_BOOTS,   /* neither slow floors nor diagonal steps slow him */
    ITEM_FIGURE,        /* for 16 s the tall enemies stop moving (kinds 0C, 24, 26, 27 and 47 to 4A) */

    ITEM_GLOVES,        /* the sword flies at 3 times its slowest pace instead of 2 */
    ITEM_NORMAL_GLOVES, /* 4 times */
    ITEM_GAUNTLETS,     /* 5 times */
    ITEM_DOUBLE_SHOT,   /* a second sword while the first flies; from a standstill both leave at once */
    ITEM_PARALLEL_SHOT, /* two side by side */

    ITEM_BLUE_CRYSTAL,   /* a blow to up to four enemies; the original waits for B, but never gets to it */
    ITEM_GREEN_CRYSTAL,  /* enemies stand still for 8 s */
    ITEM_ORANGE_CRYSTAL, /* in a dungeon, until he leaves it: the minimap points along the shortest way out */
    ITEM_RED_CRYSTAL,    /* in a dungeon: takes him to the room with the way out */
    ITEM_BLUE_SCROLL,    /* in a dungeon: takes him to a chest, or out when none is left */
    ITEM_GREEN_SCROLL,   /* takes him to the castle hall, by the way in */
    ITEM_ORANGE_SCROLL,  /* takes him outside, to the sacred flame in room 00 */
    ITEM_RED_SCROLL,     /* in a dungeon: the room's enemies vanish */

    ITEM_BLUE_NECKLACE,  /* nothing hurts him for 13 s */
    ITEM_GREEN_NECKLACE, /* hits take 8 less for 8 s */
    ITEM_AGATE_NECKLACE, /* defense up by 1; meant to be a timed one, by the look of the code */
    ITEM_RED_NECKLACE,   /* nothing when used; here it saves him from death once, if he carries it */

    ITEM_BLUE_DRINK,   /* full health */
    ITEM_GREEN_DRINK,  /* 200 health */
    ITEM_ORANGE_DRINK, /* 100 */
    ITEM_RED_DRINK,    /* 50 */

    ITEM_MAGIC_MACE,   /* for 20 s a mace circles him, and he cannot raise his shield */
    ITEM_FULL_CUP,     /* as many coins as he can hold */
    ITEM_CURSED_SHIELD, /* a curse of 99 s on his own shield; in the original it takes its place, and counts as none */
    ITEM_EMPTY_CUP,    /* takes all his coins */
    ITEM_COUNT
} ItemId;

/* names.c */
const char *item_name(const Rom *rom, int item); /* NULL if there is no such item */
enum { ITEM_HELP_WIDTH = 28, ITEM_HELP_LINES = 2 };
const char *item_help(const Rom *rom, int item);

/* The defense a helmet, a shield and an armor give together; ITEM_NONE for none. */
int item_defense(const Rom *rom, int helmet, int shield, int armor);

/* How hard a sword hits, by sword_kind. */
int sword_strength(const Rom *rom, int kind);

/* The eight shops: the two at the castle's dungeon entrances are 0 (room 31) and
 * 1 (room 36), and a dungeon's rooms lead to the one MazeCell.shop gives. Each
 * sells three things, and new ones after three bells are taken and after five. In a dungeon
 * each sells two more, which are ours. */
enum { SHOP_COUNT = 8, SHOP_STAGES = 3, SHOP_GOODS = 3, SHOP_EXTRAS = 2, SHOP_MOST = SHOP_GOODS + SHOP_EXTRAS };

typedef struct {
    uint8_t item;  /* ItemId */
    uint16_t price; /* in coins */
} ShopGood;

int shop_stage(int bells_taken);

/* What every shop asks for it, whatever the bells (switch oneprice); 0 if none sells it. */
int item_price(int item);

ShopGood shop_good(const Rom *rom, int shop, int stage, int place); /* place 0 is on the left */
ShopGood shop_extra(int shop, int stage, int place); /* 0 or 1 */
bool shop_ever_sells(const Rom *rom, int item); /* whether it is on any shop's lists */
