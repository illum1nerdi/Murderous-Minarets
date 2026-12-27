/* The coins lying about, worth 1, 5, 10, 25 or 50: what an enemy is good for, and the
 * showers of them. The original knows only the first two. */
#pragma once
#include "rom.h"

struct Game;

enum { COIN_VALUES = 5, FIRST_DEAR_COIN = 10 /* the first that the original doesn't have */ };
extern const uint8_t coin_value[COIN_VALUES];

/* Its place in coin_value. */
int coin_index(int value);

/* What a slain enemy leaves where the original has a 1 (or, if dear, a 5). */
uint8_t coin_of_enemy(const struct Game *game, const Rom *rom, int slot, bool dear);

/* How likely each value is in a shower, against the others. */
typedef uint8_t CoinOdds[COIN_VALUES];
extern const CoinOdds boss_coins;

/* Five to ten coins fly up from a place on the screen and come down where the prince can
 * walk. They take slots from 1 on; all others but the first are cleared. */
void coins_shower(struct Game *game, int x, int y, const CoinOdds odds);

/* The same, from the middle of the boss. */
void coins_from_boss(struct Game *game);

/* A step of a coin from a shower. */
void coins_step(struct Game *game, int slot);

/* Whether any are left. Where the way leads on by itself, they last eight seconds. */
bool coins_lie_about(const struct Game *game);
