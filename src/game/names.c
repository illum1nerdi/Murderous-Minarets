/* Every place and item name the player can see: change them here and nowhere else.
 * The places have placeholders for now. */
#include "world.h"
#include "buttons.h"
#include "items.h"

const char *const area_name[AREA_COUNT] = {
    [AREA_CASTLE] = "Castle",
    [AREA_COURTYARD] = "Courtyard",

    [AREA_TOWER_1] = "Tower 1",
    [AREA_TOWER_2] = "Tower 2",
    [AREA_TOWER_3] = "Tower 3",
    [AREA_TOWER_4] = "Tower 4",
    [AREA_TOWER_5] = "Tower 5",
    [AREA_TOWER_6] = "Tower 6",
    [AREA_TOWER_7] = "Tower 7",
    [AREA_TOWER_8] = "Final Tower", /* opened by burning the seven bells */

    [AREA_DUNGEON_1] = "Dungeon 1",
    [AREA_DUNGEON_2] = "Dungeon 2",
    [AREA_DUNGEON_3] = "Dungeon 3",
    [AREA_DUNGEON_4] = "Dungeon 4",
    [AREA_DUNGEON_5] = "Dungeon 5",
    [AREA_DUNGEON_6] = "Dungeon 6",
    [AREA_DUNGEON_7] = "Dungeon 7",
    [AREA_DUNGEON_8] = "Dungeon 8",
    [AREA_DUNGEON_9] = "Dungeon 9",
    [AREA_DUNGEON_10] = "Dungeon 10",

    [AREA_SHOP] = "Shop",
    [AREA_UNUSED] = "Unused",
};

/* As the original has them, but for one spelling. */
static const char *const names[ITEM_COUNT] = {
    [ITEM_NONE] = "Nothing",
    [ITEM_CHAIN_HELMET] = "Chain Helmet",
    [ITEM_IRON_HELMET] = "Iron Helmet",
    [ITEM_HYPER_HELMET] = "Hyper Helmet",
    [ITEM_SHIELD] = "Shield",
    [ITEM_LION_SHIELD] = "Lion Shield",
    [ITEM_KINGS_SHIELD] = "Shield of the King",
    [ITEM_LEATHER_ARMOR] = "Leather Armor",
    [ITEM_PLATE_ARMOR] = "Plate Armor",
    [ITEM_HYPER_ARMOR] = "Hyper Armor",
    [ITEM_SHORT_SWORD] = "Short Sword",
    [ITEM_NORMAL_SWORD] = "Normal Sword",
    [ITEM_DRAGON_SLAYER] = "Dragon Slayer",
    [ITEM_SPLENDOR] = "Splendor",
    [ITEM_MAGIC_KEY] = "Magic Key",
    [ITEM_EVIL_BELL] = "Evil Bell",
    [ITEM_FIRE_MAGIC] = "Fire Magic",
    [ITEM_HYPER_BOOTS] = "Hyper Boots",
    [ITEM_FIGURE] = "Figure",
    [ITEM_GLOVES] = "Gloves",
    [ITEM_NORMAL_GLOVES] = "Normal Gloves",
    [ITEM_GAUNTLETS] = "Gauntlets",
    [ITEM_DOUBLE_SHOT] = "Double Shot",
    [ITEM_PARALLEL_SHOT] = "Parallel Shot",
    [ITEM_BLUE_CRYSTAL] = "Blue Crystal",
    [ITEM_GREEN_CRYSTAL] = "Green Crystal",
    [ITEM_ORANGE_CRYSTAL] = "Orange Crystal",
    [ITEM_RED_CRYSTAL] = "Red Crystal",
    [ITEM_BLUE_SCROLL] = "Blue Scroll",
    [ITEM_GREEN_SCROLL] = "Green Scroll",
    [ITEM_ORANGE_SCROLL] = "Orange Scroll",
    [ITEM_RED_SCROLL] = "Red Scroll",
    [ITEM_BLUE_NECKLACE] = "Blue Necklace",
    [ITEM_GREEN_NECKLACE] = "Green Necklace",
    [ITEM_AGATE_NECKLACE] = "Agate Necklace",
    [ITEM_RED_NECKLACE] = "Red Necklace",
    [ITEM_BLUE_DRINK] = "Blue Drink",
    [ITEM_GREEN_DRINK] = "Green Drink",
    [ITEM_ORANGE_DRINK] = "Orange Drink",
    [ITEM_RED_DRINK] = "Red Drink",
    [ITEM_MAGIC_MACE] = "Magic Mace",
    [ITEM_FULL_CUP] = "Cup",
    [ITEM_CURSED_SHIELD] = "Shield",
    [ITEM_EMPTY_CUP] = "Cup",
};

