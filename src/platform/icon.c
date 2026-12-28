#include "icon.h"

void icon_set(SDL_Window *window) {
#ifdef SDL_PLATFORM_WINDOWS
    (void)window; /* SDL takes it from the program file, which has a drawing for each size */
#else
    static uint32_t dots[ICON_SIZE][ICON_SIZE];
    for (int y = 0; y < ICON_SIZE; y++)
        for (int x = 0; x < ICON_SIZE; x++) dots[y][x] = icon_color[icon_dots[y][x] - 'A'];
    SDL_Surface *icon = SDL_CreateSurfaceFrom(ICON_SIZE, ICON_SIZE, SDL_PIXELFORMAT_ARGB8888, dots, sizeof dots[0]);
    if (icon) SDL_SetWindowIcon(window, icon); /* some systems have no such icon; the game goes on without */
    SDL_DestroySurface(icon);
#endif
}
