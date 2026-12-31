#include "bindings.h"

#define PAD(name) PAD_CODE(SDL_GAMEPAD_BUTTON_##name)
#define KEY(name) SDL_SCANCODE_##name

/* The left face button attacks and the lower one raises the shield; on a screen the lower one
 * confirms and the right one goes back. */
static const Controls USUAL = { {
    [ON_PAD] = {
        [ACT_UP] = { PAD(DPAD_UP) }, [ACT_DOWN] = { PAD(DPAD_DOWN) }, [ACT_LEFT] = { PAD(DPAD_LEFT) }, [ACT_RIGHT] = { PAD(DPAD_RIGHT) },
        [ACT_ATTACK] = { PAD(WEST) }, [ACT_SHIELD] = { PAD(SOUTH) }, [ACT_CONFIRM] = { PAD(SOUTH) }, [ACT_BACK] = { PAD(EAST) },
        [ACT_PAUSE] = { PAD(START) }, [ACT_MAP] = { PAD(BACK) }, [ACT_PAGE_LEFT] = { PAD(LEFT_SHOULDER) }, [ACT_PAGE_RIGHT] = { PAD(RIGHT_SHOULDER) },
    },
    [ON_KEYS] = {
        [ACT_UP] = { KEY(UP), KEY(W) }, [ACT_DOWN] = { KEY(DOWN), KEY(S) }, [ACT_LEFT] = { KEY(LEFT), KEY(A) }, [ACT_RIGHT] = { KEY(RIGHT), KEY(D) },
        [ACT_ATTACK] = { KEY(Z), KEY(SPACE) }, [ACT_SHIELD] = { KEY(X) }, [ACT_CONFIRM] = { KEY(Z), KEY(SPACE) }, [ACT_BACK] = { KEY(X) },
        [ACT_PAUSE] = { KEY(RETURN) }, [ACT_MAP] = { KEY(M), KEY(BACKSPACE) }, [ACT_PAGE_LEFT] = { KEY(Q) }, [ACT_PAGE_RIGHT] = { KEY(E) },
    },
} };

void controls_usual(Controls *c, ControlSide side) { SDL_memcpy(c->code[side], USUAL.code[side], sizeof c->code[side]); }

bool controls_bind(Controls *c, ControlSide side, Action action, uint16_t code) {
    static const uint16_t pads[] = {
        PAD(SOUTH), PAD(EAST), PAD(WEST), PAD(NORTH), PAD(BACK), PAD(START), PAD(LEFT_SHOULDER), PAD(RIGHT_SHOULDER),
        PAD(DPAD_UP), PAD(DPAD_DOWN), PAD(DPAD_LEFT), PAD(DPAD_RIGHT), PAD_TRIGGERS, PAD_TRIGGERS + 1, PAD(LEFT_STICK), PAD(RIGHT_STICK), 0,
    };
    static const uint16_t keys[] = {
        KEY(Z), KEY(X), KEY(C), KEY(V), KEY(B), KEY(N), KEY(M), KEY(RETURN), KEY(UP), KEY(DOWN), KEY(LEFT), KEY(RIGHT), KEY(Q), KEY(E), KEY(W), KEY(A), KEY(S), KEY(D), 0,
    };
    return controls_set(c, side, action, code, side == ON_PAD ? pads : keys);
}

uint16_t controls_check(const Controls *c, ControlSide side) {
    /* One more than a screen's actions can take. */
    static const uint16_t pads[] = { PAD(NORTH), PAD(WEST), PAD(EAST), PAD(SOUTH), PAD(BACK), PAD(START), PAD(LEFT_STICK), PAD(RIGHT_STICK), PAD_TRIGGERS, 0 };
    static const uint16_t keys[] = { KEY(Y), KEY(U), KEY(I), KEY(O), KEY(P), KEY(H), KEY(J), KEY(K), KEY(L), KEY(C), KEY(V), KEY(B), KEY(N), KEY(F), KEY(G), KEY(T), KEY(R), 0 };
    for (const uint16_t *code = side == ON_PAD ? pads : keys; *code; code++) {
        bool taken = false;
        for (int action = 0; action <= ACT_MAP; action++)
            for (int i = 0; i < CODES; i++) taken |= action != ACT_ATTACK && action != ACT_SHIELD && c->code[side][action][i] == *code;
        if (!taken) return *code;
    }
    return 0;
}

