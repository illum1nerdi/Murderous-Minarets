/* The seven bells: beating a boss, taking its bell, and burning it at the Holy Flame. */
#pragma once
#include "render.h"

/* What is going on; all else waits, except while the bell hangs there. */
typedef enum {
    BELL_NONE,
    BELL_FLASHES, /* the boss is beaten */
    BELL_HANGS,   /* ready to be taken */
    BELL_HELD,    /* he holds it up */
    BELL_OFFERED, /* it lies in the flame, */
    BELL_BURNS    /* and burns */
} BellScene;

int bells_taken(const Game *game);
int bells_burned(const Game *game);

/* A bit for each bell as the status bar shows them, the first tower's lowest. A bell that he
 * took again takes the place of one still missing. */
uint8_t bells_shown(const Game *game);
uint8_t bells_shown_burned(const Game *game);

/* The tower whose bell hangs in this room, counted from 0, or -1. */
int bell_tower(int room);

/* Whether the way into this tower is closed: its bell is taken, and so is the heart its boss left. */
bool tower_shut(const Game *game, int tower);

/* Closes the towers without a bell, and opens the gate once all are burned. */
void bells_change_room(Game *game, const Rom *rom);

/* The heart that a beaten boss left and he has not taken yet, when he comes back for it. */
void bells_place_heart(Game *game, const Rom *rom);

/* Starts a scene if it is time for one, and says whether it did. */
bool bells_watch(Game *game);

/* The prince steps into the flame. */
void bells_offer(Game *game);

/* Whether a scene is on, which this then carries on. */
bool bells_hold(Game *game, const Rom *rom);

void render_burning(const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);
