/* The pedestal that Splendor stands in, one letter per pixel. art_pedestal says what they mean. */
#pragma once

enum { PEDESTAL_ART = 40, SPARKLE_ART = 7 };

extern const char pedestal_art[2][PEDESTAL_ART][PEDESTAL_ART + 1]; /* empty, and with the sword */
extern const char sparkle_art[3][SPARKLE_ART][SPARKLE_ART + 1];    /* growing */
