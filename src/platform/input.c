#include "input.h"

#include "game/game.h"

/* A trigger counts as pressed from here on. At rest some controllers report half of the way. */
enum { TRIGGER_DOWN = 20000, STICK_MOVED = 16000 };

/* What an action is to the game, which has fewer buttons than he does. */
static uint8_t button_of(const Input *input, int action) {
    static const uint8_t button[ACTION_COUNT] = {
        [ACT_UP] = BTN_UP, [ACT_DOWN] = BTN_DOWN, [ACT_LEFT] = BTN_LEFT, [ACT_RIGHT] = BTN_RIGHT,
        [ACT_ATTACK] = BTN_A, [ACT_SHIELD] = BTN_B, [ACT_CONFIRM] = BTN_A, [ACT_BACK] = BTN_B, [ACT_PAUSE] = BTN_START, [ACT_MAP] = BTN_SELECT,
    };
    if (action == ACT_ATTACK || action == ACT_SHIELD) return input->on_screen ? 0 : button[action];
    if (action == ACT_CONFIRM || action == ACT_BACK) return input->on_screen ? button[action] : 0;
    return button[action];
}

void input_begin(Input *input) {
    *input = (Input){ 0 };
#ifdef SDL_PLATFORM_ANDROID
    input->letters = true;
#endif
    for (int side = 0; side < CONTROL_SIDES; side++) controls_usual(&input->controls, (ControlSide)side);
}

/* ---- controllers ---- */

/* Android says which letter was pressed, and SDL takes that for its place on an Xbox
 * controller. On one with Nintendo's letters, such as a Retroid in its Retro style, A is on the
 * right and X at the top. Those that SDL knows to be Nintendo's it gets right by itself. */
static bool goes_by_letter(const Input *input, SDL_Gamepad *pad) {
    return input->letters && input->choice == PAD_NINTENDO && SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_SOUTH) == SDL_GAMEPAD_BUTTON_LABEL_A;
}

/* From a place to what SDL calls it, and back. */
static int other_name(bool by_letter, int button) {
    if (!by_letter) return button;
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return SDL_GAMEPAD_BUTTON_EAST;
    case SDL_GAMEPAD_BUTTON_EAST: return SDL_GAMEPAD_BUTTON_SOUTH;
    case SDL_GAMEPAD_BUTTON_WEST: return SDL_GAMEPAD_BUTTON_NORTH;
    case SDL_GAMEPAD_BUTTON_NORTH: return SDL_GAMEPAD_BUTTON_WEST;
    default: return button;
    }
}

static bool pad_has(SDL_Gamepad *pad, bool by_letter, uint16_t code) {
    if (code >= PAD_TRIGGERS) return SDL_GamepadHasAxis(pad, (SDL_GamepadAxis)(SDL_GAMEPAD_AXIS_LEFT_TRIGGER + code - PAD_TRIGGERS));
    return SDL_GamepadHasButton(pad, (SDL_GamepadButton)other_name(by_letter, code - 1));
}

/* A controller without all the buttons he chose, perhaps on another one, has the usual ones. */
static const Controls *controls_for(const Input *input, SDL_Gamepad *pad) {
    static Controls usual;
    const bool by_letter = goes_by_letter(input, pad);
    controls_usual(&usual, ON_PAD);
    for (int action = 0; action < ACTION_COUNT; action++) {
        const uint16_t code = input->controls.code[ON_PAD][action][0];
        if (code != usual.code[ON_PAD][action][0] && !pad_has(pad, by_letter, code)) return &usual;
    }
    return &input->controls;
}

/* A bit for each code that is down. */
static Uint32 pad_down(const Input *input, SDL_Gamepad *pad) {
    const bool by_letter = goes_by_letter(input, pad);
    Uint32 down = 0;
    for (int button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; button++)
        if (SDL_GetGamepadButton(pad, (SDL_GamepadButton)other_name(by_letter, button))) down |= 1u << PAD_CODE(button);
    for (int i = 0; i < 2; i++)
        if (SDL_GetGamepadAxis(pad, (SDL_GamepadAxis)(SDL_GAMEPAD_AXIS_LEFT_TRIGGER + i)) >= TRIGGER_DOWN) down |= 1u << (PAD_TRIGGERS + i);
    return down;
}

static Uint32 all_down(const Input *input) {
    Uint32 down = 0;
    for (int p = 0; p < MAX_PADS; p++)
        if (input->pads[p]) down |= pad_down(input, input->pads[p]);
    return down;
}

static void uses_pad(Input *input, SDL_JoystickID id) {
    input->used = id;
    input->keys_used = false;
}

/* The game buttons of a code, and the pages it turns. */
static uint8_t buttons_of(const Input *input, const Controls *controls, ControlSide side, uint16_t code, int *turned) {
    uint8_t buttons = 0;
    for (int action = 0; action < ACTION_COUNT; action++)
        for (int i = 0; i < CODES; i++) {
            if (controls->code[side][action][i] != code) continue;
            buttons |= button_of(input, action);
            if (action == ACT_PAGE_LEFT) *turned = -1;
            if (action == ACT_PAGE_RIGHT) *turned = 1;
        }
    return buttons;
}

