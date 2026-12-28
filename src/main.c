#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "debug/console.h"
#include "game/buttons.h"
#include "game/ending.h"
#include "game/dungeonmap.h"
#include "game/menu.h"
#include "game/minimap.h"
#include "game/savemenu.h"
#include "game/status.h"
#include "game/title.h"
#include "game/worldmap.h"
#include "platform/askrom.h"
#include "platform/audio.h"
#include "platform/icon.h"
#include "platform/input.h"
#include "platform/overlay.h"
#include "platform/romfile.h"
#include "platform/savefile.h"
#include "platform/screen.h"
#include "platform/suspend.h"
#include "platform/touch.h"

#define TITLE "Murderous Minarets"

/* What the program ends with when the ROM it was given is not the right one;
 * recomplauncher.json has the words for it. */
enum { EXIT_BAD_ROM = 20 };

#ifdef SDL_PLATFORM_ANDROID
static const bool PHONE = true;
#else
static const bool PHONE = false;
#endif

/* The original steps once per NES picture. */
static const double STEP_SECONDS = 1.0 / 60.0988;

static Rom rom;
static Game game;
static uint8_t view[VIEW_H][VIEW_W];

/* The game waits while a map is open. In a dungeon that is the dungeon's own map
 * first, and A switches between it and the world map. */
static bool map_open, dungeon_map;
static WorldmapView map_view;

/* What the map says about saving, and for how many more steps. */
static SaveNote save_note;
static int save_note_slot;
static int save_note_left;

static Title title;

/* The list of saves, over the title. */
static SaveMenu load_menu;
static bool load_open;

/* The game waits until Start: a controller was unplugged, or a phone showed something else. */
static bool paused;

static Touch touch;

static Console console = { .load = savefile_load_latest };

static Sound sound;
static Audio audio;

/* Another look can be put here. */
static Menu menu = { .look = &menu_look_ledger };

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

#define SELFTEST_SAVE "selftest.sav"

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
    case 2: case 6: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true); break; /* the title, then a new game */
    case 4: case 8: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 10:
        SDL_Log("selftest: title %s", title.open ? "still open" : "left for a new game");
        if (title.open) return 1;
        t->start_x = walked; SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true); break;
    case 40: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false); break;
    case 50: t->stick_x = walked; SDL_SetJoystickVirtualAxis(t->stick, SDL_GAMEPAD_AXIS_LEFTX, 32767); break;
    case 80: SDL_SetJoystickVirtualAxis(t->stick, SDL_GAMEPAD_AXIS_LEFTX, 0); break;
    case 90: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_WEST, true); break;
    case 95: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_WEST, false); break;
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
    case 135: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_EAST, true); break;
    case 140: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_EAST, false); break;
    case 150: {
        const bool ok = map_open && save_note == SAVE_NOTE_DONE && savefile_exists() && savefile_load(&game, &rom, 0);
        SDL_Log("selftest: game %s", ok ? "saved and loaded" : "not saved");
        if (!ok) return 1;
        break;
    }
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
        if (!ok) return 1;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false);
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true);
        break;
    }
    case 195: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 200: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true); break;
    case 205: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true); break;
    case 210: /* down to "Everything original" */
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, false);
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false);
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
        break;
    case 215: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false); break;
    case 220: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, true); break;
    case 230: {
        const bool ok = !menu.open && console.open && !change_on(&game, CHANGE_GRAPHICS) && !change_on(&game, CHANGE_MINIMAP);
        SDL_Log("selftest: debug console %s", ok ? "open, set everything to the original" : "missing");
        if (!ok) return 1;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, false);
        console.open = false;
        game_start(&game, &rom);
        title_open(&title, &game, savefile_exists());
        break;
    }
    case 235: case 245: case 275: case 285: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true); break;
    case 240: case 250: case 280: case 290: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 255: {
        const bool ok = !title.open && game.own_slot == 1;
        SDL_Log("selftest: Continue %s", ok ? "loads the saved game" : "fails");
        if (!ok || !savefile_store(&game, 2)) return 1;
        game_start(&game, &rom);
        title_open(&title, &game, true);
        break;
    }
    case 260: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true); break;
    case 263: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 266: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true); break;
    case 270: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false); break;
    case 283:
        SDL_Log("selftest: Load %s", load_open ? "lists the saves" : "fails");
        if (!load_open) return 1;
        break;
    case 295: { /* the one saved last is highlighted */
        const bool ok = !title.open && !load_open && game.own_slot == 3;
        SDL_Log("selftest: the third slot %s", ok ? "is loaded" : "is not loaded");
        return ok ? 0 : 1;
    }
    default: break;
    }
    return -1;
}

