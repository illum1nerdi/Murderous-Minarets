/* What the prince carries and wears, and what buying, using and dropping do. The
 * screens only show this and call these; the rules are the original's. */
#pragma once
#include "items.h"

struct Game;

typedef enum { WORN_HELMET, WORN_SHIELD, WORN_ARMOR, WORN_SWORD, WORN_SHOT, WORN_GLOVES, WORN_COUNT } Worn;

enum { CARRY_MAX = 9 };

/* Spells that wear off count up from 1 every fourth step (the mace a little slower); 0 is not in effect. */
typedef enum { SPELL_FREEZE, SPELL_BLUE_NECKLACE, SPELL_MACE, SPELL_GREEN_NECKLACE, SPELL_FIGURE, SPELL_COUNT, SPELL_CURSE = SPELL_COUNT /* Inventory.curse, too long for the others' bytes */, SPELLS_TIMED } Spell;

typedef struct {
    uint8_t carried[CARRY_MAX]; /* ItemId, with no gaps; ITEM_NONE after the last */
    uint8_t worn[WORN_COUNT];   /* ItemId */
    uint8_t spare_shot;         /* ItemId: the Double or Parallel Shot he has put away for the other */
    uint8_t defense, unshielded; /* what he wears takes off a hit, and without the shield: see defense_now */
    uint8_t spell[SPELL_COUNT];
    uint16_t curse;              /* counts down, 15 a second, while the cursed Shield's curse is on him */
    bool agate, boots, magic_key;
    bool necklace_broke;         /* the Blue Necklace's spell is the last of a Red one's */
    bool blue_crystal;           /* goes off in the next step */
    bool fire_magic, orange_crystal; /* until he leaves the dungeon */
    bool bought;                 /* a shop sells him one thing a visit */
    uint8_t bought_room;         /* the room it lay in, if it was a treasure he had missed */
    int8_t mace_x, mace_y;       /* the mace, from the prince */
} Inventory;

void inventory_start(Inventory *inventory);

/* The strength of his sword: 0 Short Sword, 1 Normal Sword, 2 Dragon Slayer, 3 Splendor. */
int sword_kind(const struct Game *game);

/* The Worn place an item goes to, or -1 if it is not worn. */
int worn_place(int item);

/* How gear compares with what he wears in its place. Only a better piece can be put on, so
 * the others are of no use to him. GEAR_BETTER too for what isn't gear, for a shot he
 * doesn't have yet, as neither is the better, and with the switch bettergear off. */
typedef enum { GEAR_BETTER, GEAR_SAME, GEAR_WEAKER } Gear;
Gear gear_compare(const struct Game *game, int item);

/* How good a piece of gear is, from 1 to 3: in the original merchants sell the first until
 * three bells are taken and the second after that. The third only lies about in the world. 0 for all else. */
int gear_tier(int item);

/* The tier of the helmets, shields and armor in every shop with the switch armortier: the second
 * once he wears one of each, of any tier, and the first until then. */
int armor_on_sale(const struct Game *game);

/* Gear of the second tier is from Dungeon 5 on, in the shops as well as in the chests. */
enum { SECOND_TIER_DUNGEON = 5 };

/* Whether the shop he is in may sell gear of the second tier. With the switch lategear only those in
 * Dungeons 5 to 10 do, where swords and gloves are always of that tier, whatever the bells. */
bool shop_sells_second(const struct Game *game);

/* Whether he wears or carries a helmet, a shield and an armor, of any tier. The cursed shield is none. */
bool armor_complete(const struct Game *game);

/* Whether it could still do something for him: not gear like what he wears or carries, or
 * weaker, nor another of what works for good. */
bool item_wanted(const struct Game *game, int item);

/* With the switch curse, the cursed Shield is never worn. To take it, or to use one from an
 * older save, starts a curse: for 99 seconds his own shield is no defense, and he can't raise it. */
bool item_curses(const struct Game *game, int item);
bool is_cursed(const struct Game *game);

/* After what he wears has changed. */
void defense_settle(struct Game *game, const Rom *rom);

/* What his gear takes off a hit now, and what this gear would. */
int defense_now(const struct Game *game);
int defense_with(const struct Game *game, const Rom *rom, const uint8_t worn[WORN_COUNT]);

/* The shot he has beside the one he uses, or ITEM_NONE, and changing over to it. */
int shot_behind(const struct Game *game);
bool shot_switch(struct Game *game);

int carried_count(const Inventory *inventory);

/* The best gloves he wears or carries, or ITEM_NONE: they decide how far his swords fly. */
int best_gloves(const struct Game *game);

/* False when his hands are full. What curses him at once needs no hand. */
bool item_take(struct Game *game, int item);

/* Uses, puts on or drops what is in this place; the rest move up. What he wore
 * before is gone. False if there is nothing there, or nothing it could do. */
bool item_use(struct Game *game, const Rom *rom, int slot);
void item_drop(struct Game *game, int slot);

/* He would die now. True if a Red Necklace he carries breaks instead: he has half his
 * health back, holds the necklace up, and nothing hurts him for 3 seconds after. */
bool necklace_saves(struct Game *game);

/* Whether he carries one that would. */
bool necklace_guards(const struct Game *game);

/* The shop he is in, 0-7, or -1. */
int shop_here(const struct Game *game);
/* How many things it sells: SHOP_GOODS, or SHOP_MOST in a dungeon. In the castle the treasures he
 * missed come after them: see treasures_missed. */
int shop_goods(const struct Game *game, const Rom *rom);
ShopGood shop_offer(const struct Game *game, const Rom *rom, int place);

typedef enum { BUY_DONE, BUY_NO_SHOP, BUY_ONE_ONLY, BUY_NO_BETTER, BUY_FULL, BUY_TOO_DEAR } Buy;
/* What shop_buy would answer. */
Buy shop_check(const struct Game *game, const Rom *rom, int place);
Buy shop_buy(struct Game *game, const Rom *rom, int place);

/* What a spell has left: in fifteenths of a second, and in whole seconds, rounded up. */
int spell_left(const struct Game *game, Spell spell);
int spell_seconds(const struct Game *game, Spell spell);

/* Lets the spells wear off; the last thing in a step. */
void inventory_tick(struct Game *game);

/* He has arrived in another room. */
void inventory_enter(struct Game *game);
