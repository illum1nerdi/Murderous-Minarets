/* Keyboard and controllers, merged into one set of game buttons. */
#pragma once
#include <SDL3/SDL.h>
#include <stdint.h>

#include "bindings.h"

enum { MAX_PADS = 8 };

typedef struct {
    SDL_Gamepad *pads[MAX_PADS];
    Controls controls;   /* see input_begin */
    PadChoice choice;
    SDL_JoystickID used; /* the controller he plays with: the last one touched, or 0 */
    bool keys_used;      /* the keyboard came after it */
    bool letters;        /* the system says the letter on a button, not its place, as Android does */
    bool on_screen;      /* what some buttons do; see input_use */
    Uint32 spent;        /* codes of buttons that do nothing until he lets go, a bit each */
    bool spent_key[SDL_SCANCODE_COUNT];
    uint8_t trigger_down; /* a bit for each */
    bool typing;         /* the keyboard writes: only its arrows count as buttons */
    int turned;          /* 1 for the next page, -1 for the one before; whoever uses it clears it */
    bool checks;         /* he asks for updates, on a screen; likewise */
    bool looks;          /* he asks for the next graphics, anywhere; likewise */
    uint8_t pressed;     /* went down since the last step, so quick taps are never lost */
    bool waiting;        /* for the button or key he chooses; until then none does anything */
    ControlSide wanted;
    uint16_t chosen;     /* it, or 0 */
    bool refused;        /* Escape instead */
} Input;

/* With the usual buttons and keys. */
void input_begin(Input *input);

/* Tracks controllers coming and going, and button presses. */
void input_event(Input *input, const SDL_Event *event);

/* With the usual buttons, in play the left face button is BTN_A, which attacks, and the lower one BTN_B, the shield.
 * On a screen, such as a menu, a map or a shop, the lower one is BTN_A, which confirms, and
 * the right one BTN_B. The places are the same on every controller. A button held while this
 * changes does nothing until it is let go. */
void input_use(Input *input, bool on_screen);

/* After a change to the controls: what is held does nothing more until it is let go. */
void input_changed(Input *input);

/* The next button or key on that side is his choice, and goes to chosen. Then, or to give
 * up, input_wait_end. */
void input_wait(Input *input, ControlSide side);
void input_wait_end(Input *input);

/* What the buttons should look like. False when that is a guess: Xbox's. */
bool input_style(const Input *input, ButtonStyle *style);

/* The same, of the controller alone. */
ButtonStyle input_pad_style(const Input *input);

/* The faces for buttons_show. */
void input_faces(const Input *input, ButtonStyle style, ButtonFace face[SIGNS]);

/* Buttons for the next game step. */
uint8_t input_take(Input *input);

/* Whether this event asks for the debug console: the key left of 1, or both shoulder
 * buttons of a controller together, unless he chose one of them for something else. */
bool input_wants_console(const Input *input, const SDL_Event *event);

/* Name of the first connected controller, or NULL. */
const char *input_pad_name(const Input *input);

void input_close(Input *input);
