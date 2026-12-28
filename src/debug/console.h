/* The debug console: a list of switches, one for each change from the original, and a
 * line to type commands on. The game waits while it is open. How it looks is apart, in
 * platform/overlay.c. */
#pragma once
#include "game/game.h"

/* The list: two rows that set everything, the one that mutes, then the switches in the order of changes.def. */
enum { ROW_ALL_NEW, ROW_ALL_ORIGINAL, ROW_MUTE, ROW_FIRST_CHANGE, CONSOLE_ROWS = ROW_FIRST_CHANGE + CHANGE_COUNT };

enum { CONSOLE_WIDTH = 34, CONSOLE_LINES = 15, CONSOLE_INPUT = 64 };

typedef struct {
    bool open;
    int row;
    uint8_t before, held;
    char input[CONSOLE_INPUT], last[CONSOLE_INPUT]; /* being typed, and the command before it */
    char line[CONSOLE_LINES][CONSOLE_WIDTH + 1];    /* what it said, the latest at the end */
    bool safe; /* nothing hurts the prince */
    bool mute; /* no sound is heard. Not a change from the original, so "new" and "original" leave it alone */
    bool went; /* a command took him somewhere, so the title is over; whoever shows it clears this */
    bool (*load)(Game *game, const Rom *rom); /* goes on with the saved game; NULL where none is kept */
} Console;

void console_open(Console *console);

/* One step with the controller's buttons, and the arrow keys: up and down move, left is the
 * original's way, right the new one, A flips and B closes. */
void console_step(Console *console, Game *game, const Rom *rom, uint8_t buttons);

typedef enum { CONSOLE_ENTER, CONSOLE_ERASE, CONSOLE_REPEAT /* brings back the last command */ } ConsoleKey;
void console_type(Console *console, const char *text);
void console_key(Console *console, Game *game, const Rom *rom, ConsoleKey key);

void console_run(Console *console, Game *game, const Rom *rom, const char *command);

/* Before each step of the game, for what stays in effect. */
void console_tick(const Console *console, Game *game);

/* Adds to what it said, over several lines if need be. */
void console_say(Console *console, const char *format, ...);

/* The help for the highlighted row. */
const char *console_help(const Console *console);

/* commands.c: false if there is no such command. */
bool command_run(Console *console, Game *game, const Rom *rom, const char *name, const char *rest);
bool same_text(const char *a, const char *b); /* whatever the case */