/* Pressing the right stick in, unless he chose that for an action. */
static bool is_look(const Controls *controls, uint16_t code) {
    if (code != PAD_CODE(SDL_GAMEPAD_BUTTON_RIGHT_STICK) || code == controls_check(controls, ON_PAD)) return false;
    for (int action = 0; action < ACTION_COUNT; action++)
        for (int i = 0; i < CODES; i++)
            if (controls->code[ON_PAD][action][i] == code) return false;
    return true;
}

static void pad_pressed(Input *input, SDL_JoystickID id, uint16_t code) {
    uses_pad(input, id);
    if (input->waiting) {
        if (input->wanted == ON_PAD && !input->chosen && code != PAD_CODE(SDL_GAMEPAD_BUTTON_GUIDE)) input->chosen = code;
        return;
    }
    SDL_Gamepad *pad = SDL_GetGamepadFromID(id);
    if (!pad) return;
    const Controls *controls = controls_for(input, pad);
    input->pressed |= buttons_of(input, controls, ON_PAD, code, &input->turned);
    if (input->on_screen && code == controls_check(controls, ON_PAD)) input->checks = true;
    if (is_look(controls, code)) input->looks = true;
}

/* ---- changes ---- */

static void spend(Input *input) {
    input->spent |= all_down(input);
    const bool *keys = SDL_GetKeyboardState(NULL);
    for (int key = 0; key < SDL_SCANCODE_COUNT; key++) input->spent_key[key] |= keys[key];
}

/* Only those whose meaning changes: a direction he holds goes on. */
void input_use(Input *input, bool on_screen) {
    if (input->on_screen == on_screen) return;
    input->on_screen = on_screen;
    input->pressed &= (uint8_t)~(BTN_A | BTN_B);
    const bool *keys = SDL_GetKeyboardState(NULL);
    for (int action = ACT_ATTACK; action <= ACT_BACK; action++) {
        for (int p = 0; p < MAX_PADS; p++)
            if (input->pads[p]) input->spent |= pad_down(input, input->pads[p]) & 1u << controls_for(input, input->pads[p])->code[ON_PAD][action][0];
        for (int i = 0; i < CODES; i++) {
            const uint16_t key = input->controls.code[ON_KEYS][action][i];
            input->spent_key[key] |= keys[key];
        }
    }
}

void input_changed(Input *input) {
    input->pressed = 0;
    input->turned = 0;
    input->checks = false;
    input->looks = false;
    spend(input);
}

void input_wait(Input *input, ControlSide side) {
    input->waiting = true;
    input->wanted = side;
    input->chosen = 0;
    input->refused = false;
}

void input_wait_end(Input *input) {
    input->waiting = false;
    input_changed(input);
}

/* ---- what they look like ---- */

ButtonStyle input_pad_style(const Input *input) {
    static const ButtonStyle chosen[PAD_CHOICES] = { [PAD_XBOX] = BUTTONS_XBOX, [PAD_PLAYSTATION] = BUTTONS_PLAYSTATION, [PAD_NINTENDO] = BUTTONS_SWITCH };
    if (input->choice != PAD_AUTO) return chosen[input->choice];
    /* SDL knows the kind from the maker's numbers, or from Steam when that stands in between. */
    SDL_Gamepad *pad = input->used ? SDL_GetGamepadFromID(input->used) : NULL;
    const SDL_GamepadButtonLabel lower = pad ? SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_SOUTH) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
    return lower == SDL_GAMEPAD_BUTTON_LABEL_CROSS ? BUTTONS_PLAYSTATION : lower == SDL_GAMEPAD_BUTTON_LABEL_B ? BUTTONS_SWITCH : BUTTONS_XBOX;
}

bool input_style(const Input *input, ButtonStyle *style) {
    *style = input->keys_used ? BUTTONS_KEYBOARD : input_pad_style(input);
    return input->keys_used || (input->used && SDL_GetGamepadFromID(input->used));
}

