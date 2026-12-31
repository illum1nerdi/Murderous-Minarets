#include "secondmap.h"

#include "areamap.h"
#include "art.h"
#include "dungeonmap.h"
#include "ending.h"
#include "rich_page.h"
#include "worldmap.h"

static bool local(const Game *g) { return in_dungeon(g) ? change_on(g, CHANGE_DUNGEON_MAP) : areamap_there(g); }

bool secondmap_there(const Game *g) { return !ending_fills_view(g) && (local(g) || change_on(g, CHANGE_WORLD_MAP)); }

void render_secondmap(const Game *g, unsigned clock, Color out[VIEW_H][VIEW_W]) {
    if (!local(g)) {
        WorldmapView view;
        worldmap_open(&view, g);
        view.clock = clock;
        render_worldmap(g, &view, out);
        /* It leaves these lines as they were. */
        for (int y = 0; y < TABS_H; y++)
            for (int x = 0; x < VIEW_W; x++) out[y][x] = 0x0F;
    } else if (in_dungeon(g)) {
        render_dungeonmap(g, clock, out);
        draw_dungeon_way(g, clock, out);
    } else {
        render_areamap(g, clock, out);
    }
    if (art_rich(g)) rich_page(out[0], VIEW_W, VIEW_H, VIEW_W, RICH_WEAVE);
}
