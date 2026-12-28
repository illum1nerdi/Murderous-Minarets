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

static const struct { SDL_GamepadButton pad; uint8_t button; } PAD_BUTTONS[] = {
    { SDL_GAMEPAD_BUTTON_DPAD_UP, BTN_UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, BTN_DOWN },
    { SDL_GAMEPAD_BUTTON_DPAD_LEFT, BTN_LEFT }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, BTN_RIGHT },
    { SDL_GAMEPAD_BUTTON_START, BTN_START }, { SDL_GAMEPAD_BUTTON_BACK, BTN_SELECT },
};

/* These go by their place, not their letter, so they are the same on every controller. */
static const struct { SDL_GamepadButton pad; uint8_t in_play, on_screen; } FACE[] = {
    { SDL_GAMEPAD_BUTTON_SOUTH, BTN_B, BTN_A }, { SDL_GAMEPAD_BUTTON_EAST, 0, BTN_B }, { SDL_GAMEPAD_BUTTON_WEST, BTN_A, 0 },
};

static uint8_t face_button(const Input *input, size_t i) { return input->on_screen ? FACE[i].on_screen : FACE[i].in_play; }

static bool face_held(const Input *input, size_t i) {
    for (int p = 0; p < MAX_PADS; p++)
        if (input->pads[p] && SDL_GetGamepadButton(input->pads[p], FACE[i].pad)) return true;
    return false;
}

void input_use(Input *input, bool on_screen) {
    if (input->on_screen == on_screen) return;
    input->on_screen = on_screen;
    input->pressed &= (uint8_t)~(BTN_A | BTN_B);
    for (size_t i = 0; i < SDL_arraysize(FACE); i++)
        if (face_held(input, i)) input->spent |= (uint8_t)(1 << i);
}

static void uses_pad(Input *input, SDL_JoystickID id) {
    input->used = id;
    input->keys_used = false;
}

bool input_style(const Input *input, ButtonStyle *style) {
    *style = BUTTONS_XBOX;
    if (input->keys_used) {
        *style = BUTTONS_KEYBOARD;
        return true;
    }
    SDL_Gamepad *pad = input->used ? SDL_GetGamepadFromID(input->used) : NULL;
    if (!pad) return false;
    /* SDL knows the kind from the maker's numbers, or from Steam when that stands in between. */
    const SDL_GamepadButtonLabel lower = SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_SOUTH);
    if (lower == SDL_GAMEPAD_BUTTON_LABEL_CROSS) *style = BUTTONS_PLAYSTATION;
    else if (lower == SDL_GAMEPAD_BUTTON_LABEL_B) *style = BUTTONS_SWITCH;
    return true;
}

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
            else if (!input->used) uses_pad(input, event->gdevice.which);
            break;
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        for (int i = 0; i < MAX_PADS; i++) {
            if (!input->pads[i] || SDL_GetGamepadID(input->pads[i]) != event->gdevice.which) continue;
            SDL_CloseGamepad(input->pads[i]);
            input->pads[i] = NULL;
        }
        if (input->used != event->gdevice.which) return;
        input->used = 0;
        for (int i = 0; i < MAX_PADS && !input->used; i++)
            if (input->pads[i]) input->used = SDL_GetGamepadID(input->pads[i]);
    } else if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat && !(event->key.mod & SDL_KMOD_ALT)) {
        for (size_t i = 0; i < key_count(input); i++)
            if (KEYS[i].key == event->key.scancode) {
                input->pressed |= KEYS[i].button;
                input->keys_used = true;
            }
        if (!input->typing && (event->key.scancode == SDL_SCANCODE_Q || event->key.scancode == SDL_SCANCODE_E)) {
            input->turned = event->key.scancode == SDL_SCANCODE_E ? 1 : -1;
            input->keys_used = true;
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        /* Neither a stick at rest nor a trigger, whose rest some controllers misreport. */
        if (event->gaxis.axis < SDL_GAMEPAD_AXIS_LEFT_TRIGGER && SDL_abs(event->gaxis.value) >= 16000) uses_pad(input, event->gaxis.which);
    } else if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        uses_pad(input, event->gbutton.which);
        for (size_t i = 0; i < SDL_arraysize(FACE); i++)
            if (FACE[i].pad == event->gbutton.button) input->pressed |= face_button(input, i);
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
    for (size_t i = 0; i < SDL_arraysize(FACE); i++) {
        if (!face_held(input, i)) input->spent &= (uint8_t)~(1 << i);
        else if (!(input->spent >> i & 1)) held |= face_button(input, i);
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
