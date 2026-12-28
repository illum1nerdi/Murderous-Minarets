#include "changes.h"

#include "game.h"

const ChangeInfo change_info[CHANGE_COUNT] = {
#define CHANGE(id, name, group, help) [CHANGE_##id] = { name, help, GROUP_##group },
#include "changes.def"
#undef CHANGE
};

const char *const change_group_name[GROUP_COUNT] = { "LOOK", "MAPS", "RULES", "ORIGINAL'S BUGS, FIXED" };

_Static_assert(CHANGE_COUNT <= 64, "Game.undone has a bit for each");

bool change_on(const Game *g, Change change) {
    if (change == CHANGE_GRAPHICS) return g->new_art;
    return !g->original && !(g->undone >> change & 1);
}

void change_refresh(Game *g) {
    g->map.no_finds = !change_on(g, CHANGE_MAP_ITEMS);
    g->map.no_fire = !change_on(g, CHANGE_FIRE_MAGIC);
    g->map.no_chests = !change_on(g, CHANGE_CHESTS);
}

void change_set(Game *g, Change change, bool on) {
    const uint64_t bit = (uint64_t)1 << change;
    if (change == CHANGE_GRAPHICS) g->new_art = on;
    else if (on) g->undone &= ~bit;
    else g->undone |= bit;
    change_refresh(g);
}

void change_set_all(Game *g, bool on) {
    for (int i = 0; i < CHANGE_COUNT; i++) change_set(g, (Change)i, on);
}