/* What the status screen and the merchants say an item does. At most ITEM_HELP_LINES
 * lines of ITEM_HELP_WIDTH characters. The last two are tricks, and only hint at it. */
static const char *const help[ITEM_COUNT] = {
    [ITEM_NONE] = "",
    [ITEM_CHAIN_HELMET] = "Head armor. The weakest helmet, better than none.",
    [ITEM_IRON_HELMET] = "Head armor. A solid, middling helmet.",
    [ITEM_HYPER_HELMET] = "Head armor. The best helmet there is.",
    [ITEM_SHIELD] = "Hits hurt a little less. Hold " SIGN_SHIELD " to raise it.",
    [ITEM_LION_SHIELD] = "Best with helmet and armor. Hold " SIGN_SHIELD " to raise it.",
    [ITEM_KINGS_SHIELD] = "Hits hurt far less. Hold " SIGN_SHIELD " to raise it.",
    [ITEM_LEATHER_ARMOR] = "The lightest body armor. Hits hurt a little less.",
    [ITEM_PLATE_ARMOR] = "Iron body armor. Hits hurt less.",
    [ITEM_HYPER_ARMOR] = "The best body armor there is. Hits hurt far less.",
    [ITEM_SHORT_SWORD] = "The sword you set out with. Strength 6.",
    [ITEM_NORMAL_SWORD] = "A good match for most foes. Strength 9.",
    [ITEM_DRAGON_SLAYER] = "A mighty blade. Strength 16.",
    [ITEM_SPLENDOR] = "The golden sword of legend. Strength 24.",
    [ITEM_MAGIC_KEY] = "Holds open the sliding doors high in the castle.",
    [ITEM_EVIL_BELL] = "Cannot be used. Burn it in the sacred flame.",
    [ITEM_FIRE_MAGIC] = "Shows the way out on a dungeon's maps.",
    [ITEM_HYPER_BOOTS] = "Stairs and slanting steps no longer slow you down.",
    [ITEM_FIGURE] = "Tall foes stop chasing you for 16 seconds.",
    [ITEM_GLOVES] = "Your sword flies faster and a little farther.",
    [ITEM_NORMAL_GLOVES] = "Your sword flies farthest, and twice as fast.",
    [ITEM_GAUNTLETS] = "Your sword flies farthest, as fast as it can.",
    [ITEM_DOUBLE_SHOT] = "Throw a second sword while the first still flies.",
    [ITEM_PARALLEL_SHOT] = "Throw two swords side by side.",
    [ITEM_BLUE_CRYSTAL] = "Strikes up to four enemies in sight at once.",
    [ITEM_GREEN_CRYSTAL] = "Foes freeze in place for 8 seconds.",
    [ITEM_ORANGE_CRYSTAL] = "Points the shortest way out of a dungeon.",
    [ITEM_RED_CRYSTAL] = "Takes you to the way out. Wasted outside a dungeon.",
    [ITEM_BLUE_SCROLL] = "Takes you to a dungeon's chest, or out if none left.",
    [ITEM_GREEN_SCROLL] = "Takes you back to where your quest began.",
    [ITEM_ORANGE_SCROLL] = "Takes you to the sacred flame.",
    [ITEM_RED_SCROLL] = "Clears a dungeon room of all its foes.",
    [ITEM_BLUE_NECKLACE] = "Nothing can hurt you for 13 seconds.",
    [ITEM_GREEN_NECKLACE] = "Hits hurt 8 less for 8 seconds.",
    [ITEM_AGATE_NECKLACE] = "Raises your defense by 1.",
    [ITEM_RED_NECKLACE] = "Carry it, and it saves you from death once.",
    [ITEM_BLUE_DRINK] = "Restores all of your HP.",
    [ITEM_GREEN_DRINK] = "Restores 200 HP.",
    [ITEM_ORANGE_DRINK] = "Restores 100 HP.",
    [ITEM_RED_DRINK] = "Restores 50 HP.",
    [ITEM_MAGIC_MACE] = "A mace circles you for 20 seconds. No raised shield.",
    [ITEM_FULL_CUP] = "Fills your purse to 999 Ludder.",
    [ITEM_CURSED_SHIELD] = "Cold, dull and thin. Hold " SIGN_SHIELD " to raise it.",
    [ITEM_EMPTY_CUP] = "A thirsty old cup. It smells of other people's money.",
};

const char *item_name(const Rom *rom, int item) {
    return rom->release == ROM_JAPAN && item == ITEM_AGATE_NECKLACE ? "Orange Necklace" : names[item];
}

const char *item_help(const Rom *rom, int item) {
    if (rom->release == ROM_JAPAN && item == ITEM_SHORT_SWORD) return "The sword you set out with. Strength 4.";
    if (rom->release == ROM_JAPAN && item == ITEM_NORMAL_SWORD) return "A good match for most foes. Strength 8.";
    return help[item];
}
