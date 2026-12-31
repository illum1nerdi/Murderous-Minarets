#include "options.h"

#include "buttons.h"
#include "menu_art.h"
#include "menu_draw.h"

#include <string.h>

int window_width(int window, bool wide) { return wide ? (VIEW_H * 16 * window + 8) / 9 : (VIEW_W * 8 * window + 3) / 7; }
int window_height(int window) { return VIEW_H * window; }

static Modern modern_of(Option option) { return (Modern)(MODERN_GRAPHICS + option - OPTION_GRAPHICS); }

bool option_acts(Option option) { return option == OPTION_BUTTONS || option == OPTION_QUIT; }

bool option_there(const Display *d, const Game *g, Option option) {
    switch (option) {
    case OPTION_SIGNAL: return change_on(g, CHANGE_CRT);
    case OPTION_FULLSCREEN: return d->windows;
    case OPTION_WINDOW: return d->windows && !d->fullscreen;
    case OPTION_UPDATES: return !d->launcher;
    case OPTION_SECOND: return d->second;
    case OPTION_QUIT: return change_on(g, CHANGE_QUIT);
    default: return true;
    }
}

/* From a size of his own to the nearest one that way. */
static int next_window(const Display *d, int way) {
    int window = d->window;
    if (!window) {
        for (window = WINDOW_LEAST; window < d->window_most && window_height(window) < d->window_h; window++) {}
        if (way < 0 && window > WINDOW_LEAST && window_height(window) >= d->window_h) window--;
        return window;
    }
    window += way;
    return window > d->window_most ? WINDOW_LEAST : window < WINDOW_LEAST ? d->window_most : window;
}

void option_change(Display *d, Game *g, Option option, int way) {
    if (!option_there(d, g, option) || option_acts(option)) return;
    g->effect = SOUND_MOVE;
    switch (option) {
    case OPTION_CRT: change_set(g, CHANGE_CRT, !change_on(g, CHANGE_CRT)); break;
    case OPTION_SIGNAL: d->signal = (SignalQuality)((d->signal + SIGNAL_COUNT + way) % SIGNAL_COUNT); break;
    case OPTION_PICTURE: change_set(g, CHANGE_WIDE, !change_on(g, CHANGE_WIDE)); break;
    case OPTION_FULLSCREEN: d->fullscreen = !d->fullscreen; break;
    case OPTION_WINDOW: d->window = next_window(d, way); break;
    case OPTION_UPDATES: d->updates = !d->updates; break;
    case OPTION_CONTROLLER: d->pad = (PadChoice)((d->pad + PAD_CHOICES + way) % PAD_CHOICES); break;
    case OPTION_SECOND: d->second_map = !d->second_map; break;
    case OPTION_GRAPHICS:
        if (modern_state(g, MODERN_GRAPHICS) == MODERN_PARTLY) way = 0; /* first all of the look he has */
        graphics_set(g, (GraphicsLook)((graphics_look(g) + GRAPHICS_COUNT + way) % GRAPHICS_COUNT));
        break;
    default: modern_set(g, modern_of(option), modern_state(g, modern_of(option)) != MODERN_ON); break;
    }
}

static char *put_number(char *at, int value) {
    if (value >= 10) at = put_number(at, value / 10);
    *at++ = (char)('0' + value % 10);
    return at;
}

