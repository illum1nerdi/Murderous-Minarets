#include "settings.h"

#include <SDL3/SDL.h>

#include "folder.h"

static const char *chosen;

void settings_at(const char *path) { chosen = path; }

/* To be freed. */
static char *file_path(void) {
    if (chosen) return SDL_strdup(chosen);
    char *path = NULL, *folder = data_folder();
    if (folder && SDL_asprintf(&path, "%soptions.txt", folder) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

static const char *const SIGNALS[SIGNAL_COUNT] = { "rf", "rca", "svhs", "rgb" };
static const char *const MODERNS[MODERN_COUNT] = { "modern graphics", "modern music", "modern gameplay" };

static const char *const PADS[PAD_CHOICES] = { "auto", "xbox", "playstation", "nintendo" };
static const char *const SIDE_WORDS[CONTROL_SIDES] = { "button", "key" }; /* "key attack=Z" and, for a second one, "key attack 2=Space" */

/* What makes no sense is found by controls_fit once all are read. */
static void read_control(Controls *c, const char *name, const char *value) {
    for (int side = 0; side < CONTROL_SIDES; side++) {
        const size_t length = SDL_strlen(SIDE_WORDS[side]);
        if (SDL_strncasecmp(name, SIDE_WORDS[side], length) || name[length] != ' ') continue;
        for (int action = 0; action < ACTION_COUNT; action++) {
            const char *wanted = action_name((Action)action), *rest = name + length + 1;
            const size_t count = SDL_strlen(wanted);
            if (SDL_strncasecmp(rest, wanted, count)) continue;
            uint16_t *code = c->code[side][action];
            if (!rest[count]) code[0] = code_named((ControlSide)side, value), code[1] = 0;
            else if (SDL_strcmp(rest + count, " 2") == 0) code[1] = code_named((ControlSide)side, value);
        }
    }
}

static void read_switch(const char *value, bool *on) {
    if (SDL_strcasecmp(value, "on") == 0) *on = true;
    if (SDL_strcasecmp(value, "off") == 0) *on = false;
}

static void read_line(Settings *s, const char *name, const char *value) {
    if (SDL_strcasecmp(name, "crt") == 0) read_switch(value, &s->crt);
    if (SDL_strcasecmp(name, "picture") == 0) s->wide = SDL_strcasecmp(value, "original") != 0;
    if (SDL_strcasecmp(name, "fullscreen") == 0) read_switch(value, &s->fullscreen);
    if (SDL_strcasecmp(name, "16-bit colors") == 0) read_switch(value, &s->sixteen);
    if (SDL_strcasecmp(name, "updates") == 0) read_switch(value, &s->updates);
    if (SDL_strcasecmp(name, "second screen") == 0) {
        if (SDL_strcasecmp(value, "on") == 0) s->second = SECOND_MAP_ON;
        if (SDL_strcasecmp(value, "off") == 0) s->second = SECOND_MAP_OFF;
    }
    if (SDL_strcasecmp(name, "window") == 0) {
        const int window = SDL_atoi(value);
        if (window >= WINDOW_LEAST && window <= WINDOW_MOST) s->window = window;
    }
    if (SDL_strcasecmp(name, "signal") == 0)
        for (int i = 0; i < SIGNAL_COUNT; i++)
            if (SDL_strcasecmp(value, SIGNALS[i]) == 0) s->signal = (SignalQuality)i;
    if (SDL_strcasecmp(name, "controller") == 0)
        for (int i = 0; i < PAD_CHOICES; i++)
            if (SDL_strcasecmp(value, PADS[i]) == 0) s->pad = (PadChoice)i;
    read_control(&s->controls, name, value);
    for (int i = 0; i < MODERN_COUNT; i++)
        if (SDL_strcasecmp(name, MODERNS[i]) == 0) read_switch(value, &s->modern[i]);
}

Settings settings_load(void) {
    Settings s = SETTINGS_USUAL;
    for (int side = 0; side < CONTROL_SIDES; side++) controls_usual(&s.controls, (ControlSide)side);
    char *path = file_path(), *text = path ? SDL_LoadFile(path, NULL) : NULL, *rest = NULL;
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &rest) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &rest)) {
        char *value = SDL_strchr(line, '=');
        if (!value) continue;
        *value++ = 0;
        read_line(&s, line, value);
    }
    SDL_free(text);
    SDL_free(path);
    for (int side = 0; side < CONTROL_SIDES; side++)
        if (!controls_fit(&s.controls, (ControlSide)side)) controls_usual(&s.controls, (ControlSide)side);
    return s;
}

/* Only a side he changed, so that the others follow if the usual ones ever do. */
static void write_controls(const Controls *c, char *text, size_t size) {
    Controls usual;
    for (int side = 0; side < CONTROL_SIDES; side++) {
        controls_usual(&usual, (ControlSide)side);
        if (SDL_memcmp(usual.code[side], c->code[side], sizeof usual.code[side]) == 0) continue;
        for (int action = 0; action < ACTION_COUNT; action++)
            for (int i = 0; i < CODES; i++) {
                const uint16_t code = c->code[side][action][i];
                const size_t at = SDL_strlen(text);
                if (code) SDL_snprintf(text + at, size - at, "%s %s%s=%s\n", SIDE_WORDS[side], action_name((Action)action), i ? " 2" : "", code_name((ControlSide)side, code));
            }
    }
}

void settings_store(const Settings *s) {
    char text[2000];
#define WORD(on) ((on) ? "on" : "off")
    SDL_snprintf(text, sizeof text, "crt=%s\nsignal=%s\npicture=%s\nfullscreen=%s\nwindow=%d\n%s=%s\n%s=%s\n%s=%s\nupdates=%s\n%s",
                 WORD(s->crt), SIGNALS[s->signal], s->wide ? "wide" : "original", WORD(s->fullscreen), s->window, MODERNS[MODERN_GRAPHICS], WORD(s->modern[MODERN_GRAPHICS]),
                 MODERNS[MODERN_MUSIC], WORD(s->modern[MODERN_MUSIC]), MODERNS[MODERN_GAMEPLAY], WORD(s->modern[MODERN_GAMEPLAY]), WORD(s->updates),
                 s->second == SECOND_MAP_USUAL ? "" : s->second == SECOND_MAP_ON ? "second screen=on\n" : "second screen=off\n");
#undef WORD
    const size_t at = SDL_strlen(text);
    SDL_snprintf(text + at, sizeof text - at, "16-bit colors=%s\ncontroller=%s\n", s->sixteen ? "on" : "off", PADS[s->pad]);
    write_controls(&s->controls, text, sizeof text);
    char *path = file_path();
    if (!path || !replace_file(path, text, SDL_strlen(text))) SDL_Log("The options could not be kept: %s", SDL_GetError());
    SDL_free(path);
}
