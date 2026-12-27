/* The shield he holds up with B, which the original doesn't have. It stops shots from
 * the front and takes the edge off what he runs into there. */
#pragma once
#include "rom.h"

struct Game;

/* Raises or lowers it, by the buttons and where he is; at the start of each step. */
void shield_step(struct Game *game);

/* Whether something at this place in view comes at him from where the shield is. */
bool shield_faces(const struct Game *game, int x, int y);

/* What is left of the damage from there: 20, 40 or 60 of 100 parts less, by the shield. */
int shield_softens(const struct Game *game, int damage);

/* One step in four he stands still under its weight. */
bool shield_slows(struct Game *game);