void option_text(const Display *d, const Game *g, Option option, char text[OPTION_TEXT_MAX]) {
    static const char *const signals[SIGNAL_COUNT] = { "RF", "RCA", "SVHS", "RGB" };
    static const char *const pads[PAD_CHOICES] = { "Auto", "Xbox", "PlayStation", "Switch/SNES" };
    static const char *const looks[GRAPHICS_COUNT] = { "Original", "8-bit Enh", "16-Bit" };
    static const char *const states[] = { "Off", "Partly", "On" };
    const char *word;
    switch (option) {
    case OPTION_CRT: word = states[change_on(g, CHANGE_CRT) ? MODERN_ON : MODERN_OFF]; break;
    case OPTION_SIGNAL: word = signals[d->signal]; break;
    case OPTION_PICTURE: word = change_on(g, CHANGE_WIDE) ? "Wide" : "Original"; break;
    case OPTION_FULLSCREEN: word = d->fullscreen ? "Fullscreen" : "Window"; break;
    case OPTION_UPDATES: word = d->launcher ? "Launcher" : states[d->updates ? MODERN_ON : MODERN_OFF]; break;
    case OPTION_GRAPHICS: word = modern_state(g, MODERN_GRAPHICS) == MODERN_PARTLY ? states[MODERN_PARTLY] : looks[graphics_look(g)]; break;
    case OPTION_SECOND: word = states[d->second_map ? MODERN_ON : MODERN_OFF]; break;
    case OPTION_CONTROLLER: word = pads[d->pad]; break;
    case OPTION_BUTTONS:
    case OPTION_QUIT: word = ""; break;
    case OPTION_WINDOW: {
        const bool own = !d->window;
        char *at = put_number(text, own ? d->window_w : window_width(d->window, change_on(g, CHANGE_WIDE)));
        *at++ = 'x';
        *put_number(at, own ? d->window_h : window_height(d->window)) = 0;
        return;
    }
    default: word = states[modern_state(g, modern_of(option))]; break;
    }
    strcpy(text, word);
}

static const char *help(const Display *d, const Game *g, Option option) {
    static const char *const signals[SIGNAL_COUNT] = {
        "The antenna plug: snow, blur and wrong colors.", "The yellow plug: soft, with colored edges.",
        "Colors on their own wire: sharp, no fringes.", "Each color on its own wire: the clearest.",
    };
    static const char *const pads[PAD_CHOICES] = {
        "The game finds out which controller you have.", "A is the lower button, and X attacks.",
        "Cross is the lower button, and Square attacks.", "B is the lower button, and Y attacks.",
    };
    static const char *const looks[GRAPHICS_COUNT] = {
        "As the game looked on the NES.", "New art, bar and title, in the NES's colors.", "The new art in the colors of a 16-bit console.",
    };
    switch (option) {
    case OPTION_CRT: return change_on(g, CHANGE_CRT) ? "The glass and lines of an old television." : "Plain square dots.";
    case OPTION_SIGNAL: return change_on(g, CHANGE_CRT) ? signals[d->signal] : "Needs the CRT filter.";
    case OPTION_PICTURE: return change_on(g, CHANGE_WIDE) ? "Fills the screen, and shows more of wide rooms." : "The shape an NES has on a television, with bars.";
    case OPTION_FULLSCREEN: return "The whole screen, or a window on it.";
    case OPTION_WINDOW: return d->fullscreen ? "Only for a window." : "How large the window is.";
    case OPTION_GRAPHICS: return looks[graphics_look(g)];
    case OPTION_UPDATES: return "Asks on the title screen when there is a new version.";
    case OPTION_SECOND: return "The map on the other screen, not in the corner.";
    case OPTION_CONTROLLER: return pads[d->pad];
    case OPTION_BUTTONS: return "Choose the buttons and the keys yourself.";
    case OPTION_QUIT: return "Leaves this game. Save it first to keep it.";
    case OPTION_MUSIC: return "New arrangements, and music that plays on.";
    default: return "New rules, minimap and fixes. You can always save.";
    }
}

/* A machine without windows or a second screen has no rows for them. */
static bool listed(const Display *d, const Game *g, int option) {
    if (option == OPTION_QUIT) return change_on(g, CHANGE_QUIT);
    if (option == OPTION_FULLSCREEN || option == OPTION_WINDOW) return d->windows;
    return option != OPTION_SECOND || d->second;
}

