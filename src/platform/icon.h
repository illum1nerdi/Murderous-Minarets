/* The window's icon, for systems where the program file does not carry one. */
#ifndef PLATFORM_ICON_H
#define PLATFORM_ICON_H

#include <SDL3/SDL.h>
#include <stdint.h>

#define ICON_SIZE 64

extern const uint32_t icon_color[];
extern const char icon_dots[ICON_SIZE][ICON_SIZE + 1]; /* 'A' is the first color */

void icon_set(SDL_Window *window);

#endif
