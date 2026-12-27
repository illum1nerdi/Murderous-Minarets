/* The new sprites, one letter per pixel. art.c says what the letters mean. */
#pragma once

enum { ART_ROW = 17, BIG_ART = 24, SHIELD_ART_W = 12, SHIELD_ART_H = 14 };

extern const char heart_art[16][ART_ROW];
extern const char heart_ring_art[16][ART_ROW];     /* the hidden heart */
extern const char bell_art[16][ART_ROW];           /* a tower's bell */
extern const char coin_art[2][4][16][ART_ROW];     /* worth one, worth five; spinning */
extern const char chest_art[16][ART_ROW];
extern const char dear_coin_art[2][4][16][ART_ROW]; /* worth 10, worth 25 */
extern const char big_coin_art[4][BIG_ART][BIG_ART + 1]; /* worth 50 */
extern const char smoke_art[4][16][ART_ROW];        /* a slain enemy's */
extern const char mace_art[2][16][ART_ROW];         /* the Magic Mace */
extern const char flame_art[4][16][ART_ROW];        /* the Fire Magic's */
extern const char sword_art[4][8][16][ART_ROW];    /* by sword_kind and Facing - 1 */
/* Bronze, lion and king's, as he faces right, up, down, up and right, down and right. */
extern const char shield_art[3][5][SHIELD_ART_H][SHIELD_ART_W + 1];
