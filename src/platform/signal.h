/* The NES video signal: colors travel as a wave on top of the brightness, and
 * the television has to pull the two apart again. Doing it imperfectly gives the
 * soft edges, color fringes and dot patterns of the real cable. */
#pragma once
#include "screen.h"

enum { SIGNAL_W = VIEW_W * 2 };

void signal_decode(uint8_t view[VIEW_H][VIEW_W], SignalQuality quality, unsigned tick, uint32_t *out, int pitch);
