/* The NES video signal: colors travel as a wave on top of the brightness, and
 * the television has to pull the two apart again. Doing it imperfectly gives the
 * soft edges, color fringes and dot patterns of the real cable. The 16-bit graphics' colors
 * go the same way, as a clean wave like the SNES's. */
#pragma once
#include "screen.h"

/* Dots of the signal for each of the picture's. */
enum { SIGNAL_DOTS = 2 };

/* Rows of the picture are stride apart, and w wide. */
void signal_decode(const Color *view, int stride, int w, SignalQuality quality, unsigned tick, uint32_t *out, int pitch);