/* That there is more above or below, beside the first or the last row that is shown. */
static void draw_more(int row, bool down, Color out[VIEW_H][VIEW_W]) {
    enum { MIDDLE = 236, HIGH = 4 };
    for (int y = 0; y < HIGH; y++)
        for (int x = -y; x <= y; x++) out[row * 8 + 2 + (down ? HIGH - 1 - y : y)][MIDDLE + x] = menu_palette[GOLD][2];
}

void render_options(const Display *d, const Game *g, Option chosen, bool away, bool sure, Color out[VIEW_H][VIEW_W]) {
    /* Ten rows at once; a longer list scrolls. With fewer there is a gap in it. */
    enum { FIRST = 4, SHOWN = 10, NAME_COL = 3, VALUE = 19, VALUE_W = 10, STEP = 2, HELP = 25, LINE = 28 };
    enum { LEFT = 8, RIGHT = 247, TOP = 26, MIDDLE = 191, BOTTOM = 237 };
    static const char *const name[OPTION_COUNT] = { "CRT Filter", "Signal", "Picture", "Display", "Window Size", "Second Screen", "Graphics", "Modern Music", "Modern Gameplay", "Find Updates", "Controller", "Set Buttons", "Quit to Title" };
    menu_draw_screen(menu_plain_name, menu_plain_block, out);
    menu_draw_frame(LEFT, TOP, RIGHT, MIDDLE - 1, true, out);
    menu_draw_frame(LEFT, MIDDLE, RIGHT, BOTTOM, true, out);
    int rows = 0, place = 0;
    for (int i = 0; i < OPTION_COUNT; i++) {
        if (i == (int)chosen && !away) place = rows;
        rows += listed(d, g, i);
    }
    const bool gap = rows < SHOWN;
    int above = place - SHOWN / 2; /* the rows that are scrolled out at the top */
    if (above > rows - SHOWN) above = rows - SHOWN;
    if (above < 0) above = 0;
    if (above) draw_more(FIRST, false, out);
    if (rows - above > SHOWN) draw_more(FIRST + (SHOWN - 1) * STEP, true, out);
    int row = FIRST - above * STEP;
    for (int i = 0; i < OPTION_COUNT; i++) {
        if (!listed(d, g, i)) continue;
        if (i == OPTION_GRAPHICS && gap) row++;
        if (row < FIRST || row > FIRST + (SHOWN - 1) * STEP) {
            row += STEP;
            continue;
        }
        const bool here = !away && i == (int)chosen;
        const int font = !option_there(d, g, (Option)i) ? DIM_TEXT : here ? GOLD_TEXT : WHITE_TEXT;
        char text[OPTION_TEXT_MAX];
        option_text(d, g, (Option)i, text);
        menu_draw_words(name[i], NAME_COL, row, font, out);
        const int length = menu_text_length(text), left = length > VALUE_W ? VALUE + VALUE_W - length : VALUE; /* a longer one starts sooner */
        menu_draw_words(text, left + (VALUE + VALUE_W - left - length) / 2, row, font, out);
        if (here) menu_draw_words(">", NAME_COL - 1, row, GOLD_TEXT, out);
        if (here && !option_acts((Option)i)) {
            menu_draw_words("<", left - 1, row, GOLD_TEXT, out);
            menu_draw_words(">", VALUE + VALUE_W, row, GOLD_TEXT, out);
        }
        row += STEP;
    }
    menu_draw_help(away ? "Down goes to the list." : sure ? "What you did since you last saved is lost." : help(d, g, chosen), HELP, out);
    if (away) return;
    const char *line = "Left and Right change it";
    if (chosen == OPTION_BUTTONS) line = SIGN_OK " Open    " SIGN_BACK " Back";
    if (chosen == OPTION_QUIT) line = sure ? "Quit?   " SIGN_OK " Yes   " SIGN_BACK " No" : SIGN_OK " Quit    " SIGN_BACK " Back";
    menu_draw_words(line, TEXT_COL, LINE, GOLD_TEXT, out);
}
