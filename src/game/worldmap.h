/* The full-screen map of the palace, with a flashing marker where the prince is. */
#pragma once
#include "render.h"

typedef struct {
    int x, y; /* the middle of the marker; x is -1 where the map has no place for it */
} WorldmapSpot;

/* Where a screen of a room lies on the picture. */
WorldmapSpot worldmap_spot(const Map *map, int room, int screen);

/* The clock counts steps since the map was opened. */
void render_worldmap(const Game *game, unsigned clock, uint8_t out[VIEW_H][VIEW_W]);