bool key_may_bind(SDL_Scancode key) {
    switch (key) {
    case SDL_SCANCODE_UNKNOWN: case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_GRAVE: case SDL_SCANCODE_F9: case SDL_SCANCODE_F10: case SDL_SCANCODE_F11:
    case SDL_SCANCODE_LALT: case SDL_SCANCODE_RALT: case SDL_SCANCODE_LGUI: case SDL_SCANCODE_RGUI: case SDL_SCANCODE_AC_BACK:
        return false;
    default:
        return true;
    }
}

static ButtonFace text_face(const char *text) {
    ButtonFace face = { CAP_TEXT, "" };
    SDL_strlcpy(face.text, text, sizeof face.text);
    return face;
}

ButtonFace pad_face(uint16_t code, ButtonStyle style) {
    static const struct { SDL_GamepadButton button; FaceKind kind; } drawn[] = {
        { SDL_GAMEPAD_BUTTON_SOUTH, CAP_LOWER }, { SDL_GAMEPAD_BUTTON_EAST, CAP_RIGHT }, { SDL_GAMEPAD_BUTTON_WEST, CAP_LEFT }, { SDL_GAMEPAD_BUTTON_NORTH, CAP_UPPER },
        { SDL_GAMEPAD_BUTTON_BACK, CAP_SELECT }, { SDL_GAMEPAD_BUTTON_START, CAP_START },
        { SDL_GAMEPAD_BUTTON_DPAD_UP, CAP_ARROW_UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, CAP_ARROW_DOWN }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, CAP_ARROW_LEFT }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, CAP_ARROW_RIGHT },
    };
    static const struct { uint16_t code; const char *text[3]; } words[] = {
        { PAD(LEFT_SHOULDER), { "LB", "L1", "L" } }, { PAD(RIGHT_SHOULDER), { "RB", "R1", "R" } },
        { PAD_TRIGGERS, { "LT", "L2", "ZL" } }, { PAD_TRIGGERS + 1, { "RT", "R2", "ZR" } },
        { PAD(LEFT_STICK), { "LS", "L3", "LS" } }, { PAD(RIGHT_STICK), { "RS", "R3", "RS" } },
        { PAD(TOUCHPAD), { "TP", "TP", "TP" } },
        { PAD(RIGHT_PADDLE1), { "P1", "P1", "P1" } }, { PAD(LEFT_PADDLE1), { "P2", "P2", "P2" } },
        { PAD(RIGHT_PADDLE2), { "P3", "P3", "P3" } }, { PAD(LEFT_PADDLE2), { "P4", "P4", "P4" } },
    };
    for (size_t i = 0; i < SDL_arraysize(drawn); i++)
        if (PAD_CODE(drawn[i].button) == code) return (ButtonFace){ drawn[i].kind, "" };
    for (size_t i = 0; i < SDL_arraysize(words); i++)
        if (words[i].code == code) return text_face(words[i].text[style < BUTTONS_KEYBOARD ? style : BUTTONS_XBOX]);
    char text[3];
    SDL_snprintf(text, sizeof text, "%02d", code % 100);
    return text_face(text);
}

/* As it is on his keyboard, if the game's letters can write that. */
static const char *key_name(uint16_t key) {
    const char *name = SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)key, SDL_KMOD_NONE, false));
    bool plain = *name != 0;
    for (const char *c = name; *c; c++) plain &= *c > 31 && *c < 127;
    return plain ? name : SDL_GetScancodeName((SDL_Scancode)key);
}

