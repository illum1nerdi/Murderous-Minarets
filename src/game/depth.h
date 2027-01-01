/* Where things stand on the floor, which the original doesn't ask. There he is hit by what touches
 * his lower half on the screen, also by the upper half of a tall creature he stands behind. Here
 * only what stands on the same spot of the floor as he does can hit him, or be hit by his sword.
 *
 * Each creature has a footprint: its lowest sprite, or the two lowest rows of a boss. One that
 * bounces or rises on the spot has a height besides, and its footprint stays on the floor. Creatures that
 * fly about without a place on the floor count as being where they are drawn. */
#pragma once
#include "enemies.h"

/* How high off the floor something may be and still touch him, and his sword. He is 32 dots tall, and what
 * only brushes his helmet misses. */
enum { DEPTH_HEAD = 24, DEPTH_SWORD = 16 };

/* How far a sprite is above its place on the floor. */
int depth_height(const struct Game *game, const Enemy *enemy);

/* Whether it is part of the footprint. */
bool depth_solid(const struct Game *game, const Enemy *enemy);

/* The line of the view that the creature stands on. Whoever has the greater one is in front. All parts of
 * one creature have the same. */
int depth_foot(const struct Game *game, const Enemy *enemy);

/* Whether it needs a shadow to show where it will come down. */
bool depth_has_shadow(const struct Game *game, const Enemy *enemy);
