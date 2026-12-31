/* Pictures of NES color numbers as one byte for each dot, for the tools that look at them. */
#pragma once
#include "../src/game/colors.h"

#include <stdio.h>

static inline void write_view(const Color *dots, int count, FILE *out) {
    for (int i = 0; i < count; i++) fputc(dots[i] & 63, out);
}
