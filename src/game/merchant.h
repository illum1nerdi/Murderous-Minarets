/* The merchant in his room. In the new game nothing lies on his floor, so that the room is
 * not taken for the screen to buy on, and he trades with a prince who comes close. */
#pragma once
#include "game.h"

enum { MERCHANT_X = 80, MERCHANT_Y = 144, MERCHANT_OLD_X = 56 /* beside the original's cloth */ };

/* Takes the cloth for the goods off the floor of the room he has just entered. */
void merchant_clear_floor(Game *game);

/* In a shop whose floor is clear. */
bool merchant_alone(const Game *game);

/* Whether a merchant alone is in the way of a step: -1, 0 or 1 to the right, and down. */
bool merchant_blocks(const Game *game, int right, int down);

/* In a shop, and close enough to trade: within about a tile of him if he is alone, else anywhere. */
bool merchant_near(const Game *game);

/* The prince stands before the merchant, and so hides him. */
bool merchant_behind(const Game *game);