static bool has_dungeon_map(void) { return in_dungeon(&game) && change_on(&game, CHANGE_DUNGEON_MAP); }
static bool has_both_maps(void) { return has_dungeon_map() && change_on(&game, CHANGE_WORLD_MAP); }

/* B on a map. If every slot holds another game, he is asked, and has to press it again. */
static void save_from_map(void) {
    enum { SHOWN = 120, ASKED = 300 };
    const SaveAnswer answer = save_check(&game);
    SaveSlot slot[SAVE_SLOTS];
    bool asks;
    savefile_slots(slot);
    save_note_slot = save_pick(&game, slot, &asks);
    if (answer != SAVE_READY) save_note = answer == SAVE_TAKE_BELL ? SAVE_NOTE_TAKE_BELL : SAVE_NOTE_NOT_NOW;
    else if (asks && save_note != SAVE_NOTE_REPLACE) save_note = SAVE_NOTE_REPLACE;
    else save_note = savefile_store(&game, save_note_slot) ? SAVE_NOTE_DONE : SAVE_NOTE_FAILED;
    if (save_note == SAVE_NOTE_DONE) game.effect = SOUND_FOUND;
    save_note_left = save_note == SAVE_NOTE_REPLACE ? ASKED : SHOWN;
}

/* The title's choice, if he made one. */
static void leave_title(TitleChoice choice) {
    if (choice == TITLE_NEW_GAME) game_start(&game, &rom);
    else if (choice == TITLE_CONTINUE && !savefile_load_latest(&game, &rom)) title_open(&title, &game, savefile_exists());
    else if (choice == TITLE_LOAD) {
        SaveSlot slot[SAVE_SLOTS];
        savefile_slots(slot);
        savemenu_open(&load_menu, SAVEMENU_LOAD, &game, slot);
        load_open = true;
    }
}

static void step_load_menu(uint8_t buttons) {
    const SaveMenuAsk ask = savemenu_step(&load_menu, &game, buttons);
    if (ask == ASK_BACK) load_open = false;
    if (ask != ASK_LOAD) return;
    if (savefile_load(&game, &rom, load_menu.place)) {
        load_open = title.open = false;
        return;
    }
    SaveSlot slot[SAVE_SLOTS];
    savefile_slots(slot);
    savemenu_answer(&load_menu, &game, false, slot);
}

/* Whether the face buttons confirm and go back, or attack and raise the shield. A shop
 * is no place for either of those, so there they already do what its counter wants. */
static bool on_screen(void) {
    return console.open || title.open || menu.open || map_open || shop_here(&game) >= 0 || ending_fills_view(&game);
}

/* The buttons on the glass are A and B. */
static void show_buttons(const Input *input) {
    ButtonStyle style;
    const bool known = input_style(input, &style), glass = touch.on && touch.shown;
    buttons_show(glass ? BUTTONS_TOUCH : style, known);
}

/* Keys for the open console. False for those that do what they always do. */
static bool console_event(const SDL_Event *event) {
    if (event->type == SDL_EVENT_TEXT_INPUT) {
        console_type(&console, event->text.text);
        return true;
    }
    if (event->type != SDL_EVENT_KEY_DOWN || event->key.mod & SDL_KMOD_ALT) return false;
    switch (event->key.scancode) {
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
        if (!event->key.repeat) console_key(&console, &game, &rom, CONSOLE_ENTER);
        return true;
    case SDL_SCANCODE_BACKSPACE: console_key(&console, &game, &rom, CONSOLE_ERASE); return true;
    case SDL_SCANCODE_TAB: console_key(&console, &game, &rom, CONSOLE_REPEAT); return true;
    case SDL_SCANCODE_ESCAPE: console.open = false; return true;
    default: return false;
    }
}

/* The phone shows something else. The game stands still from here on, so it is kept at once. */
static bool SDLCALL app_event(void *data, SDL_Event *event) {
    (void)data;
    if (event->type != SDL_EVENT_WILL_ENTER_BACKGROUND) return true;
    const bool playing = !title.open;
    suspend_store(&game, playing);
    if (playing && !map_open && !menu.open && !console.open) paused = true;
    touch_release(&touch);
    return true;
}

