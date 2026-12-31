/* What the 16-bit graphics are painted with: for each material a row of colors from dark to
 * light. Shadows lean to violet and lights to a warm white. */
#pragma once
#include <stdint.h>

typedef struct { int count; float color[8][3]; } Ramp;

enum {
    RAMP_STONE, RAMP_GLASS, RAMP_FIRE, RAMP_WOOD, RAMP_BONE, RAMP_IRON, RAMP_MARBLE, RAMP_LEAVES, RAMP_ROCK, RAMP_MOSS, RAMP_GOLD, RAMP_TAN, RAMP_WHITE, RAMP_BLACK, RAMP_SKIN,
    RAMP_RED, RAMP_TEAL, RAMP_VIOLET, RAMP_WATER, RAMP_SILVER, RAMP_GREEN, RAMP_BLUE, RAMP_HALL, RAMP_ICE, RAMP_FROST, RAMP_SLIME, RAMP_BLAZE, RAMP_HIDE, RAMP_BRASS, RAMP_ASH, RAMP_COUNT
};
extern const Ramp ramps[RAMP_COUNT];
extern const float ramp_ink[3]; /* the darkest, for outlines */

static inline float brightness(const float rgb[3]) { return rgb[0] * .3f + rgb[1] * .59f + rgb[2] * .11f; }

/* The color at a level from 0 to 1. */
void ramp_at(const Ramp *ramp, float level, float out[3]);

/* An NES color with less or more of its strength. */
void ramp_tone(uint8_t nes, float strength, float out[3]);

/* A ramp through three NES colors. */
void ramp_from_nes(const uint8_t nes[3], float strength, Ramp *out);

/* Parts of two ramps, and some more of each color. */
void ramp_mix(const Ramp *a, float share, const Ramp *b, float share_b, float red, float green, float blue, Ramp *out);

/* The ramp an NES color of the items belongs to and its level there. NULL for the rest. */
const Ramp *ramp_of(int nes, float *level);
