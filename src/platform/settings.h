/* What he chose on the Options page, kept from one start to the next in options.txt, in the
 * player's own folder. The debug console's switches are not kept. */
#pragma once
#include "bindings.h"
#include "game/options.h"

/* The map on a second screen. Until he chooses, it depends on what kind of screen that is. */
typedef enum { SECOND_MAP_USUAL, SECOND_MAP_OFF, SECOND_MAP_ON } SecondMap;

typedef struct {
    bool crt, wide, fullscreen;
    bool updates; /* look for a new version at each start */
    SignalQuality signal;
    int window;
    SecondMap second;
    bool modern[MODERN_COUNT];
    bool sixteen; /* the modern graphics have 16-bit colors */
    PadChoice pad;
    Controls controls;
} Settings;

#define SETTINGS_USUAL ((Settings){ .crt = true, .wide = true, .signal = SIGNAL_RCA, .window = WINDOW_USUAL, .updates = true, .modern = { true, true, true } })

/* Keeps them there instead, for tests; NULL for the usual place. */
void settings_at(const char *path);

/* The usual ones in place of what is missing or makes no sense. */
Settings settings_load(void);
void settings_store(const Settings *settings);
