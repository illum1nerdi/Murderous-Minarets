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

/* Enemies with at least this much health, and less than the next class, leave these. */
enum { DROP_CLASSES = 6, HEARTS_MOST = 3 };
typedef struct {
    uint8_t health, coins[COIN_VALUES], hearts[HEARTS_MOST];
} DropClass;
extern const DropClass drop_class[DROP_CLASSES];

/* Roll the coin, or the drop of one to three hearts, that the enemy in this slot leaves, by
 * the health it had when he met it. */
uint8_t coin_of_enemy(const struct Game *game, int slot, int health);
uint8_t heart_of_enemy(const struct Game *game, int slot, int health);

/* How likely the prince's enemies leave hearts and not a coin, in percent: more, the less of his
 * most health he has left. And the roll for the one in this slot, which no earlier roll changes. */
int heart_chance(const struct Game *game);
bool leaves_heart(const struct Game *game, int slot);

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
bool coins_boss_place(const struct Game *game, int *x, int *y);
void coins_from_boss(struct Game *game);

/* Moves a place on the screen to the nearest one where the prince can walk to. */
void coins_ground(const struct Game *game, int *x, int *y);

/* The parts of a step: picking them up, once they have come down, and their flight. */
void coins_touch(struct Game *game);
void coins_move(struct Game *game);

/* Adds a coin to his purse, which is heard. */
void coins_gain(struct Game *game, int value);

/* Whether any are left. Where the way leads on by itself, they last eight seconds. */
bool coins_lie_about(const struct Game *game);
