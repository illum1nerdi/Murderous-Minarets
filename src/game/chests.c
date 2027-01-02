#include "chests.h"

#include "art.h"
#include "treasures.h"
#include "world.h"

enum { SMOKE_LENGTH = 16, SMOKE_FRAMES = 0x9F67 };

bool chest_here(const Game *g) {
    return g->room.id == ROOM_MAZE && map_chest(&g->map, g->map.cell);
}

/* By the side of the only door: the back wall, the left one, the front one and the right one
 * are across from it. At the back wall he can't get behind it. */
ChestPlace chest_place(const Game *g, int cell) {
    static const ChestPlace across[SIDES] = {
        [SIDE_DOWN] = { 0x74, 0x72, { 0x78, 0xA0 } },
        [SIDE_RIGHT] = { 0x1E, 0x92, { 0x48, 0x98 } },
        [SIDE_UP] = { 0x74, 0xAA, { 0x78, 0x90 } },
        [SIDE_LEFT] = { 0xCA, 0x92, { 0xA8, 0x98 } },
    };
    static const ChestPlace middle = { 0x74, 0x92, { 0x78, 0xA8 } };
    const MazeCell here = maze_cell(g->map.maze, (uint8_t)cell);
    for (int side = 0; side < SIDES && change_on(g, CHANGE_CHEST_WALL); side++)
        if (here.open[side]) return across[side];
    return middle;
}

static bool hits(ChestPlace at, const Sword *s) {
    enum { SWORD = 16, SLACK = 4 }; /* a sword's picture has clear edges */
    const int dx = s->x - at.x, dy = s->y - at.y;
    return s->active && dx > SLACK - SWORD && dx < CHEST_SIZE - SLACK && dy > SLACK - SWORD && dy < CHEST_SIZE - SLACK;
}

static bool may_hold(const Game *g, int item) {
    const int tier = gear_tier(item), place = worn_place(item);
    const bool free = place == WORN_SWORD || place == WORN_GLOVES; /* these don't wait for the first set of armor */
    return (!tier || tier == (g->map.dungeon + 1 >= SECOND_TIER_DUNGEON && (free || armor_complete(g)) ? 2 : 1)) && item_wanted(g, item);
}

static unsigned next(uint32_t *seed) {
    *seed = *seed * 1103515245u + 12345u;
    return *seed >> 16;
}

int chest_item(const Game *g, const Rom *rom, uint32_t seed) {
    bool sold[ITEM_COUNT] = { false };
    uint8_t goods[ITEM_COUNT];
    unsigned count = 0;
    for (int shop = 0; shop < SHOP_COUNT; shop++)
        for (int stage = 0; stage < SHOP_STAGES; stage++)
            for (int place = 0; place < SHOP_GOODS; place++) sold[shop_good(rom, shop, stage, place).item] = true;
    for (int item = ITEM_NONE + 1; item < ITEM_COUNT; item++)
        if (sold[item] && may_hold(g, item)) goods[count++] = (uint8_t)item;
    return count ? goods[next(&seed) % count] : ITEM_NONE;
}

/* It lies where the chest stood, or where he can walk to nearest to it. */
static bool leaves_item(Game *g, const Rom *rom, int x, int y) {
    uint32_t seed = g->seed + g->clock * 0x9E3779B9u + g->map.cell;
    next(&seed);
    if (!change_on(g, CHANGE_CHEST_ITEMS) || next(&seed) % CHEST_ITEM_ODDS != 0) return false;
    const int item = chest_item(g, rom, seed);
    if (item == ITEM_NONE) return false;
    coins_ground(g, &x, &y);
    treasure_drop(g, rom, item, x, y);
    return true;
}

void chest_struck(Game *g, const Rom *rom) {
    if (g->chest_smoke && ++g->chest_smoke == SMOKE_LENGTH) g->chest_smoke = 0;
    if (!chest_here(g)) return;
    const ChestPlace at = chest_place(g, g->map.cell);
    Sword *sword = hits(at, &g->sword) ? &g->sword : hits(at, &g->second) ? &g->second : hits(at, &g->mace) ? &g->mace : 0;
    if (!sword) return;
    *sword = (Sword){ 0 };
    g->map.chests_broken[g->map.dungeon][g->map.cell / 8] |= (uint8_t)(1 << g->map.cell % 8);
    g->chest_smoke = 1;
    enum { THING = 16 };
    const int x = at.x + (CHEST_SIZE - THING) / 2, y = at.y + (CHEST_SIZE - THING) / 2;
    if (!leaves_item(g, rom, x, y)) coins_shower(g, x, y, &chest_shower);
}

bool chest_hides_prince(const Game *g) {
    return g->y + 16 < chest_place(g, g->map.cell).y + CHEST_SIZE - CHEST_EDGE;
}

void render_chest(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    if (g->room.id != ROOM_MAZE) return;
    const ChestPlace at = chest_place(g, g->map.cell);
    if (chest_here(g)) {
        art_chest(g, at.x, at.y, out);
    } else if (g->chest_smoke) {
        const int frame = rom_byte(rom, 0, SMOKE_FRAMES + (g->chest_smoke >> 2 & 3u));
        for (int i = 0; i < 4; i++) {
            const int x = at.x + (i & 1) * (CHEST_SIZE - 16), y = at.y + (i >> 1) * (CHEST_SIZE - 16);
            if (!g->new_art || !art_smoke(g, frame, x, y, out)) render_sprite(g, rom, frame, x, y, out);
        }
    }
}
