/* Keyboard and controllers, merged into one set of game buttons. */
#pragma once
#include <SDL3/SDL.h>
#include <stdint.h>

#include "game/buttons.h"

enum { MAX_PADS = 8 };

typedef struct {
    SDL_Gamepad *pads[MAX_PADS];
    SDL_JoystickID used; /* the controller he plays with: the last one touched, or 0 */
    bool keys_used;      /* the keyboard came after it */
    bool on_screen;      /* what the face buttons do; see input_use */
    uint8_t spent;       /* face buttons that do nothing until he lets go */
    bool typing;         /* the keyboard writes: only its arrows count as buttons */
    int turned;          /* a shoulder button, or Q or E: 1 for the next page, -1 for the one before; whoever uses it clears it */
    uint8_t pressed;     /* went down since the last step, so quick taps are never lost */
} Input;

/* Tracks controllers coming and going, and button presses. */
void input_event(Input *input, const SDL_Event *event);

/* In play the left face button is BTN_A, which attacks, and the lower one BTN_B, the shield.
 * On a screen, such as a menu, a map or a shop, the lower one is BTN_A, which confirms, and
 * the right one BTN_B. The places are the same on every controller. A button held while this
 * changes does nothing until it is let go. */
void input_use(Input *input, bool on_screen);

/* What the signs of the buttons should look like. False when that is a guess: Xbox's. */
bool input_style(const Input *input, ButtonStyle *style);

/* Buttons for the next game step. */
uint8_t input_take(Input *input);

/* Whether this event asks for the debug console: the key left of 1, or both shoulder
 * buttons of a controller together. */
bool input_wants_console(const Input *input, const SDL_Event *event);

/* Name of the first connected controller, or NULL. */
const char *input_pad_name(const Input *input);

void input_close(Input *input);
