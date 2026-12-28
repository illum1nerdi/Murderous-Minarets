/* Keyboard and controllers, merged into one set of game buttons. */
#pragma once
#include <SDL3/SDL.h>
#include <stdint.h>

enum { MAX_PADS = 8 };

typedef struct {
    SDL_Gamepad *pads[MAX_PADS];
    bool typing;     /* the keyboard writes: only its arrows count as buttons */
    int turned;      /* a shoulder button, or Q or E: 1 for the next page, -1 for the one before; whoever uses it clears it */
    uint8_t pressed; /* went down since the last step, so quick taps are never lost */
} Input;

/* Tracks controllers coming and going, and button presses. */
void input_event(Input *input, const SDL_Event *event);

/* Buttons for the next game step. */
uint8_t input_take(Input *input);

/* Whether this event asks for the debug console: the key left of 1, or both shoulder
 * buttons of a controller together. */
bool input_wants_console(const Input *input, const SDL_Event *event);

/* Name of the first connected controller, or NULL. */
const char *input_pad_name(const Input *input);

void input_close(Input *input);