/* A phone's Back: closes what is open, else opens the status screen, which pauses. */
static uint8_t go_back(SDL_Window *window) {
    if (console.open) console.open = false;
    else if (title.open && load_open) return BTN_B;
    else if (title.open) SDL_MinimizeWindow(window);
    else if (map_open) return BTN_SELECT;
    else if (menu.open == MENU_SHOP) return BTN_B;
    else if (!paused) return BTN_START;
    return 0;
}

/* What the step asked for, and the next sixtieth of a second of sound. */
static void play_sound(bool paused) {
    sound.flows = change_on(&game, CHANGE_MUSIC);
    sound.clean = change_on(&game, CHANGE_TUNES);
    sound.arranged = change_on(&game, CHANGE_NEW_MUSIC);
    sound_music(&sound, &rom, game.jingle);
    sound_music(&sound, &rom, game.music);
    sound_effect(&sound, &rom, game.effect);
    game.jingle = game.music = game.effect = SOUND_NONE;
    sound_mute(&sound, menu.open || paused || shop_here(&game) >= 0);
    sound_step(&sound, &rom);
    audio_step(&audio, &sound);
}

int main(int argc, char **argv) {
    const char *rom_path = NULL, *screenshot = NULL, *save_path = NULL, *error = NULL;
    bool no_crt = false, old_art = false, touch_on = PHONE;
    /* RecompLauncher's view for a television and a controller. */
    const char *mode = SDL_getenv("RECOMPLAUNCHER_MODE");
    bool fullscreen = PHONE || (mode && SDL_strcmp(mode, "bigpicture") == 0);
    TouchPad touch_pad = TOUCH_PAD_CROSS;
    SelfTest test = { 0 };
    for (int i = 1; i < argc; i++) {
        if (SDL_strcmp(argv[i], "--selftest") == 0) test.on = true;
        else if (SDL_strcmp(argv[i], "--no-crt") == 0) no_crt = true;
        else if (SDL_strcmp(argv[i], "--old-art") == 0) old_art = true;
        else if (SDL_strcmp(argv[i], "--fullscreen") == 0) fullscreen = true;
        else if (SDL_strcmp(argv[i], "--windowed") == 0) fullscreen = false;
        else if (SDL_strcmp(argv[i], "--game") == 0 && i + 1 < argc) rom_path = argv[++i];
        else if (SDL_strcmp(argv[i], "--touch") == 0) touch_on = true; /* the mouse is the finger */
        else if (SDL_strcmp(argv[i], "--touch-stick") == 0) touch_pad = TOUCH_PAD_STICK;
        else if (SDL_strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) screenshot = argv[++i];
        else if (SDL_strcmp(argv[i], "--save") == 0 && i + 1 < argc) save_path = argv[++i];
        else if (SDL_strcmp(argv[i], "--rom-home") == 0 && i + 1 < argc) romfile_at(argv[++i]);
        else rom_path = argv[i];
    }
    SDL_SetAppMetadata(TITLE, "0.1.0", "MurderousMinarets");
    if (test.on) { /* never the player's own save */
        savefile_at(SELFTEST_SAVE);
        savefile_remove_all();
    } else {
        savefile_at(save_path);
    }
    if (test.on) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); /* its window stays hidden */
    if (touch_on) {
        touch_open(&touch, touch_pad);
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
        if (!PHONE) SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "1");
    }
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL could not start: %s", SDL_GetError());
        return 1;
    }
    /* Asked for only when nobody said which one: a program that starts this one gets its answer at once. */
    const bool found = romfile_find(&rom, rom_path, &error);
    if (!found && (rom_path || test.on)) {
        if (!error) error = "There is no ROM file.";
        const bool launcher = rom_path && SDL_getenv("RECOMPLAUNCHER"); /* it tells the player itself */
        if (test.on || launcher) SDL_Log("%s", error);
        else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, error, NULL);
        SDL_Quit();
        return rom_path ? EXIT_BAD_ROM : 1;
    }
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    if (!SDL_CreateWindowAndRenderer(TITLE, VIEW_W * 32 / 7, VIEW_H * 4,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (test.on ? SDL_WINDOW_HIDDEN : fullscreen ? SDL_WINDOW_FULLSCREEN : 0),
                                     &window, &renderer)) {
        SDL_Log("Could not open a window: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    icon_set(window);
    SDL_SetRenderVSync(renderer, 1);
    Screen screen;
    if (!screen_open(&screen, renderer)) {
        SDL_Log("Could not create the picture: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    Input input = { 0 };
    int result = 0;
    bool running = true;
    if (!found) {
        if (!askrom_run(window, &screen, &input, &rom, error)) { /* without a ROM there is no game to set up */
            input_close(&input);
            screen_close(&screen);
            SDL_DestroyRenderer(renderer);
            SDL_DestroyWindow(window);
            SDL_Quit();
            return 0;
        }
        set_title(window, &input);
    }
    if (!touch.on) SDL_HideCursor();
    sound_init(&sound);
    if (!audio_open(&audio)) SDL_Log("No sound: %s", SDL_GetError());

    game.seed = (uint32_t)SDL_GetPerformanceCounter() | 1;
    game.new_art = !old_art;
    game_start(&game, &rom);
    change_set(&game, CHANGE_CRT, !no_crt);
    if (PHONE && suspend_load(&game, &rom)) paused = true;
    else title_open(&title, &game, savefile_exists());
    if (PHONE) SDL_AddEventWatch(app_event, NULL);
    uint8_t before = 0, chose_with = 0, asked = 0; /* asked for by something other than a button */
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
            if (touch.on) touch_resize(&touch, window);
            touch_event(&touch, &event);
            if (event.type == SDL_EVENT_RENDER_DEVICE_RESET) { /* the pictures it held are gone */
                screen_close(&screen);
                if (!screen_open(&screen, renderer)) SDL_Log("Could not create the picture again: %s", SDL_GetError());
            }
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_AC_BACK) {
                if (!event.key.repeat) asked |= go_back(window);
                continue;
            }
            if (input_wants_console(&input, &event)) {
                if (console.open) console.open = false;
                else console_open(&console);
                continue;
            }
            if (console.open && console_event(&event)) continue;
            if (event.type == SDL_EVENT_QUIT) running = false;
            if (event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED) set_title(window, &input);
            if (event.type == SDL_EVENT_GAMEPAD_REMOVED && !test.on) paused = true;
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                const bool alt_enter = event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT);
                if (event.key.scancode == SDL_SCANCODE_ESCAPE) running = false;
                if (event.key.scancode == SDL_SCANCODE_F9) change_set(&game, CHANGE_GRAPHICS, !change_on(&game, CHANGE_GRAPHICS));
                if (event.key.scancode == SDL_SCANCODE_F10) change_set(&game, CHANGE_CRT, !change_on(&game, CHANGE_CRT));
                if (event.key.scancode == SDL_SCANCODE_F11 || alt_enter)
                    SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
            }
        }
        if (touch.wants_console) {
            if (console.open) console.open = false;
            else console_open(&console);
        }
        /* On glass the keyboard takes half the window, so there it waits for a touch on the console. */
        const bool typing = console.open && (!touch.on || !touch.shown || input.typing != touch.tapped);
        if (typing != input.typing) {
            input.typing = typing;
            if (typing) SDL_StartTextInput(window);
            else SDL_StopTextInput(window);
        }
        if (touch.tapped && !console.open) {
            if (paused) paused = false;
            else if (title.open && !load_open) asked |= BTN_START;
        }
        touch.tapped = touch.wants_console = false;
        const Uint64 now = SDL_GetTicksNS();
        due += (double)(now - last) / 1e9;
        last = now;
        if (due > 0.1) due = 0.1; /* after a stall, carry on instead of racing to catch up */
        for (; due >= STEP_SECONDS && running; due -= STEP_SECONDS) {
            if (test.on) SDL_UpdateJoysticks(); /* after a stall many steps follow one poll, and its taps are short */
            input_use(&input, on_screen());
            const uint8_t buttons = input_take(&input) | touch_take(&touch) | asked;
            asked = 0;
            const uint8_t fresh = buttons & (uint8_t)~before;
            before = buttons;
            const bool menu_was_open = menu.open != MENU_CLOSED, console_was_open = console.open, title_was_open = title.open;
            chose_with &= buttons; /* the button that left the title does nothing more until he lets go */
            if (console.open) {
                console_step(&console, &game, &rom, buttons);
            } else if (title.open && !paused) {
                if (load_open) step_load_menu(buttons);
                else leave_title(title_step(&title, &game, buttons));
                title.before = buttons; /* what closed the list does nothing on the title */
                if (!title.open) chose_with = buttons;
            } else if (menu.open) {
                menu_step(&menu, &game, &rom, buttons);
            } else if (map_open) {
                worldmap_step(&map_view, dungeon_map ? 0 : buttons);
                if (fresh & BTN_A && has_both_maps()) dungeon_map = !dungeon_map;
                if (save_note_left && --save_note_left == 0) save_note = SAVE_NOTE_NONE;
                if (fresh & BTN_B && change_on(&game, CHANGE_SAVE)) save_from_map();
                else if (fresh & (BTN_SELECT | BTN_START | BTN_B)) map_open = false;
            } else if (paused) { /* a controller was unplugged */
                if (fresh & BTN_START) paused = false;
            } else if (fresh & BTN_SELECT && !ending_fills_view(&game) && (has_dungeon_map() || change_on(&game, CHANGE_WORLD_MAP))) {
                map_open = true;
                save_note = SAVE_NOTE_NONE;
                save_note_left = 0;
                dungeon_map = has_dungeon_map();
                worldmap_open(&map_view, &game);
            } else if (fresh & BTN_START) {
                menu_open_status(&menu, &game);
            } else if (fresh & BTN_A) {
                menu_open_shop(&menu, &game);
            }
            if (console.went) title.open = load_open = console.went = false;
            if (!paused && !map_open && !menu_was_open && !menu.open && !console_was_open && !title_was_open) {
                const bool ending = game.ending != ENDING_NONE;
                console_tick(&console, &game);
                game_step(&game, &rom, buttons & (uint8_t)~chose_with);
                if (ending && game.ending == ENDING_NONE) title_open(&title, &game, savefile_exists()); /* after the credits */
            }
            play_sound(paused);
            if (test.on && (result = selftest_step(&test)) >= 0) running = false;
        }
        show_buttons(&input);
        if (title.open) {
            if (load_open) render_savemenu(&load_menu, &rom, true, view);
            else render_title(&title, &game, &rom, view);
        } else if (map_open) {
            if (dungeon_map) render_dungeonmap(&game, map_view.clock, view);
            else render_worldmap(&game, &map_view, view);
            if (change_on(&game, CHANGE_SAVE)) render_save_note(save_note, save_note_slot, dungeon_map, view);
        } else {
            render_game(&game, &rom, view);
            render_menu(&menu, &game, &rom, view);
            if (!menu.open && !ending_fills_view(&game)) {
                if (change_on(&game, CHANGE_MINIMAP)) render_minimap(&game, view);
                if (change_on(&game, CHANGE_BAR)) render_status(&game, view);
                else render_health(&game, &rom, view);
            }
        }
        if (touch.on) {
            touch_resize(&touch, window);
            screen.within = touch_picture(&touch);
        }
        screen.settings.crt = change_on(&game, CHANGE_CRT);
        screen_draw(&screen, view, title.open ? title.clock : game.clock, paused && !map_open ? 0.44f : 1.0f);
        if (console.open) {
            SDL_Rect within = screen.within;
            if (input.typing && within.w > within.h) within.h = within.h * 36 / 100; /* above the keyboard */
            overlay_draw(renderer, &console, &game, touch.on ? &within : NULL);
        }
        char note[40];
        if (touch.on && touch.shown) SDL_strlcpy(note, "PAUSED - TAP TO GO ON", sizeof note);
        else SDL_snprintf(note, sizeof note, "PAUSED - PRESS %s", buttons_start_word());
        touch_draw(&touch, renderer, !paused || map_open || console.open ? NULL : note);
        if (!running && screenshot) {
            SDL_Surface *shot = SDL_RenderReadPixels(renderer, NULL);
            if (!shot || !SDL_SavePNG(shot, screenshot)) SDL_Log("Screenshot failed: %s", SDL_GetError());
            SDL_DestroySurface(shot);
        }
        SDL_RenderPresent(renderer);
    }

    if (PHONE) SDL_RemoveEventWatch(app_event, NULL);
    if (test.on) savefile_remove_all();
    if (test.stick) SDL_CloseJoystick(test.stick);
    input_close(&input);
    audio_close(&audio);
    screen_close(&screen);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
