/* The new arrangements of the original's music, for an NES cartridge with an MMC5: its two
 * extra square waves only ever add to what the console's own five channels play, so a
 * console that can't be heard playing them still has the whole piece.
 *
 * The tunes are read from the player's ROM when a piece starts; what is ours, and in
 * arrangements.c, is what surrounds them. This is the one place among the rules that uses
 * fractions: a cartridge would hold the finished Score instead. */
#pragma once
#include "rom.h"

enum { SCORE_STEPS = 4096, SCORE_LEVEL = 56 /* where the sample channel rests */ };

/* A finished piece: what every channel does at each step. */
typedef struct {
    uint16_t steps;
    bool loops;
    struct {
        uint8_t volume[SCORE_STEPS]; /* as in register 0, with the tone color */
        uint16_t period[SCORE_STEPS];
    } square[4]; /* the console's two, then the MMC5's */
    uint16_t triangle[SCORE_STEPS]; /* its period, 0 for silence */
    uint8_t noise[SCORE_STEPS], hiss[SCORE_STEPS]; /* its volume and period */
    uint8_t sample[SCORE_STEPS]; /* 0 for none, else its number and speed: see score_sample */
} Score;

/* False if we have no arrangement of that piece. */
bool score_arrange(Score *score, const Rom *rom, int id);

/* The samples: bass notes and drums, all made for this game. */
typedef struct {
    const uint8_t *data;
    uint16_t size;
    uint8_t rate;
} Sample;
Sample score_sample(uint8_t code);

enum { SAMPLES = 9 };
typedef struct { uint16_t at, size; } SamplePlace;
extern const SamplePlace sample_place[SAMPLES];
extern const uint8_t sample_data[]; /* samples.c */