void input_faces(const Input *input, ButtonStyle style, ButtonFace face[SIGNS]) {
    static const Action action[] = { ACT_CONFIRM, ACT_BACK, ACT_ATTACK, ACT_SHIELD, ACT_MAP, ACT_PAUSE }; /* as in buttons.h */
    SDL_Gamepad *pad = input->used ? SDL_GetGamepadFromID(input->used) : NULL;
    const Controls *controls = pad ? controls_for(input, pad) : &input->controls;
    for (int i = 0; i < (int)SDL_arraysize(action); i++)
        face[i] = style == BUTTONS_KEYBOARD ? key_face(input->controls.code[ON_KEYS][action[i]][0]) : pad_face(controls->code[ON_PAD][action[i]][0], style);
    face[SDL_arraysize(action)] = style == BUTTONS_KEYBOARD ? key_face(controls_check(&input->controls, ON_KEYS)) : pad_face(controls_check(controls, ON_PAD), style);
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
        const SDL_Scancode key = event->key.scancode;
        if (input->waiting) {
            if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK) input->refused = true;
            else if (input->wanted == ON_KEYS && !input->chosen && key_may_bind(key)) input->chosen = (uint16_t)key;
            return;
        }
        if (input->typing) return;
        int turned = 0;
        const uint8_t buttons = buttons_of(input, &input->controls, ON_KEYS, (uint16_t)key, &turned);
        input->pressed |= buttons;
        if (turned) input->turned = turned;
        const bool checks = input->on_screen && key == controls_check(&input->controls, ON_KEYS);
        if (checks) input->checks = true;
        if (buttons || turned || checks) input->keys_used = true;
    } else if (event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        const int trigger = event->gaxis.axis - SDL_GAMEPAD_AXIS_LEFT_TRIGGER;
        if (trigger < 0) {
            if (SDL_abs(event->gaxis.value) >= STICK_MOVED) uses_pad(input, event->gaxis.which); /* not one at rest */
        } else if (event->gaxis.value < TRIGGER_DOWN) {
            input->trigger_down &= (uint8_t)~(1 << trigger);
        } else if (!(input->trigger_down >> trigger & 1)) {
            input->trigger_down |= (uint8_t)(1 << trigger);
            pad_pressed(input, event->gaxis.which, (uint16_t)(PAD_TRIGGERS + trigger));
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        SDL_Gamepad *pad = SDL_GetGamepadFromID(event->gbutton.which);
        if (pad) pad_pressed(input, event->gbutton.which, PAD_CODE(other_name(goes_by_letter(input, pad), event->gbutton.button)));
    }
}

/* While he writes, the arrows still move the highlight. */
static uint8_t arrows(const bool *keys) {
    return (uint8_t)((keys[SDL_SCANCODE_UP] ? BTN_UP : 0) | (keys[SDL_SCANCODE_DOWN] ? BTN_DOWN : 0) | (keys[SDL_SCANCODE_LEFT] ? BTN_LEFT : 0) | (keys[SDL_SCANCODE_RIGHT] ? BTN_RIGHT : 0));
}

uint8_t input_take(Input *input) {
    uint8_t held = input->pressed;
    int turned; /* only when it is pressed, not while it is held */
    input->pressed = 0;
    if (input->waiting) return 0;
    const bool *keys = SDL_GetKeyboardState(NULL);
    for (int key = 0; key < SDL_SCANCODE_COUNT; key++) input->spent_key[key] &= keys[key];
    if (input->typing) held |= arrows(keys);
    else if (!(SDL_GetModState() & SDL_KMOD_ALT))
        for (int key = 1; key < SDL_SCANCODE_COUNT; key++)
            if (keys[key] && !input->spent_key[key]) held |= buttons_of(input, &input->controls, ON_KEYS, (uint16_t)key, &turned);
    input->spent &= all_down(input);
    for (int p = 0; p < MAX_PADS; p++) {
        if (!input->pads[p]) continue;
        const Uint32 down = pad_down(input, input->pads[p]) & ~input->spent;
        const Controls *controls = controls_for(input, input->pads[p]);
        for (int code = 1; code < PAD_CODES; code++)
            if (down >> code & 1) held |= buttons_of(input, controls, ON_PAD, (uint16_t)code, &turned);
        held |= stick(input->pads[p]);
    }
    if ((held & (BTN_LEFT | BTN_RIGHT)) == (BTN_LEFT | BTN_RIGHT)) held &= (uint8_t)~(BTN_LEFT | BTN_RIGHT);
    if ((held & (BTN_UP | BTN_DOWN)) == (BTN_UP | BTN_DOWN)) held &= (uint8_t)~(BTN_UP | BTN_DOWN);
    return held;
}

bool input_wants_console(const Input *input, const SDL_Event *event) {
    if (input->waiting) return false;
    if (event->type == SDL_EVENT_KEY_DOWN) return !event->key.repeat && event->key.scancode == SDL_SCANCODE_GRAVE;
    if (event->type != SDL_EVENT_GAMEPAD_BUTTON_DOWN) return false;
    const SDL_GamepadButton button = (SDL_GamepadButton)event->gbutton.button, left = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, right = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
    if (button != left && button != right) return false;
    for (int action = 0; action < ACTION_COUNT; action++)
        for (int i = 0; i < CODES; i++) {
            const uint16_t code = input->controls.code[ON_PAD][action][i];
            if ((code == PAD_CODE(left) || code == PAD_CODE(right)) && action != ACT_PAGE_LEFT && action != ACT_PAGE_RIGHT) return false;
        }
    SDL_Gamepad *pad = SDL_GetGamepadFromID(event->gbutton.which);
    return pad && SDL_GetGamepadButton(pad, button == left ? right : left);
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
