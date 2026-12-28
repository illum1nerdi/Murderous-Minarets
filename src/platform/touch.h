/* Buttons on the glass of a phone, for its fingers. They stand beside the picture when
 * the phone is held sideways and below it when it is upright. */
#pragma once
#include <SDL3/SDL.h>
#include <stdint.h>

typedef enum { TOUCH_PAD_CROSS, TOUCH_PAD_STICK /* appears where the thumb lands */ } TouchPad;

enum { MAX_FINGERS = 10 };

typedef struct {
    bool on;    /* there is a touch screen to play on */
    bool shown; /* hidden while a controller or a keyboard is used */
    TouchPad pad;
    struct { SDL_FingerID id; int control; float x, y; } finger[MAX_FINGERS]; /* control 0 is a free place */
    SDL_FPoint middle;  /* of the stick, while a thumb is on it */
    uint8_t pressed;    /* went down since the last step */
    bool tapped;        /* the picture was touched; whoever uses it clears it */
    SDL_FPoint tap;     /* where, in pixels */
    bool wants_console; /* likewise */
    float w, h;
    SDL_FRect safe; /* what no camera covers */
} Touch;

void touch_open(Touch *touch, TouchPad pad);

/* Before the events of each picture: how large the window is now. */
void touch_resize(Touch *touch, SDL_Window *window);

void touch_event(Touch *touch, const SDL_Event *event);

/* All fingers up, for when the game loses sight of them. */
void touch_release(Touch *touch);

/* The game buttons under the fingers, for the next step. */
uint8_t touch_take(Touch *touch);

/* The part of the window the picture gets. */
SDL_Rect touch_picture(const Touch *touch);

/* The buttons, and what there is to say over the picture: NULL for nothing. */
void touch_draw(const Touch *touch, SDL_Renderer *renderer, const char *note);
