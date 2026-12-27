/* What the shops sell. Nothing here is in play yet. */
#pragma once
#include "rom.h"

/* The original's numbers. The effects were read from its code and not all have been
 * seen in play. */
typedef enum {
    ITEM_NONE,
    /* Worn. The original's table at F07C gives the defense for each combination of
     * helmet, shield and armor; 1, 5 and 9 stand for wearing none. */
    ITEM_CHAIN_HELMET = 0x02, ITEM_IRON_HELMET, ITEM_HYPER_HELMET,
    ITEM_SHIELD = 0x06, ITEM_LION_SHIELD, ITEM_KINGS_SHIELD,
    ITEM_LEATHER_ARMOR = 0x0A, ITEM_PLATE_ARMOR, ITEM_HYPER_ARMOR,

    ITEM_SHORT_SWORD,   /* strength 6 */
    ITEM_NORMAL_SWORD,  /* 9 */
    ITEM_DRAGON_SLAYER, /* 16 */
    ITEM_SPLENDOR,      /* 24 */

    ITEM_MAGIC_KEY,     /* the sliding doors in room 2C (enemy kinds 29 and 2A) stay open */
    ITEM_EVIL_BELL,     /* nothing when used */
    ITEM_FIRE_MAGIC,    /* in a dungeon, until he leaves it: fires mark the rooms of the last row and column */
    ITEM_HYPER_BOOTS,   /* slow floors no longer slow him */
    ITEM_FIGURE,        /* for 16 s the tall enemies stop moving (kinds 0C, 24, 26, 27 and 47 to 4A) */

    ITEM_GLOVES,        /* the sword flies at 3 times its slowest pace instead of 2 */
    ITEM_NORMAL_GLOVES, /* 4 times */
    ITEM_GAUNTLETS,     /* 5 times */
    ITEM_DOUBLE_SHOT,   /* a second sword behind the first */
    ITEM_PARALLEL_SHOT, /* two side by side */

    ITEM_BLUE_CRYSTAL,   /* with B, once: slays up to four enemies */
    ITEM_GREEN_CRYSTAL,  /* enemies stand still for 8 s */
    ITEM_ORANGE_CRYSTAL, /* in a dungeon, until he leaves it: rooms near the way out change color */
    ITEM_RED_CRYSTAL,    /* in a dungeon: takes him to the room with the way out */
    ITEM_BLUE_SCROLL,    /* in a dungeon: takes him to a random room */
    ITEM_GREEN_SCROLL,   /* takes him to room 3E */
    ITEM_ORANGE_SCROLL,  /* takes him to room 3F */
    ITEM_RED_SCROLL,     /* in a dungeon: the room's enemies vanish */

    ITEM_BLUE_NECKLACE,  /* nothing hurts him for 13 s */
    ITEM_GREEN_NECKLACE, /* hits take 8 less for 8 s */
    ITEM_AGATE_NECKLACE, /* defense up by 1; meant to be a timed one, by the look of the code */
    ITEM_RED_NECKLACE,   /* nothing when used */

    ITEM_BLUE_DRINK,   /* full health */
    ITEM_GREEN_DRINK,  /* 200 health */
    ITEM_ORANGE_DRINK, /* 100 */
    ITEM_RED_DRINK,    /* 50 */

    ITEM_MAGIC_MACE,   /* for 16 s a mace circles him in place of his sword, which he cannot throw */
    ITEM_FULL_CUP,     /* 250 coins */
    ITEM_CURSED_SHIELD, /* takes the place of his shield, and counts as none */
    ITEM_EMPTY_CUP,    /* takes all his coins */
    ITEM_COUNT
} ItemId;

/* names.c */
extern const char *const item_name[ITEM_COUNT];
enum { ITEM_HELP_WIDTH = 28, ITEM_HELP_LINES = 2 };
extern const char *const item_help[ITEM_COUNT];

/* The defense a helmet, a shield and an armor give together; ITEM_NONE for none. */
int item_defense(const Rom *rom, int helmet, int shield, int armor);

/* The eight shops: the two at the castle's dungeon entrances are 0 (room 31) and
 * 1 (room 36), and a dungeon's rooms lead to the one MazeCell.shop gives. Each
 * sells three things, and new ones after three bells are burned and after five. */
enum { SHOP_COUNT = 8, SHOP_STAGES = 3, SHOP_GOODS = 3 };

typedef struct {
    uint8_t item;  /* ItemId */
    uint8_t price; /* in coins */
} ShopGood;

int shop_stage(int bells_burned);
ShopGood shop_good(const Rom *rom, int shop, int stage, int place); /* place 0 is on the left */
