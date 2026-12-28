#include "console.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

enum { REPEAT_AFTER = 20, REPEAT_EVERY = 4 };

bool same_text(const char *a, const char *b) {
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    return !*a && !*b;
}

void console_open(Console *c) {
    c->open = true;
    c->before = 0xFF;
    c->held = 0;
    c->input[0] = 0;
    if (!c->line[CONSOLE_LINES - 1][0]) console_say(c, "Type help for the commands.");
}

void console_say(Console *c, const char *format, ...) {
    char text[1200];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    for (const char *at = text; *at;) {
        size_t count = strcspn(at, "\n");
        if (count > CONSOLE_WIDTH)
            for (count = CONSOLE_WIDTH; count > 1 && at[count] != ' '; count--) {}
        if (count == 1 && at[1] && at[1] != ' ' && at[1] != '\n') count = strlen(at) < CONSOLE_WIDTH ? strlen(at) : CONSOLE_WIDTH; /* one long word */
        memmove(c->line[0], c->line[1], sizeof c->line - sizeof c->line[0]);
        snprintf(c->line[CONSOLE_LINES - 1], sizeof c->line[0], "%.*s", (int)count, at);
        at += count;
        if (*at == ' ' || *at == '\n') at++;
    }
}

const char *console_help(const Console *c) {
    if (c->row == ROW_ALL_NEW) return "Everything the new game's way.";
    if (c->row == ROW_ALL_ORIGINAL) return "Everything the original's way, as far as there is a switch for it.";
    if (c->row == ROW_MUTE) return "No music and no effects are heard. The game goes on as with them. --mute starts it like this.";
    return change_info[c->row - ROW_FIRST_CHANGE].help;
}

static void set(Console *c, Game *g, Change change, bool on) {
    change_set(g, change, on);
    console_say(c, "%s: %s", change_info[change].name, on ? "new" : "original");
}

static void set_all(Console *c, Game *g, bool on) {
    change_set_all(g, on);
    console_say(c, on ? "Everything is new." : "Everything is the original's.");
}

static void set_mute(Console *c, bool on) {
    c->mute = on;
    console_say(c, on ? "All sound is off." : "The sound is back.");
}

static void flip(Console *c, Game *g) {
    if (c->row == ROW_MUTE) set_mute(c, !c->mute);
    else if (c->row < ROW_FIRST_CHANGE) set_all(c, g, c->row == ROW_ALL_NEW);
    else set(c, g, (Change)(c->row - ROW_FIRST_CHANGE), !change_on(g, (Change)(c->row - ROW_FIRST_CHANGE)));
}

void console_step(Console *c, Game *g, const Rom *rom, uint8_t buttons) {
    (void)rom;
    const uint8_t fresh = buttons & (uint8_t)~c->before, way = buttons & (BTN_UP | BTN_DOWN);
    c->held = way && way == (c->before & (BTN_UP | BTN_DOWN)) ? (uint8_t)(c->held + 1) : 0;
    if (c->held == REPEAT_AFTER + REPEAT_EVERY) c->held = REPEAT_AFTER;
    c->before = buttons;
    const uint8_t move = c->held == REPEAT_AFTER ? way : fresh;
    if (move & BTN_UP) c->row = (c->row + CONSOLE_ROWS - 1) % CONSOLE_ROWS;
    else if (move & BTN_DOWN) c->row = (c->row + 1) % CONSOLE_ROWS;
    else if (fresh & BTN_A) flip(c, g);
    else if (fresh & (BTN_LEFT | BTN_RIGHT) && c->row == ROW_MUTE) set_mute(c, fresh & BTN_RIGHT);
    else if (fresh & (BTN_LEFT | BTN_RIGHT) && c->row >= ROW_FIRST_CHANGE) set(c, g, (Change)(c->row - ROW_FIRST_CHANGE), fresh & BTN_RIGHT);
    else if (fresh & (BTN_B | BTN_START)) c->open = false;
}

void console_type(Console *c, const char *text) {
    size_t length = strlen(c->input);
    for (; *text && length < CONSOLE_INPUT - 1; text++)
        if (*text >= ' ' && *text < 127 && *text != '`' && *text != '~') c->input[length++] = *text;
    c->input[length] = 0;
}

void console_key(Console *c, Game *g, const Rom *rom, ConsoleKey key) {
    const size_t length = strlen(c->input);
    if (key == CONSOLE_ERASE) {
        if (length) c->input[length - 1] = 0;
    } else if (key == CONSOLE_REPEAT) {
        memcpy(c->input, c->last, sizeof c->input);
    } else if (!length) {
        flip(c, g);
    } else {
        memcpy(c->last, c->input, sizeof c->last);
        c->input[0] = 0;
        console_run(c, g, rom, c->last);
    }
}

/* The switch that is no change from the original. */
static bool run_mute(Console *c, const char *name, const char *rest) {
    if (!same_text(name, "mute")) return false;
    c->row = ROW_MUTE;
    if (!*rest) set_mute(c, !c->mute);
    else if (same_text(rest, "on")) set_mute(c, true);
    else if (same_text(rest, "off")) set_mute(c, false);
    else console_say(c, "Say mute on or mute off.");
    return true;
}

/* A switch by its name: on or new, off or original, or nothing to flip it. */
static bool run_switch(Console *c, Game *g, const char *name, const char *rest) {
    for (int i = 0; i < CHANGE_COUNT; i++) {
        if (!same_text(name, change_info[i].name)) continue;
        c->row = ROW_FIRST_CHANGE + i;
        if (!*rest) set(c, g, (Change)i, !change_on(g, (Change)i));
        else if (same_text(rest, "on") || same_text(rest, "new")) set(c, g, (Change)i, true);
        else if (same_text(rest, "off") || same_text(rest, "original")) set(c, g, (Change)i, false);
        else console_say(c, "%s\nSay %s new or %s original.", change_info[i].help, name, name);
        return true;
    }
    return false;
}

void console_run(Console *c, Game *g, const Rom *rom, const char *command) {
    char name[CONSOLE_INPUT], rest[CONSOLE_INPUT];
    while (*command == ' ') command++;
    size_t length = strcspn(command, " ");
    if (!length) return;
    if (length >= sizeof name) length = sizeof name - 1;
    snprintf(name, sizeof name, "%.*s", (int)length, command);
    command += length;
    while (*command == ' ') command++;
    snprintf(rest, sizeof rest, "%s", command);
    for (size_t end = strlen(rest); end && rest[end - 1] == ' '; end--) rest[end - 1] = 0;
    console_say(c, "> %s %s", name, rest);
    if (same_text(name, "original") || same_text(name, "new")) set_all(c, g, same_text(name, "new"));
    else if (!run_mute(c, name, rest) && !run_switch(c, g, name, rest) && !command_run(c, g, rom, name, rest)) console_say(c, "There is no %s. Type help.", name);
}

void console_tick(const Console *c, Game *g) {
    if (c->safe) g->inv.spell[SPELL_BLUE_NECKLACE] = 1; /* which never wears off then */
}
