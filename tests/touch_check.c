/* Fingers on the glass, without a phone: two thumbs at once, sliding, letting go, and that
 * the buttons keep clear of each other and of the picture on screens of many shapes. */
#include "game/game.h"
#include "platform/touch.h"

#include <stdio.h>

static int failures;

static void check(bool ok, const char *what) {
    if (!ok) failures++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static void finger(Touch *t, Uint32 type, SDL_FingerID id, float x, float y) {
    SDL_Event e = { .type = type };
    e.tfinger.fingerID = id;
    e.tfinger.x = x / t->w;
    e.tfinger.y = y / t->h;
    touch_event(t, &e);
}

/* What one finger there does, or 0xFF for the picture. */
static uint8_t probe(Touch *t, float x, float y) {
    finger(t, SDL_EVENT_FINGER_DOWN, 99, x, y);
    const uint8_t buttons = t->tapped ? 0xFF : touch_take(t);
    finger(t, SDL_EVENT_FINGER_UP, 99, x, y);
    t->tapped = t->wants_console = false;
    return buttons;
}

static Touch glass(float w, float h, float camera) {
    Touch t;
    touch_open(&t);
    t.w = w;
    t.h = h;
    t.safe = w > h ? (SDL_FRect){ camera, 0, w - camera, h } : (SDL_FRect){ 0, camera, w, h - camera };
    return t;
}

int main(void) {
    static const struct { float w, h, camera; } SHAPES[] = { { 2400, 1080, 128 }, { 1920, 1080, 0 }, { 3120, 1440, 100 }, { 1080, 2400, 128 }, { 720, 1280, 0 }, { 2208, 1840, 0 }, { 1600, 2560, 0 } };
    for (size_t i = 0; i < SDL_arraysize(SHAPES); i++) {
        Touch t = glass(SHAPES[i].w, SHAPES[i].h, SHAPES[i].camera);
        unsigned area[256] = { 0 };
        for (float y = 10; y < t.h; y += 20)
            for (float x = 10; x < t.w; x += 20) area[probe(&t, x, y)]++;
        char what[120];
        SDL_snprintf(what, sizeof what, "%gx%g: every button and the picture can be reached", t.w, t.h);
        check(area[BTN_A] > 20 && area[BTN_B] > 20 && area[BTN_START] > 5 && area[BTN_SELECT] > 5 && area[0xFF] > 500, what);
    }

    Touch t = glass(2400, 1080, 0);
    const float pad_x = 259, pad_y = 670, a_x = 2022, a_y = 767, b_x = 2249, b_y = 594;
    finger(&t, SDL_EVENT_FINGER_DOWN, 1, pad_x, pad_y);
    check(touch_take(&t) == 0, "the stick starts where the thumb lands");
    finger(&t, SDL_EVENT_FINGER_MOTION, 1, pad_x + 120, pad_y);
    finger(&t, SDL_EVENT_FINGER_DOWN, 2, a_x, a_y);
    check(touch_take(&t) == (BTN_RIGHT | BTN_A), "walks right and throws at once");
    finger(&t, SDL_EVENT_FINGER_MOTION, 1, pad_x + 120, pad_y - 120);
    check(touch_take(&t) == (BTN_RIGHT | BTN_UP | BTN_A), "slides to a slanted way");
    finger(&t, SDL_EVENT_FINGER_MOTION, 2, b_x, b_y);
    check(touch_take(&t) == (BTN_RIGHT | BTN_UP | BTN_B), "slides from the sword to the shield");
    finger(&t, SDL_EVENT_FINGER_UP, 1, pad_x, pad_y);
    check(touch_take(&t) == BTN_B, "lets go of the pad and keeps the shield");
    finger(&t, SDL_EVENT_FINGER_UP, 2, b_x, b_y);
    check(touch_take(&t) == 0, "lets go of everything");
    finger(&t, SDL_EVENT_FINGER_DOWN, 3, a_x, a_y);
    finger(&t, SDL_EVENT_FINGER_UP, 3, a_x, a_y);
    check(touch_take(&t) == BTN_A && touch_take(&t) == 0, "a tap between two steps counts once");
    finger(&t, SDL_EVENT_FINGER_DOWN, 4, pad_x, pad_y + 100);
    touch_release(&t);
    check(touch_take(&t) == 0, "nothing sticks after the game was away");

    touch_controller(&t, true);
    check(!t.shown, "a controller hides the buttons at once");
    finger(&t, SDL_EVENT_FINGER_DOWN, 5, a_x, a_y);
    check(t.shown && touch_take(&t) == 0, "a touch brings them back while it was never played with");
    finger(&t, SDL_EVENT_FINGER_UP, 5, a_x, a_y);
    SDL_Event button = { .type = SDL_EVENT_GAMEPAD_BUTTON_DOWN };
    touch_event(&t, &button);
    check(!t.shown, "playing with it hides them again");
    touch_controller(&t, true);
    finger(&t, SDL_EVENT_FINGER_DOWN, 6, a_x, a_y);
    check(!t.shown && touch_take(&t) == 0, "and then a touch does not bring them back");
    touch_controller(&t, false);
    check(t.shown, "they are back when it is gone");

    t = glass(2400, 1080, 0);
    finger(&t, SDL_EVENT_FINGER_DOWN, 1, 400, 800);
    finger(&t, SDL_EVENT_FINGER_MOTION, 1, 700, 800);
    check(touch_take(&t) == BTN_RIGHT, "the stick follows the thumb");
    finger(&t, SDL_EVENT_FINGER_MOTION, 1, 450, 800);
    check(touch_take(&t) == BTN_LEFT, "so turning back is short");
    return failures != 0;
}
