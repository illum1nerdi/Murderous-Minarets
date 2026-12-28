/* Virtual controllers of each kind: which signs are shown, what the face buttons do in play
 * and on a screen, and that a button held from one to the other does nothing. */
#include "game/game.h"
#include "platform/input.h"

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
        SDL_snprintf(map, sizeof map, "%s,type:%s,", old ? old : "", type);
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

static void check_buttons(Pad pad, const char *name) {
    char what[100];
    input_use(&input, false);
    SDL_snprintf(what, sizeof what, "%s: left attacks, lower raises the shield, right does nothing", name);
    check(tap(pad, SDL_GAMEPAD_BUTTON_WEST) == BTN_A && tap(pad, SDL_GAMEPAD_BUTTON_SOUTH) == BTN_B && !tap(pad, SDL_GAMEPAD_BUTTON_EAST), what);
    SDL_snprintf(what, sizeof what, "%s: on a screen lower confirms, right goes back", name);
    input_use(&input, true);
    check(tap(pad, SDL_GAMEPAD_BUTTON_SOUTH) == BTN_A && tap(pad, SDL_GAMEPAD_BUTTON_EAST) == BTN_B && !tap(pad, SDL_GAMEPAD_BUTTON_WEST), what);
    SDL_snprintf(what, sizeof what, "%s: Start and Back", name);
    check(tap(pad, SDL_GAMEPAD_BUTTON_START) == BTN_START && tap(pad, SDL_GAMEPAD_BUTTON_BACK) == BTN_SELECT, what);
    input_use(&input, false);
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
    input_close(&input);
    SDL_Quit();
    printf("%d failures\n", failures);
    return failures > 0;
}
