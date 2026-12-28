/* The full-screen map of the palace, which scrolls up and down, with a flashing marker where the prince is. */
#pragma once
#include "render.h"

typedef struct {
    int x, y; /* in the whole picture: the middle of the marker; x is -1 where the map has no place for it */
} WorldmapSpot;

/* The lines at the top that belong to the pause screen's row of buttons. */
enum { TABS_H = 24 };

/* Where a screen of a room lies on the picture. */
WorldmapSpot worldmap_spot(const Map *map, int room, int screen);

/* Letters, digits, ', - and the signs of buttons.h in the map's white lettering, 8x8 each, on black. */
void worldmap_text(const char *text, int x, int y, uint8_t out[VIEW_H][VIEW_W]);

/* The map while it is open. */
typedef struct {
    int scroll;     /* the first line of the picture under the panel */
    unsigned clock; /* steps since it was opened */
} WorldmapView;

/* Opens it with the prince in the middle of the screen. */
void worldmap_open(WorldmapView *view, const Game *game);

/* One step: up and down scroll. */
void worldmap_step(WorldmapView *view, uint8_t buttons);

/* What the place he is in is called. */
const char *worldmap_area(const Game *game);

void render_worldmap(const Game *game, const WorldmapView *view, uint8_t out[VIEW_H][VIEW_W]);
