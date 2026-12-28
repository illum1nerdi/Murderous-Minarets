/* Puts the game's picture on the window, as a CRT television or as plain pixels. */
#pragma once
#include "game/options.h"

#include <SDL3/SDL.h>

typedef struct {
    bool crt;
    SignalQuality signal;
} ScreenSettings;

#define SCREEN_DEFAULTS ((ScreenSettings){ .crt = true, .signal = SIGNAL_RCA })

typedef struct {
    ScreenSettings settings;
    SDL_Renderer *renderer;
    SDL_Texture *plain, *signal, *glow, *glass;
    int glass_w, glass_h;
    SDL_FRect area; /* where the last picture went, in pixels */
    SDL_Rect within; /* the part of the window it gets, in pixels; no width for all of it */
} Screen;

bool screen_open(Screen *screen, SDL_Renderer *renderer);
void screen_close(Screen *screen);

/* Draws a picture of NES color numbers. The tick picks the color carrier's phase,
 * which shifts from one picture to the next. Brightness runs from 0 to 1. */
void screen_draw(Screen *screen, uint8_t view[VIEW_H][VIEW_W], unsigned tick, float brightness);
