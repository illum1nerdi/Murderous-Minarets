#include "controls.h"

bool actions_clash(Action a, Action b) {
    const bool play_a = a == ACT_ATTACK || a == ACT_SHIELD, screen_a = a == ACT_CONFIRM || a == ACT_BACK;
    const bool play_b = b == ACT_ATTACK || b == ACT_SHIELD, screen_b = b == ACT_CONFIRM || b == ACT_BACK;
    return a != b && !(play_a && screen_b) && !(screen_a && play_b);
}

static bool is_free(const Controls *c, ControlSide side, Action action, uint16_t code) {
    for (int other = 0; other < ACTION_COUNT; other++)
        for (int i = 0; i < CODES; i++)
            if (c->code[side][other][i] == code && actions_clash(action, (Action)other)) return false;
    return true;
}

bool controls_set(Controls *c, ControlSide side, Action action, uint16_t code, const uint16_t *spare) {
    uint16_t (*codes)[CODES] = c->code[side];
    const uint16_t old = codes[action][0];
    bool moved = false;
    codes[action][0] = code;
    codes[action][1] = 0;
    for (int other = 0; other < ACTION_COUNT; other++) {
        if (!actions_clash(action, (Action)other)) continue;
        if (codes[other][1] == code) codes[other][1] = 0;
        if (codes[other][0] != code) continue;
        moved = true;
        codes[other][0] = codes[other][1];
        codes[other][1] = 0;
        if (codes[other][0]) continue;
        if (is_free(c, side, (Action)other, old)) codes[other][0] = old;
        for (const uint16_t *s = spare; *s && !codes[other][0]; s++)
            if (is_free(c, side, (Action)other, *s)) codes[other][0] = *s;
    }
    return moved;
}

bool controls_fit(const Controls *c, ControlSide side) {
    for (int action = 0; action < ACTION_COUNT; action++) {
        if (!c->code[side][action][0]) return false;
        for (int i = 0; i < CODES; i++)
            if (c->code[side][action][i] && !is_free(c, side, (Action)action, c->code[side][action][i])) return false;
    }
    return true;
}
