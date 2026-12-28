#include "chests.h"

#include "art.h"
#include "world.h"

enum { SMOKE_LENGTH = 16, SMOKE_FRAMES = 0x9F67 };

bool chest_here(const Game *g) {
    return g->room.id == ROOM_MAZE && map_chest(&g->map, g->map.cell);
}

static bool hits(const Sword *s) {
    enum { SWORD = 16, SLACK = 4 }; /* a sword's picture has clear edges */
    const int dx = s->x - CHEST_X, dy = s->y - CHEST_Y;
    return s->active && dx > SLACK - SWORD && dx < CHEST_SIZE - SLACK && dy > SLACK - SWORD && dy < CHEST_SIZE - SLACK;
}

void chest_struck(Game *g) {
    if (g->chest_smoke && ++g->chest_smoke == SMOKE_LENGTH) g->chest_smoke = 0;
    Sword *sword = hits(&g->sword) ? &g->sword : hits(&g->second) ? &g->second : hits(&g->mace) ? &g->mace : 0;
    if (!sword || !chest_here(g)) return;
    *sword = (Sword){ 0 };
    g->map.chests_broken[g->map.dungeon][g->map.cell / 8] |= (uint8_t)(1 << g->map.cell % 8);
    g->chest_smoke = 1;
    coins_shower(g, CHEST_X + CHEST_SIZE / 4, CHEST_Y + CHEST_SIZE / 4, &chest_shower);
}

bool chest_hides_prince(const Game *g) {
    return g->y + 16 < CHEST_Y + CHEST_SIZE;
}

void render_chest(const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    if (chest_here(g)) {
        art_chest(g, CHEST_X, CHEST_Y, out);
    } else if (g->chest_smoke) {
        const int frame = rom_byte(rom, 0, SMOKE_FRAMES + (g->chest_smoke >> 2 & 3u));
        for (int i = 0; i < 4; i++) {
            const int x = CHEST_X + (i & 1) * 16, y = CHEST_Y + (i >> 1) * 16;
            if (!g->new_art || !art_smoke(g, frame, x, y, out)) render_sprite(&g->room, rom, frame, x, y, out);
        }
    }
}
