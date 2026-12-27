/* The new sprites, one letter per pixel. art.c says what the letters mean. */
#pragma once

enum { ART_ROW = 17 };

extern const char heart_art[16][ART_ROW];
extern const char heart_ring_art[16][ART_ROW];     /* the hidden heart */
extern const char coin_art[2][4][16][ART_ROW];     /* worth one, worth five; spinning */
extern const char sword_art[4][8][16][ART_ROW];    /* by sword_kind and Facing - 1 */
