/* Virtual controllers of each kind: which signs are shown, what the face buttons do in play
 * and on a screen, and that a button held from one to the other does nothing. Then the same
 * when he says what his controller is, and with buttons and keys of his own. */
#include "game/game.h"
#include "platform/input.h"
#include "platform/settings.h"

#include <stdio.h>

static Input input;
static int failures;

static void check(bool ok, const char *what) {
    if (!ok) failures++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static uint8_t step(void) {
    SDL_Event event;
    SDL_UpdateJoysticks();
    while (SDL_PollEvent(&event)) input_event(&input, &event);
    return input_take(&input);
}

typedef struct { SDL_JoystickID id; SDL_Joystick *stick; } Pad;

/* SDL keeps a mapping, with its type, for all of one maker and product, so each gets its own. */
static Pad plug(const char *type) {
    static Uint16 product = 1;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.vendor_id = 0x1234, desc.product_id = product++;
    desc.name = "Test Controller";
    Pad pad = { .id = SDL_AttachVirtualJoystick(&desc) };
    pad.stick = SDL_OpenJoystick(pad.id);
    if (type) {
        char *old = SDL_GetGamepadMappingForID(pad.id), map[1024];
        if (SDL_strchr(type, ':')) { /* all of it: only the maker's part of the old one */
            char guid[33];
            SDL_GUIDToString(SDL_GetJoystickGUIDForID(pad.id), guid, sizeof guid);
            SDL_snprintf(map, sizeof map, "%s,Test Controller,%s,", guid, type);
        } else {
            SDL_snprintf(map, sizeof map, "%s,type:%s,", old ? old : "", type);
        }
        SDL_free(old);
        if (!SDL_SetGamepadMapping(pad.id, map)) printf("mapping: %s\n", SDL_GetError());
    }
    step();
    return pad;
}

static void unplug(Pad pad) {
    SDL_CloseJoystick(pad.stick);
    SDL_DetachVirtualJoystick(pad.id);
    step();
}

static uint8_t hold(Pad pad, SDL_GamepadButton button, bool down) {
    SDL_SetJoystickVirtualButton(pad.stick, button, down);
    return step();
}

static bool shows(ButtonStyle wanted, bool known) {
    ButtonStyle style;
    return input_style(&input, &style) == known && style == wanted;
}

static uint8_t tap(Pad pad, SDL_GamepadButton button) {
    const uint8_t got = hold(pad, button, true);
    hold(pad, button, false);
    return got;
}

/* Looking for updates: only once for each press. */
static bool checks(void) {
    const bool was = input.checks;
    input.checks = false;
    return was;
}

/* The next graphics, likewise. */
static bool looks(void) {
    const bool was = input.looks;
    input.looks = false;
    return was;
}

static void check_buttons(Pad pad, const char *name) {
    char what[100];
    input_use(&input, false);
    SDL_snprintf(what, sizeof what, "%s: left attacks, lower raises the shield, right does nothing", name);
    check(tap(pad, SDL_GAMEPAD_BUTTON_WEST) == BTN_A && tap(pad, SDL_GAMEPAD_BUTTON_SOUTH) == BTN_B && !tap(pad, SDL_GAMEPAD_BUTTON_EAST), what);
    SDL_snprintf(what, sizeof what, "%s: on a screen lower confirms, right goes back", name);
    input_use(&input, true);
    check(tap(pad, SDL_GAMEPAD_BUTTON_SOUTH) == BTN_A && tap(pad, SDL_GAMEPAD_BUTTON_EAST) == BTN_B && !tap(pad, SDL_GAMEPAD_BUTTON_WEST), what);
    SDL_snprintf(what, sizeof what, "%s: upper looks for updates, and nothing else", name);
    checks();
    check(!hold(pad, SDL_GAMEPAD_BUTTON_NORTH, true) && checks() && !step() && !checks() && !hold(pad, SDL_GAMEPAD_BUTTON_NORTH, false) && !checks(), what);
    SDL_snprintf(what, sizeof what, "%s: the right stick pressed in asks for the next graphics, once, in play too", name);
    looks();
    bool next = !hold(pad, SDL_GAMEPAD_BUTTON_RIGHT_STICK, true) && looks() && !step() && !looks() && !hold(pad, SDL_GAMEPAD_BUTTON_RIGHT_STICK, false);
    input_use(&input, false);
    next &= !tap(pad, SDL_GAMEPAD_BUTTON_RIGHT_STICK) && looks() && !tap(pad, SDL_GAMEPAD_BUTTON_LEFT_STICK) && !looks();
    input_use(&input, true);
    check(next, what);
    SDL_snprintf(what, sizeof what, "%s: Start and Back", name);
    check(tap(pad, SDL_GAMEPAD_BUTTON_START) == BTN_START && tap(pad, SDL_GAMEPAD_BUTTON_BACK) == BTN_SELECT, what);
    input_use(&input, false);
}

static void press_key(SDL_Scancode code) {
    SDL_Event key;
    SDL_zero(key);
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.scancode = code;
    input_event(&input, &key);
}

/* What he says his controller is counts, whatever it is. */
static void check_forced(void) {
    static const struct { PadChoice choice; ButtonStyle style; } forced[] = { { PAD_XBOX, BUTTONS_XBOX }, { PAD_PLAYSTATION, BUTTONS_PLAYSTATION }, { PAD_NINTENDO, BUTTONS_SWITCH } };
    static const char *const kinds[] = { "xboxone", "ps5", "switchpro", NULL };
    for (size_t k = 0; k < SDL_arraysize(kinds); k++) {
        const Pad pad = plug(kinds[k]);
        for (size_t i = 0; i < SDL_arraysize(forced); i++) {
            input.choice = forced[i].choice;
            check(shows(forced[i].style, true), "the signs are the ones he chose");
            check_buttons(pad, "forced");
        }
        input.choice = PAD_AUTO;
        unplug(pad);
    }
    /* Android's letters: a Retroid in its Retro style. Its left button is Y, which SDL calls the upper one. */
    const SDL_GamepadButton left = SDL_GAMEPAD_BUTTON_NORTH, upper = SDL_GAMEPAD_BUTTON_WEST, lower = SDL_GAMEPAD_BUTTON_EAST, right = SDL_GAMEPAD_BUTTON_SOUTH;
    const Pad retro = plug("xbox360");
    input.letters = true;
    input_use(&input, false);
    check(tap(retro, upper) == BTN_A && !tap(retro, left), "taken for an Xbox controller, its X at the top attacks");
    input.choice = PAD_NINTENDO;
    check(tap(retro, left) == BTN_A && tap(retro, lower) == BTN_B && !tap(retro, upper) && !tap(retro, right), "chosen as Switch/SNES, Y at the left attacks and B raises the shield");
    input_use(&input, true);
    checks();
    check(tap(retro, lower) == BTN_A && tap(retro, right) == BTN_B && !checks(), "B confirms and A goes back");
    check(!tap(retro, upper) && checks(), "and X at the top looks for updates");
    input_use(&input, false);
    check(hold(retro, left, true) == BTN_A, "he attacks");
    input.choice = PAD_XBOX;
    input_changed(&input);
    check(step() == 0, "another choice, and what he holds does nothing");
    hold(retro, left, false);
    unplug(retro);
    const Pad real = plug("switchpro");
    input.choice = PAD_NINTENDO;
    check_buttons(real, "Switch Pro on Android, chosen");
    input.choice = PAD_AUTO;
    input.letters = false;
    unplug(real);
}

static uint16_t first(ControlSide side, Action action) { return input.controls.code[side][action][0]; }

static void check_own(void) {
    const Pad pad = plug("xboxone");
    ButtonFace face[SIGNS];
    input_use(&input, true);
    input_wait(&input, ON_PAD);
    press_key(SDL_SCANCODE_Z);
    check(!input.chosen && step() == 0, "a key is no button");
    SDL_SetJoystickVirtualAxis(pad.stick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
    check(step() == 0 && input.chosen == PAD_TRIGGERS + 1, "a trigger can be chosen, and does nothing yet");
    check(!controls_bind(&input.controls, ON_PAD, ACT_ATTACK, input.chosen), "nobody else had it");
    input_wait_end(&input);
    input_use(&input, false);
    check(step() == 0, "still held, it does not attack");
    SDL_SetJoystickVirtualAxis(pad.stick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
    step();
    SDL_SetJoystickVirtualAxis(pad.stick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
    check(step() == BTN_A && step() == BTN_A, "pressed again it does");
    SDL_SetJoystickVirtualAxis(pad.stick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
    step();
    check(!tap(pad, SDL_GAMEPAD_BUTTON_WEST), "and the old button no more");
    input_faces(&input, BUTTONS_XBOX, face);
    check(face[2].kind == CAP_TEXT && SDL_strcmp(face[2].text, "RT") == 0, "its sign says so");

    check(controls_bind(&input.controls, ON_PAD, ACT_CONFIRM, PAD_CODE(SDL_GAMEPAD_BUTTON_EAST)), "Confirm on the button of Back moves Back");
    check(first(ON_PAD, ACT_BACK) == PAD_CODE(SDL_GAMEPAD_BUTTON_SOUTH), "to the one that is free now");
    input_changed(&input);
    input_use(&input, true);
    check(tap(pad, SDL_GAMEPAD_BUTTON_EAST) == BTN_A && tap(pad, SDL_GAMEPAD_BUTTON_SOUTH) == BTN_B, "and they work so");
    input_use(&input, false);

    checks();
    press_key(SDL_SCANCODE_Y);
    check(!checks(), "in play Y does nothing");
    tap(pad, SDL_GAMEPAD_BUTTON_NORTH);
    check(!checks(), "nor does the upper button");
    input_use(&input, true);
    press_key(SDL_SCANCODE_Y);
    check(checks() && !step() && shows(BUTTONS_KEYBOARD, true), "on a screen Y looks for updates");
    Controls own = input.controls;
    controls_bind(&own, ON_PAD, ACT_CONFIRM, PAD_CODE(SDL_GAMEPAD_BUTTON_NORTH));
    controls_bind(&own, ON_KEYS, ACT_CONFIRM, SDL_SCANCODE_Y);
    check(controls_check(&own, ON_PAD) == PAD_CODE(SDL_GAMEPAD_BUTTON_WEST) && controls_check(&own, ON_KEYS) == SDL_SCANCODE_U, "if he confirms with those, the next ones do");
    input_use(&input, false);

    input_wait(&input, ON_KEYS);
    press_key(SDL_SCANCODE_F11);
    check(!input.chosen, "a key with a meaning of its own can't be chosen");
    press_key(SDL_SCANCODE_ESCAPE);
    check(input.refused && !input.chosen, "Escape is no");
    input_wait_end(&input);
    input_wait(&input, ON_KEYS);
    press_key(SDL_SCANCODE_LSHIFT);
    check(input.chosen == SDL_SCANCODE_LSHIFT, "Shift can be");
    controls_bind(&input.controls, ON_KEYS, ACT_ATTACK, input.chosen);
    input_wait_end(&input);
    press_key(SDL_SCANCODE_LSHIFT);
    check(step() == BTN_A, "and attacks");
    press_key(SDL_SCANCODE_Z);
    check(step() == 0, "Z no more");

    Controls before = input.controls;
    controls_bind(&input.controls, ON_PAD, ACT_SHIELD, PAD_CODE(SDL_GAMEPAD_BUTTON_RIGHT_STICK));
    looks();
    check(tap(pad, SDL_GAMEPAD_BUTTON_RIGHT_STICK) == BTN_B && !looks(), "the right stick chosen for the shield leaves the graphics alone");
    input.controls = before;

    /* However he mixes them, every action has a button, and none two that clash. */
    bool fit = true;
    Uint64 seed = 1;
    for (int n = 0; n < 20000; n++) {
        const Action action = (Action)SDL_rand_r(&seed, ACTION_COUNT);
        const uint16_t code = (uint16_t)(1 + SDL_rand_r(&seed, PAD_CODES - 1));
        controls_bind(&input.controls, ON_PAD, action, code);
        fit &= controls_fit(&input.controls, ON_PAD) && first(ON_PAD, action) == code && controls_check(&input.controls, ON_PAD);
        const SDL_Scancode key = (SDL_Scancode)(4 + SDL_rand_r(&seed, 80));
        if (!key_may_bind(key)) continue;
        controls_bind(&input.controls, ON_KEYS, action, (uint16_t)key);
        fit &= controls_fit(&input.controls, ON_KEYS) && first(ON_KEYS, action) == key && controls_check(&input.controls, ON_KEYS);
    }
    check(fit, "whatever he chooses, every action has a button of its own");
    Settings kept = SETTINGS_USUAL;
    kept.controls = input.controls;
    kept.pad = PAD_NINTENDO;
    settings_at("pad-check-options.txt");
    settings_store(&kept);
    const Settings read = settings_load();
    check(read.pad == PAD_NINTENDO && SDL_memcmp(&read.controls, &kept.controls, sizeof kept.controls) == 0, "and they are remembered");
    SDL_RemovePath("pad-check-options.txt");

    for (int side = 0; side < CONTROL_SIDES; side++) controls_usual(&input.controls, (ControlSide)side);
    controls_bind(&input.controls, ON_PAD, ACT_CONFIRM, PAD_CODE(SDL_GAMEPAD_BUTTON_NORTH));
    unplug(pad);
    /* One with a cross and two buttons, and no upper one. */
    const Pad small = plug("a:b0,b:b1,x:b2,back:b4,start:b6,dpup:b11,dpdown:b12,dpleft:b13,dpright:b14,leftshoulder:b9,rightshoulder:b10,type:xbox360");
    input_use(&input, true);
    check(tap(small, SDL_GAMEPAD_BUTTON_SOUTH) == BTN_A, "a controller without the chosen button has the usual ones");
    input_use(&input, false);
    unplug(small);
    for (int side = 0; side < CONTROL_SIDES; side++) controls_usual(&input.controls, (ControlSide)side);
}

int main(void) {
    static const struct { const char *name, *type; ButtonStyle style; } KINDS[] = {
        { "Xbox One", "xboxone", BUTTONS_XBOX }, { "Xbox 360", "xbox360", BUTTONS_XBOX }, { "PS3", "ps3", BUTTONS_PLAYSTATION },
        { "PS4", "ps4", BUTTONS_PLAYSTATION }, { "PS5", "ps5", BUTTONS_PLAYSTATION },
        { "Switch Pro", "switchpro", BUTTONS_SWITCH }, { "Joy-Cons", "joyconpair", BUTTONS_SWITCH },
        { "unknown", NULL, BUTTONS_XBOX },
    };
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    /* Only the virtual ones, whatever is plugged in here. */
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    SDL_SetHint(SDL_HINT_XINPUT_ENABLED, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_WGI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_GAMEINPUT, "0");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) return printf("%s\n", SDL_GetError()), 1;
    input_begin(&input);
    step();
    check(shows(BUTTONS_XBOX, false), "with no controller Xbox is the guess");
    for (size_t i = 0; i < SDL_arraysize(KINDS); i++) {
        const Pad pad = plug(KINDS[i].type);
        check(shows(KINDS[i].style, true), KINDS[i].name);
        check_buttons(pad, KINDS[i].name);
        unplug(pad);
        check(shows(BUTTONS_XBOX, false), "unplugged");
    }

    const Pad sony = plug("ps5"), nintendo = plug("switchpro");
    check(shows(BUTTONS_PLAYSTATION, true), "a second controller changes nothing until it is used");
    tap(nintendo, SDL_GAMEPAD_BUTTON_DPAD_UP);
    check(shows(BUTTONS_SWITCH, true), "the last one touched counts");
    SDL_SetJoystickVirtualAxis(sony.stick, SDL_GAMEPAD_AXIS_LEFTX, 3000);
    step();
    check(shows(BUTTONS_SWITCH, true), "a stick at rest is no touch");
    SDL_SetJoystickVirtualAxis(sony.stick, SDL_GAMEPAD_AXIS_LEFTX, 30000);
    step();
    check(shows(BUTTONS_PLAYSTATION, true), "a pushed one is");
    SDL_SetJoystickVirtualAxis(sony.stick, SDL_GAMEPAD_AXIS_LEFTX, 0);
    unplug(sony);
    check(shows(BUTTONS_SWITCH, true), "the other one counts when it is unplugged");
    SDL_Event key;
    SDL_zero(key);
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.scancode = SDL_SCANCODE_Z;
    input_event(&input, &key);
    step();
    check(shows(BUTTONS_KEYBOARD, true), "a key shows keys");
    tap(nintendo, SDL_GAMEPAD_BUTTON_SOUTH);
    check(shows(BUTTONS_SWITCH, true), "and a button buttons");

    input_use(&input, false);
    check(hold(nintendo, SDL_GAMEPAD_BUTTON_SOUTH, true) == BTN_B, "the shield is up");
    input_use(&input, true);
    check(step() == 0, "a menu opens, and the button held confirms nothing");
    hold(nintendo, SDL_GAMEPAD_BUTTON_SOUTH, false);
    check(hold(nintendo, SDL_GAMEPAD_BUTTON_SOUTH, true) == BTN_A, "pressed again it does");
    input_use(&input, false);
    check(step() == 0, "back in play it raises no shield");
    unplug(nintendo);
    check_forced();
    check_own();
    input_close(&input);
    SDL_Quit();
    printf("%d failures\n", failures);
    return failures > 0;
}
