#include "changes.h"

#include "art.h"

const ChangeInfo change_info[CHANGE_COUNT] = {
#define CHANGE(id, name, group, help) [CHANGE_##id] = { name, help, GROUP_##group },
#include "changes.def"
#undef CHANGE
};

const char *const change_group_name[GROUP_COUNT] = { "LOOK", "MUSIC", "MAPS", "RULES", "ORIGINAL'S BUGS, FIXED" };

_Static_assert(CHANGE_COUNT <= sizeof ((Game *)0)->undone.bits * 8, "Game.undone has a bit for each");

bool change_on(const Game *g, Change change) {
    if (change == CHANGE_GRAPHICS) return g->new_art;
    if (change == CHANGE_SIXTEEN) return g->sixteen;
    return !g->original && !(g->undone.bits[change / 64] >> change % 64 & 1);
}

void change_refresh(Game *g) {
    g->map.no_finds = !change_on(g, CHANGE_MAP_ITEMS);
    g->map.no_fire = !change_on(g, CHANGE_FIRE_MAGIC);
    g->map.no_chests = !change_on(g, CHANGE_CHESTS);
    g->map.seen_marks = change_on(g, CHANGE_SEEN_MARKS);
    g->map.shops_first = !change_on(g, CHANGE_ALL_DUNGEONS);
    g->map.shop_doors = !g->map.shops_first && change_on(g, CHANGE_SHOP_DOORS);
}

void change_set(Game *g, Change change, bool on) {
    const uint64_t bit = (uint64_t)1 << change % 64;
    if (change == CHANGE_GRAPHICS) g->new_art = on;
    else if (change == CHANGE_SIXTEEN) g->sixteen = on;
    else if (on) g->undone.bits[change / 64] &= ~bit;
    else g->undone.bits[change / 64] |= bit;
    change_refresh(g);
}

void change_set_all(Game *g, bool on) {
    for (int i = 0; i < CHANGE_COUNT; i++) change_set(g, (Change)i, on);
}

void change_defaults(Game *g) {
    change_set_all(g, true);
    change_set(g, CHANGE_KEEP, false);
    change_set(g, CHANGE_SIXTEEN, false);
}

static bool belongs(int change, Modern modern) {
    switch (change) {
    case CHANGE_KEEP: return false; /* the original's by default */
    case CHANGE_SIXTEEN: return false; /* graphics_set has it */
    case CHANGE_CRT: case CHANGE_WIDE: case CHANGE_VERSION: case CHANGE_QUIT: case CHANGE_SAVE: case CHANGE_WORLD_MAP: case CHANGE_AREA_MAP: case CHANGE_DUNGEON_MAP: return false;
    default: break;
    }
    const ChangeGroup group = change_info[change].group;
    return modern == (group == GROUP_LOOK ? MODERN_GRAPHICS : group == GROUP_MUSIC ? MODERN_MUSIC : MODERN_GAMEPLAY);
}

ModernState modern_state(const Game *g, Modern modern) {
    bool on = false, off = false;
    for (int i = 0; i < CHANGE_COUNT; i++) {
        if (!belongs(i, modern)) continue;
        if (change_on(g, (Change)i)) on = true;
        else off = true;
    }
    return on && off ? MODERN_PARTLY : on ? MODERN_ON : MODERN_OFF;
}

void modern_set(Game *g, Modern modern, bool on) {
    for (int i = 0; i < CHANGE_COUNT; i++)
        if (belongs(i, modern)) change_set(g, (Change)i, on);
}

GraphicsLook graphics_look(const Game *g) {
    return modern_state(g, MODERN_GRAPHICS) == MODERN_OFF ? GRAPHICS_ORIGINAL : art_rich(g) ? GRAPHICS_16BIT : GRAPHICS_8BIT;
}

void graphics_set(Game *g, GraphicsLook look) {
    modern_set(g, MODERN_GRAPHICS, look != GRAPHICS_ORIGINAL);
    change_set(g, CHANGE_SIXTEEN, look == GRAPHICS_16BIT);
}
