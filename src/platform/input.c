#include "input.h"

#include "game/game.h"

static const struct { SDL_Scancode key; uint8_t button; } KEYS[] = {
    { SDL_SCANCODE_UP, BTN_UP }, { SDL_SCANCODE_DOWN, BTN_DOWN }, { SDL_SCANCODE_LEFT, BTN_LEFT },
    { SDL_SCANCODE_RIGHT, BTN_RIGHT }, { SDL_SCANCODE_W, BTN_UP }, { SDL_SCANCODE_S, BTN_DOWN },
    { SDL_SCANCODE_A, BTN_LEFT }, { SDL_SCANCODE_D, BTN_RIGHT }, { SDL_SCANCODE_Z, BTN_A },
    { SDL_SCANCODE_SPACE, BTN_A }, { SDL_SCANCODE_X, BTN_B }, { SDL_SCANCODE_RETURN, BTN_START },
    { SDL_SCANCODE_BACKSPACE, BTN_SELECT }, { SDL_SCANCODE_M, BTN_SELECT },
};

enum { ARROWS = 4 }; /* they come first */

static size_t key_count(const Input *input) { return input->typing ? ARROWS : SDL_arraysize(KEYS); }

/* Buttons go by position, so the bottom face button attacks on every controller. */
static const struct { SDL_GamepadButton pad; uint8_t button; } PAD_BUTTONS[] = {
    { SDL_GAMEPAD_BUTTON_DPAD_UP, BTN_UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, BTN_DOWN },
    { SDL_GAMEPAD_BUTTON_DPAD_LEFT, BTN_LEFT }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, BTN_RIGHT },
    { SDL_GAMEPAD_BUTTON_SOUTH, BTN_A }, { SDL_GAMEPAD_BUTTON_WEST, BTN_A }, { SDL_GAMEPAD_BUTTON_EAST, BTN_B },
    { SDL_GAMEPAD_BUTTON_START, BTN_START }, { SDL_GAMEPAD_BUTTON_BACK, BTN_SELECT },
};

static uint8_t stick(SDL_Gamepad *pad) {
    const float x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f;
    const float y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;
    if (x * x + y * y < 0.35f * 0.35f) return 0;
    /* Eight equal directions: an axis counts once it passes sin(22.5 degrees). */
    const float limit = 0.3827f * SDL_sqrtf(x * x + y * y);
    return (uint8_t)((x > limit ? BTN_RIGHT : x < -limit ? BTN_LEFT : 0) | (y > limit ? BTN_DOWN : y < -limit ? BTN_UP : 0));
}

void input_event(Input *input, const SDL_Event *event) {
    if (event->type == SDL_EVENT_GAMEPAD_ADDED) {
        for (int i = 0; i < MAX_PADS; i++) {
            if (input->pads[i]) continue;
            input->pads[i] = SDL_OpenGamepad(event->gdevice.which);
            if (!input->pads[i]) SDL_Log("Could not open controller: %s", SDL_GetError());
            break;
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        for (int i = 0; i < MAX_PADS; i++) {
            if (!input->pads[i] || SDL_GetGamepadID(input->pads[i]) != event->gdevice.which) continue;
            SDL_CloseGamepad(input->pads[i]);
            input->pads[i] = NULL;
        }
    } else if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat && !(event->key.mod & SDL_KMOD_ALT)) {
        for (size_t i = 0; i < key_count(input); i++)
            if (KEYS[i].key == event->key.scancode) input->pressed |= KEYS[i].button;
        if (!input->typing && event->key.scancode == SDL_SCANCODE_Q) input->turned = -1;
        if (!input->typing && event->key.scancode == SDL_SCANCODE_E) input->turned = 1;
    } else if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        for (size_t i = 0; i < SDL_arraysize(PAD_BUTTONS); i++)
            if (PAD_BUTTONS[i].pad == event->gbutton.button) input->pressed |= PAD_BUTTONS[i].button;
        if (event->gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) input->turned = -1;
        if (event->gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) input->turned = 1;
    }
}

uint8_t input_take(Input *input) {
    uint8_t held = input->pressed;
    input->pressed = 0;
    if (!(SDL_GetModState() & SDL_KMOD_ALT)) {
        const bool *keys = SDL_GetKeyboardState(NULL);
        for (size_t i = 0; i < key_count(input); i++)
            if (keys[KEYS[i].key]) held |= KEYS[i].button;
    }
    for (int p = 0; p < MAX_PADS; p++) {
        if (!input->pads[p]) continue;
        for (size_t i = 0; i < SDL_arraysize(PAD_BUTTONS); i++)
            if (SDL_GetGamepadButton(input->pads[p], PAD_BUTTONS[i].pad)) held |= PAD_BUTTONS[i].button;
        held |= stick(input->pads[p]);
    }
    if ((held & (BTN_LEFT | BTN_RIGHT)) == (BTN_LEFT | BTN_RIGHT)) held &= (uint8_t)~(BTN_LEFT | BTN_RIGHT);
    if ((held & (BTN_UP | BTN_DOWN)) == (BTN_UP | BTN_DOWN)) held &= (uint8_t)~(BTN_UP | BTN_DOWN);
    return held;
}

bool input_wants_console(const Input *input, const SDL_Event *event) {
    if (event->type == SDL_EVENT_KEY_DOWN) return !event->key.repeat && event->key.scancode == SDL_SCANCODE_GRAVE;
    if (event->type != SDL_EVENT_GAMEPAD_BUTTON_DOWN) return false;
    const SDL_GamepadButton button = (SDL_GamepadButton)event->gbutton.button;
    if (button != SDL_GAMEPAD_BUTTON_LEFT_SHOULDER && button != SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) return false;
    for (int i = 0; i < MAX_PADS; i++) {
        SDL_Gamepad *pad = input->pads[i];
        if (pad && SDL_GetGamepadID(pad) == event->gbutton.which)
            return SDL_GetGamepadButton(pad, button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER ? SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER : SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    }
    return false;
}

const char *input_pad_name(const Input *input) {
    for (int i = 0; i < MAX_PADS; i++)
        if (input->pads[i]) return SDL_GetGamepadName(input->pads[i]);
    return NULL;
}

void input_close(Input *input) {
    for (int i = 0; i < MAX_PADS; i++)
        if (input->pads[i]) SDL_CloseGamepad(input->pads[i]);
}
