#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "game/ending.h"
#include "game/dungeonmap.h"
#include "game/menu.h"
#include "game/minimap.h"
#include "game/status.h"
#include "game/worldmap.h"
#include "platform/input.h"
#include "platform/screen.h"

#define TITLE "Murderous Minarets"

/* The original steps once per NES picture. */
static const double STEP_SECONDS = 1.0 / 60.0988;

static Rom rom;
static Game game;
static uint8_t view[VIEW_H][VIEW_W];

/* The game waits while a map is open. In a dungeon that is the dungeon's own map
 * first, and A switches between it and the world map. */
static bool map_open, dungeon_map;
static WorldmapView map_view;

/* Another look can be put here. */
static Menu menu = { .look = &menu_look_armory };

static bool try_rom(const char *path, const char **error) {
    size_t size = 0;
    void *data = SDL_LoadFile(path, &size);
    if (!data) {
        *error = "The file could not be opened.";
        return false;
    }
    const bool ok = rom_load(&rom, data, size, error);
    SDL_free(data);
    return ok;
}

static bool try_folder(const char *folder, const char **error) {
    int count = 0;
    bool ok = false;
    char **names = SDL_GlobDirectory(folder, "*.nes", SDL_GLOB_CASEINSENSITIVE, &count);
    for (int i = 0; names && i < count && !ok; i++) {
        char *path = NULL;
        if (SDL_asprintf(&path, "%s/%s", folder, names[i]) < 0) continue;
        ok = try_rom(path, error);
        SDL_free(path);
    }
    SDL_free(names);
    return ok;
}

/* The given path, else a .nes file in rom/ here, beside the program, or one folder up from it. */
static bool find_rom(const char *path, const char **error) {
    *error = "Put your Deadly Towers (USA) .nes file in a folder named \"rom\" beside the program.";
    if (path) return try_rom(path, error);
    if (try_folder("rom", error)) return true;
    static const char *const places[] = { "rom", "../rom" };
    for (size_t i = 0; i < SDL_arraysize(places); i++) {
        char *folder = NULL;
        if (SDL_asprintf(&folder, "%s%s", SDL_GetBasePath(), places[i]) < 0) continue;
        const bool ok = try_folder(folder, error);
        SDL_free(folder);
        if (ok) return true;
    }
    return false;
}

static void set_title(SDL_Window *window, const Input *input) {
    char title[200];
    const char *pad = input_pad_name(input);
    SDL_snprintf(title, sizeof title, pad ? TITLE " - %s" : TITLE, pad);
    SDL_SetWindowTitle(window, title);
}

/* --selftest: plays through a virtual controller, to check the whole input path. */
typedef struct {
    bool on;
    int step;
    SDL_JoystickID id;
    SDL_Joystick *stick;
    int start_x, stick_x;
    bool threw;
    int map_scroll;
} SelfTest;

static bool selftest_begin(SelfTest *t) {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Test Controller";
    t->id = SDL_AttachVirtualJoystick(&desc);
    t->stick = t->id ? SDL_OpenJoystick(t->id) : NULL;
    return t->stick != NULL;
}

/* Returns -1 while running, else the exit code. */
static int selftest_step(SelfTest *t) {
    const int walked = game.screen * 256 + game.scroll + game.x;
    switch (t->step++) {
    case 10: t->start_x = walked; SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true); break;
    case 40: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false); break;
    case 50: t->stick_x = walked; SDL_SetJoystickVirtualAxis(t->stick, SDL_GAMEPAD_AXIS_LEFTX, 32767); break;
    case 80: SDL_SetJoystickVirtualAxis(t->stick, SDL_GAMEPAD_AXIS_LEFTX, 0); break;
    case 90: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, true); break;
    case 95: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, false); break;
    case 100: {
        const int pad = t->stick_x - t->start_x, analog = walked - t->stick_x;
        t->threw = game.sword.active;
        SDL_Log("selftest: d-pad moved %d, stick moved %d, sword %s", pad, analog, t->threw ? "thrown" : "missing");
        if (pad <= 20 || analog <= 20 || !t->threw) return 1;
        break;
    }
    case 110: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_BACK, true); break;
    case 115: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_BACK, false); break;
    case 125:
        t->map_scroll = map_view.scroll;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_UP, true);
        break;
    case 160: {
        const bool ok = map_open && map_view.scroll < t->map_scroll;
        SDL_Log("selftest: map %s, scrolled %d", map_open ? "open" : "missing", t->map_scroll - map_view.scroll);
        if (!ok) return 1;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_UP, false);
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_BACK, true);
        break;
    }
    case 165: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_BACK, false); break;
    case 170: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true); break;
    case 175: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 180: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true); break;
    case 190: {
        const bool ok = !map_open && menu.open == MENU_STATUS && menu.place == 1;
        SDL_Log("selftest: status screen %s", ok ? "open, moved to the second item" : "missing");
        return ok ? 0 : 1;
    }
    default: break;
    }
    return -1;
}

