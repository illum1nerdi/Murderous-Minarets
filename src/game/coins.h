/* The coins lying about, worth 1, 5, 10, 25 or 50: what an enemy is good for, and the
 * showers of them from bosses and chests. The original knows only the first two, and no
 * showers. */
#pragma once
#include "rom.h"

struct Game;

enum { COIN_VALUES = 5, FIRST_DEAR_COIN = 10 /* the first that the original doesn't have */ };
extern const uint8_t coin_value[COIN_VALUES];

/* Its place in coin_value. */
int coin_index(int value);

/* What a slain enemy leaves where the original has a 1 (or, if dear, a 5). */
uint8_t coin_of_enemy(const struct Game *game, const Rom *rom, int slot, bool dear);

/* The coins of a shower lie apart from the enemies and what those leave. */
enum { SHOWER_MOST = 15 };
typedef struct {
    uint8_t value;    /* 0 where there is none */
    uint8_t x, y;     /* its place on the screen; showers come only where nothing scrolls */
    uint8_t to_x, to_y, flight; /* where it comes down, and the steps until then */
    uint8_t age;
} Coin;

typedef struct {
    uint8_t odds[COIN_VALUES]; /* how likely each value is, against the others */
    uint8_t fewest, most;      /* coins, each number as likely */
    bool alike;                /* one value for all of them */
} Shower;
extern const Shower boss_shower, chest_shower;

/* Coins fly up from a place on the screen and come down where the prince can walk. */
void coins_shower(struct Game *game, int x, int y, const Shower *shower);

/* The same, from the middle of the boss, which is gone then with all it has thrown. */
void coins_from_boss(struct Game *game);

/* Moves a place on the screen to the nearest one where the prince can walk to. */
void coins_ground(const struct Game *game, int *x, int *y);

/* The parts of a step: picking them up, and their flight. */
void coins_touch(struct Game *game);
void coins_move(struct Game *game);

/* Adds to his purse. */
void coins_gain(struct Game *game, int value);

/* Whether any are left. Where the way leads on by itself, they last eight seconds. */
bool coins_lie_about(const struct Game *game);
