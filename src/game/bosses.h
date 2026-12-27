/* The creatures that guard the bells, and those of the Final Tower. Each is made of
 * many parts, all in slots from 0 on, which share the first one's health. */
#pragma once
#include "rom.h"

struct Game;

enum { BOSS_PARTS = 18 };

typedef struct {
    uint8_t home_x[BOSS_PARTS], home_y[BOSS_PARTS]; /* where each part belongs; */
    int8_t swing_x, swing_y;                        /* some circle around it */
    uint8_t step, phase; /* place in the kind's list of moves */
    uint8_t twinkle;
} Boss;

/* The rooms at the tops of the seven towers. */
static inline bool is_bell_room(int room) { return room >= 0x0F && room <= 0x15; }

bool is_boss(int type);
bool is_boss_shot(int type);

/* Once the parts are at their starting places. */
void boss_enter(struct Game *game);

/* Moves all parts, given the kind in slot 0. */
void boss_move(struct Game *game, const Rom *rom);

/* One of the things it throws. */
void boss_shot_move(struct Game *game, const Rom *rom, int slot);
