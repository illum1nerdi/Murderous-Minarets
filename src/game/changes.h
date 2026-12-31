/* The changes from the original game, each with a switch. changes.def lists them and
 * says how to add one; the debug console flips them. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

struct Game;

typedef enum {
#define CHANGE(id, name, group, help) CHANGE_##id,
#include "changes.def"
#undef CHANGE
    CHANGE_COUNT
} Change;

typedef enum { GROUP_LOOK, GROUP_MUSIC, GROUP_MAPS, GROUP_RULES, GROUP_FIXES, GROUP_COUNT } ChangeGroup;

typedef struct {
    const char *name, *help;
    ChangeGroup group;
} ChangeInfo;

/* A bit for each Change. */
typedef struct { uint64_t bits[2]; } ChangeBits;

extern const ChangeInfo change_info[CHANGE_COUNT];
extern const char *const change_group_name[GROUP_COUNT];

/* True for the new game's way, false for the original's. All are on in a cleared Game. Its
 * flag "original", for the tests, turns off every one but the graphics whatever the switches say. */
bool change_on(const struct Game *game, Change change);

void change_set(struct Game *game, Change change, bool on);
void change_set_all(struct Game *game, bool on);

/* As the player gets them: all on, but the graphics have 8 bits and dying costs him the items the original takes. */
void change_defaults(struct Game *game);

/* The three options for players, each for many switches: LOOK but the CRT, the picture's width and the version, MUSIC, and all the
 * rest but the pause screen's own pages, so that he can still look at the map and save, and
 * which items dying costs, which only the console changes. */
typedef enum { MODERN_GRAPHICS, MODERN_MUSIC, MODERN_GAMEPLAY, MODERN_COUNT } Modern;
typedef enum { MODERN_OFF, MODERN_PARTLY, MODERN_ON } ModernState;
ModernState modern_state(const struct Game *game, Modern modern);
void modern_set(struct Game *game, Modern modern, bool on);

/* What the option for the graphics offers. With 8 bits the new drawings have only the NES's
 * colors, with 16 the SNES's. */
typedef enum { GRAPHICS_ORIGINAL, GRAPHICS_8BIT, GRAPHICS_16BIT, GRAPHICS_COUNT } GraphicsLook;
GraphicsLook graphics_look(const struct Game *game);
void graphics_set(struct Game *game, GraphicsLook look);

/* Brings along what depends on the switches; after a Game has been cleared. */
void change_refresh(struct Game *game);
