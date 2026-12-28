/* Buttons on the glass of a phone, for its fingers. They stand beside the picture when
 * the phone is held sideways and below it when it is upright. */
#pragma once
#include <SDL3/SDL.h>
#include <stdint.h>

enum { MAX_FINGERS = 10 };

typedef struct {
    bool on;    /* there is a touch screen to play on */
    bool shown; /* not while there is a controller */
    bool controller, played; /* one is connected, and has been played with */
    struct { SDL_FingerID id; int control; float x, y; } finger[MAX_FINGERS]; /* control 0 is a free place */
    SDL_FPoint middle;  /* of the stick, which appears where the thumb lands */
    uint8_t pressed;    /* went down since the last step */
    bool tapped;        /* the picture was touched; whoever uses it clears it */
    SDL_FPoint tap;     /* where, in pixels */
    bool wants_console; /* likewise */
    float w, h;
    SDL_FRect safe; /* what no camera covers */
} Touch;

void touch_open(Touch *touch);

/* Before the events of each picture: how large the window is now. */
void touch_resize(Touch *touch, SDL_Window *window);

/* Whether a controller is connected; asked for each picture. The buttons go away when one
 * comes. Some phones report a controller that is not there, so until it has been played
 * with, a touch brings them back. */
void touch_controller(Touch *touch, bool connected);

void touch_event(Touch *touch, const SDL_Event *event);

/* All fingers up, for when the game loses sight of them. */
void touch_release(Touch *touch);

/* The game buttons under the fingers, for the next step. */
uint8_t touch_take(Touch *touch);

/* The part of the window the picture gets. */
SDL_Rect touch_picture(const Touch *touch);

/* From here to the right, in pixels, the buttons lie over the upper corner of a wide picture. */
float touch_corner(const Touch *touch);

/* The buttons, and what there is to say over the picture: NULL for nothing. */
void touch_draw(const Touch *touch, SDL_Renderer *renderer, const char *note);