ButtonFace key_face(uint16_t key) {
    static const struct { SDL_Scancode key; const char *text; } shorts[] = {
        { SDL_SCANCODE_SPACE, "SP" }, { SDL_SCANCODE_BACKSPACE, "BS" }, { SDL_SCANCODE_TAB, "TB" }, { SDL_SCANCODE_CAPSLOCK, "CL" }, { SDL_SCANCODE_LSHIFT, "LS" },
        { SDL_SCANCODE_RSHIFT, "RS" }, { SDL_SCANCODE_LCTRL, "LC" }, { SDL_SCANCODE_RCTRL, "RC" }, { SDL_SCANCODE_PAGEUP, "PU" }, { SDL_SCANCODE_PAGEDOWN, "PD" }, { SDL_SCANCODE_F12, "12" },
    };
    switch (key) {
    case SDL_SCANCODE_UP: return (ButtonFace){ CAP_ARROW_UP, "" };
    case SDL_SCANCODE_DOWN: return (ButtonFace){ CAP_ARROW_DOWN, "" };
    case SDL_SCANCODE_LEFT: return (ButtonFace){ CAP_ARROW_LEFT, "" };
    case SDL_SCANCODE_RIGHT: return (ButtonFace){ CAP_ARROW_RIGHT, "" };
    case SDL_SCANCODE_RETURN: return (ButtonFace){ CAP_ENTER, "" };
    default: break;
    }
    for (size_t i = 0; i < SDL_arraysize(shorts); i++)
        if (shorts[i].key == key) return text_face(shorts[i].text);
    const char *name = key_name(key);
    if (name[0] && !name[1]) return text_face(name);
    if (SDL_strncmp(name, "Keypad ", 7) == 0) { /* K and its sign */
        char text[3] = { 'K', (char)SDL_toupper(name[7]), 0 };
        return text_face(SDL_isalnum(name[7]) ? text : "KP");
    }
    char text[3] = "";
    int count = 0;
    for (; *name && count < 2; name++)
        if (SDL_isalnum(*name)) text[count++] = (char)SDL_toupper(*name);
    return text_face(count == 2 ? text : "KY");
}

void key_short_name(uint16_t key, char *text, size_t size) {
    const ButtonFace face = key_face(key);
    const char *name = key_name(key);
    *text = 0;
    if (face.kind != CAP_TEXT || !face.text[1]) return;
    static const char *const shorter[][2] = { { "Left ", "L " }, { "Right ", "R " }, { "Keypad ", "KP " }, { "Backspace", "Backsp" }, { "CapsLock", "Caps" } };
    for (size_t i = 0; i < SDL_arraysize(shorter); i++) {
        const size_t length = SDL_strlen(shorter[i][0]);
        if (SDL_strncmp(name, shorter[i][0], length)) continue;
        SDL_snprintf(text, size, "%s%s", shorter[i][1], name + length);
        return;
    }
    SDL_strlcpy(text, name, size);
}

static const char *const TRIGGERS[2] = { "lefttrigger", "righttrigger" };

const char *code_name(ControlSide side, uint16_t code) {
    if (side == ON_KEYS) return SDL_GetScancodeName((SDL_Scancode)code);
    if (code >= PAD_TRIGGERS) return TRIGGERS[code - PAD_TRIGGERS];
    const char *name = SDL_GetGamepadStringForButton((SDL_GamepadButton)(code - 1));
    return name ? name : "";
}

uint16_t code_named(ControlSide side, const char *name) {
    if (side == ON_KEYS) {
        const SDL_Scancode key = SDL_GetScancodeFromName(name);
        return key_may_bind(key) ? (uint16_t)key : 0;
    }
    for (int i = 0; i < 2; i++)
        if (SDL_strcasecmp(name, TRIGGERS[i]) == 0) return (uint16_t)(PAD_TRIGGERS + i);
    return PAD_CODE(SDL_GetGamepadButtonFromString(name)); /* -1 for none */
}

const char *action_name(Action action) {
    static const char *const name[ACTION_COUNT] = { "up", "down", "left", "right", "attack", "shield", "confirm", "back", "pause", "map", "page left", "page right" };
    return name[action];
}
