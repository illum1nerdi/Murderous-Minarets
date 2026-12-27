/* The changes from the original game, each with a switch. changes.def lists them and
 * says how to add one; the debug console flips them. */
#pragma once
#include <stdbool.h>

struct Game;

typedef enum {
#define CHANGE(id, name, group, help) CHANGE_##id,
#include "changes.def"
#undef CHANGE
    CHANGE_COUNT
} Change;

typedef enum { GROUP_LOOK, GROUP_MAPS, GROUP_RULES, GROUP_FIXES, GROUP_COUNT } ChangeGroup;

typedef struct {
    const char *name, *help;
    ChangeGroup group;
} ChangeInfo;

extern const ChangeInfo change_info[CHANGE_COUNT];
extern const char *const change_group_name[GROUP_COUNT];

/* True for the new game's way, false for the original's. All are on in a new Game. Its
 * flag "original", for the tests, turns off every one but the graphics whatever the switches say. */
bool change_on(const struct Game *game, Change change);

void change_set(struct Game *game, Change change, bool on);
void change_set_all(struct Game *game, bool on);

/* Brings along what depends on the switches; after a Game has been cleared. */
void change_refresh(struct Game *game);
