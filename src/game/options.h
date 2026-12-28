/* The pause screen's Options page: the picture, the window, and how modern the game is. It
 * only changes the values here and the switches; src/main.c acts on them and remembers them. */
#pragma once
#include "controls.h"
#include "render.h"

/* How the console is wired to the television, from the worst to the best. */
typedef enum { SIGNAL_RF, SIGNAL_RCA, SIGNAL_SVHS, SIGNAL_RGB, SIGNAL_COUNT } SignalQuality;

/* A window is a whole number of its own dots for each of the game's. */
enum { WINDOW_LEAST = 2, WINDOW_USUAL = 4, WINDOW_MOST = 9 };

typedef struct {
    SignalQuality signal;
    bool fullscreen;
    int window;             /* its size: WINDOW_LEAST to window_most, or 0 when he has dragged it to another */
    int window_w, window_h; /* its size now */
    PadChoice pad;          /* what his controller is to be taken for */
    bool second_map;        /* the map is on the second screen, not in the corner */
    /* What the machine offers: */
    bool windows;    /* false on a phone, which has no such choice */
    int window_most; /* the largest that fits on the screen */
    bool updates;    /* look for a new version at each start */
    bool launcher;   /* RecompLauncher does that instead */
    bool second;     /* there is a second screen */
} Display;

/* A window's width and height: 16 to 9 if wide, else the NES's picture, whose dots are 8/7 as
 * wide as they are tall. */
int window_width(int window, bool wide);
int window_height(int window);

typedef enum { OPTION_CRT, OPTION_SIGNAL, OPTION_PICTURE, OPTION_FULLSCREEN, OPTION_WINDOW, OPTION_SECOND, OPTION_GRAPHICS, OPTION_MUSIC, OPTION_GAMEPLAY, OPTION_UPDATES, OPTION_CONTROLLER, OPTION_BUTTONS /* no value: it opens the BindMenu */, OPTION_QUIT /* no value: it leaves the game, see Pause.sure */, OPTION_COUNT } Option;

/* Whether A does something with it, and Left and Right don't. */
bool option_acts(Option option);

/* Whether it can be changed now: the signal only with the CRT, the size only of a window. */
bool option_there(const Display *display, const Game *game, Option option);

/* The next value that way, 1 or -1. Sounds are asked for through the game. */
void option_change(Display *display, Game *game, Option option, int way);

enum { OPTION_TEXT_MAX = 12 };
void option_text(const Display *display, const Game *game, Option option, char text[OPTION_TEXT_MAX]);

/* With away the highlight is on the row of buttons above; with sure it asks whether to leave. */
void render_options(const Display *display, const Game *game, Option chosen, bool away, bool sure, uint8_t out[VIEW_H][VIEW_W]);
