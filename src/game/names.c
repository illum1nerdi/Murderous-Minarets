/* Every place name the player can see. Placeholders for now: change them here
 * and nowhere else. The order is that of the AreaId list in world.h. */
#include "world.h"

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
    [AREA_TOWER_8] = "Tower 8", /* the last one, opened by burning the seven bells */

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