int main(int argc, char **argv) {
    const char *rom_path = NULL, *screenshot = NULL, *error = NULL;
    bool no_crt = false, old_art = false;
    SelfTest test = { 0 };
    for (int i = 1; i < argc; i++) {
        if (SDL_strcmp(argv[i], "--selftest") == 0) test.on = true;
        else if (SDL_strcmp(argv[i], "--no-crt") == 0) no_crt = true;
        else if (SDL_strcmp(argv[i], "--old-art") == 0) old_art = true;
        else if (SDL_strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) screenshot = argv[++i];
        else rom_path = argv[i];
    }
    SDL_SetAppMetadata(TITLE, "0.1.0", NULL);
    if (test.on) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); /* its window stays hidden */
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL could not start: %s", SDL_GetError());
        return 1;
    }
    if (!find_rom(rom_path, &error)) {
        if (test.on) SDL_Log("%s", error);
        else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, error, NULL);
        SDL_Quit();
        return 1;
    }
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    if (!SDL_CreateWindowAndRenderer(TITLE, VIEW_W * 32 / 7, VIEW_H * 4,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (test.on ? SDL_WINDOW_HIDDEN : 0),
                                     &window, &renderer)) {
        SDL_Log("Could not open a window: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    Screen screen;
    if (!screen_open(&screen, renderer)) {
        SDL_Log("Could not create the picture: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    if (no_crt) screen.settings.crt = false;
    SDL_HideCursor();

    Input input = { 0 };
    game.seed = (uint32_t)SDL_GetPerformanceCounter() | 1;
    game.new_art = !old_art;
    game_start(&game, &rom);
    int result = 0;
    bool running = true, paused = false;
    uint8_t before = 0;
    if (test.on && !selftest_begin(&test)) {
        SDL_Log("selftest: no virtual controller: %s", SDL_GetError());
        result = 1;
        running = false;
    }

    Uint64 last = SDL_GetTicksNS();
    double due = 0;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            input_event(&input, &event);
            if (event.type == SDL_EVENT_QUIT) running = false;
            if (event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED) set_title(window, &input);
            if (event.type == SDL_EVENT_GAMEPAD_REMOVED && !test.on) paused = true;
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                const bool alt_enter = event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT);
                if (event.key.scancode == SDL_SCANCODE_ESCAPE) running = false;
                if (event.key.scancode == SDL_SCANCODE_F9) game.new_art = !game.new_art;
                if (event.key.scancode == SDL_SCANCODE_F10) screen.settings.crt = !screen.settings.crt;
                if (event.key.scancode == SDL_SCANCODE_F11 || alt_enter)
                    SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
            }
        }
        const Uint64 now = SDL_GetTicksNS();
        due += (double)(now - last) / 1e9;
        last = now;
        if (due > 0.1) due = 0.1; /* after a stall, carry on instead of racing to catch up */
        for (; due >= STEP_SECONDS && running; due -= STEP_SECONDS) {
            const uint8_t buttons = input_take(&input);
            const uint8_t fresh = buttons & (uint8_t)~before;
            before = buttons;
            const bool menu_was_open = menu.open != MENU_CLOSED;
            if (menu.open) {
                menu_step(&menu, &game, &rom, buttons);
            } else if (map_open) {
                worldmap_step(&map_view, dungeon_map ? 0 : buttons);
                if (fresh & BTN_A && in_dungeon(&game)) dungeon_map = !dungeon_map;
                if (fresh & (BTN_SELECT | BTN_START | BTN_B)) map_open = false;
            } else if (paused) { /* a controller was unplugged */
                if (fresh & BTN_START) paused = false;
            } else if (fresh & BTN_SELECT && !in_throne_room(&game)) {
                map_open = true;
                dungeon_map = in_dungeon(&game);
                worldmap_open(&map_view, &game);
            } else if (fresh & BTN_START) {
                menu_open_status(&menu, &game);
            } else if (fresh & BTN_A) {
                menu_open_shop(&menu, &game);
            }
            if (!paused && !map_open && !menu_was_open && !menu.open) game_step(&game, &rom, buttons);
            if (test.on && (result = selftest_step(&test)) >= 0) running = false;
        }
        if (map_open) {
            if (dungeon_map) render_dungeonmap(&game, map_view.clock, view);
            else render_worldmap(&game, &map_view, view);
        } else {
            render_game(&game, &rom, view);
            render_menu(&menu, &game, &rom, view);
            if (!menu.open && !in_throne_room(&game)) {
                render_minimap(&game, view);
                render_status(&game, view);
            }
        }
        screen_draw(&screen, view, game.clock, paused && !map_open ? 0.44f : 1.0f);
        if (!running && screenshot) {
            SDL_Surface *shot = SDL_RenderReadPixels(renderer, NULL);
            if (!shot || !SDL_SavePNG(shot, screenshot)) SDL_Log("Screenshot failed: %s", SDL_GetError());
            SDL_DestroySurface(shot);
        }
        SDL_RenderPresent(renderer);
    }

    if (test.stick) SDL_CloseJoystick(test.stick);
    input_close(&input);
    screen_close(&screen);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
