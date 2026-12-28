/* Which button and key does what. What a number stands for is for src/platform/bindings.c to know. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT,
    ACT_ATTACK, ACT_SHIELD,          /* only in play */
    ACT_CONFIRM, ACT_BACK,           /* only on a screen */
    ACT_PAUSE, ACT_MAP, ACT_PAGE_LEFT, ACT_PAGE_RIGHT,
    ACTION_COUNT
} Action;

typedef enum { ON_PAD, ON_KEYS, CONTROL_SIDES } ControlSide;

/* What his controller is. By itself the game goes by what SDL makes of it. */
typedef enum { PAD_AUTO, PAD_XBOX, PAD_PLAYSTATION, PAD_NINTENDO, PAD_CHOICES } PadChoice;

/* Up to two for each action; 0 is none, and the first never is. */
enum { CODES = 2 };
typedef struct { uint16_t code[CONTROL_SIDES][ACTION_COUNT][CODES]; } Controls;

/* Two actions that may not share a button: they are not for play and for screens. */
bool actions_clash(Action a, Action b);

/* Gives an action that one button or key. An action that had it takes the one that is free
 * now, or else a spare one, so that every action always has one. The spares end with 0, and
 * must be at least as many as there are actions. Returns whether another action changed. */
bool controls_set(Controls *controls, ControlSide side, Action action, uint16_t code, const uint16_t *spare);

/* Every action has one, and no two that clash share one. */
bool controls_fit(const Controls *controls, ControlSide side);
