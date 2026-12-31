/* What the numbers in a Controls stand for. A key is its SDL_Scancode. A controller's button
 * is its place, not its letter, and its two triggers count as buttons. */
#pragma once
#include <SDL3/SDL.h>

#include "game/buttons.h"
#include "game/controls.h"

enum { PAD_TRIGGERS = SDL_GAMEPAD_BUTTON_COUNT + 1, PAD_CODES = PAD_TRIGGERS + 2 };
#define PAD_CODE(button) ((uint16_t)((button) + 1)) /* 0 is none */

/* His, until he chooses others. */
void controls_usual(Controls *controls, ControlSide side);

/* controls_set, with spares. */
bool controls_bind(Controls *controls, ControlSide side, Action action, uint16_t code);

/* What looks for updates on the title: the upper face button or Y, or if a screen needs that one,
 * the next that is free. */
uint16_t controls_check(const Controls *controls, ControlSide side);

/* Some keys do the same everywhere, such as Escape, and can't be chosen. */
bool key_may_bind(SDL_Scancode key);

ButtonFace pad_face(uint16_t code, ButtonStyle style);
ButtonFace key_face(uint16_t key);

/* The key's name when the face is only short for it, else nothing. */
void key_short_name(uint16_t key, char *text, size_t size);

/* For the options file: "a", "lefttrigger", "Left Shift". */
const char *code_name(ControlSide side, uint16_t code);
uint16_t code_named(ControlSide side, const char *name);
const char *action_name(Action action);
