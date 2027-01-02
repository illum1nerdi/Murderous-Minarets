#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "debug/console.h"
#include "game/art.h"
#include "game/buttons.h"
#include "game/ending.h"
#include "game/ending_art.h"
#include "game/minimap.h"
#include "game/pause.h"
#include "game/rich_art.h"
#include "game/rich_page.h"
#include "game/savemenu.h"
#include "game/secondmap.h"
#include "game/status.h"
#include "game/title.h"
#include "game/updatebox.h"
#include "platform/askrom.h"
#include "platform/audio.h"
#include "platform/icon.h"
#include "platform/input.h"
#include "platform/overlay.h"
#include "platform/romfile.h"
#include "platform/savefile.h"
#include "platform/screen.h"
#include "platform/second.h"
#include "platform/settings.h"
#include "platform/suspend.h"
#include "platform/touch.h"
#include "platform/update.h"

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
static Color view[VIEW_H][VIEW_W];
static WidePicture picture; /* what the window shows */

/* The pause screen, and the picture and window as they are now. */
static Pause pause;
static Display display = { .signal = SIGNAL_RCA, .window = WINDOW_USUAL };

/* What is kept of them. It differs where the command line asked for something else this once. */
static Settings settings;

static Title title;

/* The list of saves, over the title. */
static SaveMenu load_menu;
static bool load_open;

/* The offer of a new version, over the title. */
static UpdateBox update_box;

/* A test: nothing is asked of the internet. */
static bool offline;

/* He chose Quit on the title: the program ends. */
static bool quitting;

/* The game waits until Start: a controller was unplugged, or a phone showed something else. */
static bool paused;

static Touch touch;

static Console console = { .load = savefile_load_latest };

static Sound sound;
static Audio audio;

/* The inventory, which is a page of the pause screen, and the merchants' screen. Another look can be put here. */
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
    bool crt;
    int picture_w;
} SelfTest;

#define SELFTEST_SAVE "selftest.sav"
#define SELFTEST_OPTIONS "selftest-options.txt"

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
    if (pause.open && !(sound.muted && sound.waits)) {
        SDL_Log("selftest: music on page %d of the pause screen", pause.tab);
        return 1;
    }
    if (quitting) {
        SDL_Log("selftest: Quit ends the program");
        return t->step > 720 ? 0 : 1;
    }
    const int walked = game.screen * 256 + game.scroll + game.x;
    switch (t->step++) {
    case 2: case 6: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true); break; /* the title, then a new game */
    case 4: case 8: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 10: case 12:
        if (t->step == 11 && (!title.open || title.scene != TITLE_OPENING)) {
            SDL_Log("selftest: a new game does not begin with the story");
            return 1;
        }
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, t->step == 11); /* skips it */
        break;
    case 14:
        SDL_Log("selftest: title %s", title.open ? "still open" : "left for a new game");
        if (title.open) return 1;
        t->start_x = walked; SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true); break;
    /* While he walks, the right stick pressed in goes through the three looks. */
    case 16: graphics_set(&game, GRAPHICS_8BIT); break;
    case 20: case 35: case 60: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_STICK, true); break;
    case 25: case 42: case 65: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_STICK, false); break;
    case 30: case 55: case 70: {
        const GraphicsLook wanted = t->step == 31 ? GRAPHICS_16BIT : t->step == 56 ? GRAPHICS_ORIGINAL : GRAPHICS_8BIT;
        const Settings kept = settings_load();
        const bool ok = graphics_look(&game) == wanted && kept.modern[MODERN_GRAPHICS] == (wanted != GRAPHICS_ORIGINAL) && kept.sixteen == (wanted == GRAPHICS_16BIT);
        SDL_Log("selftest: the right stick %s", ok ? "changes the graphics" : "fails");
        if (!ok) return 1;
        break;
    }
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
    case 118:
        SDL_Log("selftest: %s", pause.open && pause.local_map ? "the local map comes first" : "no local map");
        if (!pause.open || !pause.local_map) return 1;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, true); /* the world's scrolls */
        break;
    case 122: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, false); break;
    case 125:
        t->map_scroll = pause.map.scroll;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_UP, true);
        break;
    case 135: {
        const bool ok = pause.open && pause.tab == TAB_MAP && pause.map.scroll < t->map_scroll;
        SDL_Log("selftest: map %s, scrolled %d", pause.open ? "open" : "missing", t->map_scroll - pause.map.scroll);
        if (!ok) return 1;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_UP, false);
        break;
    }
    /* Two pages on is Save, down go the slots. */
    case 140: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true); break;
    case 145: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false); break;
    case 150: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true); break;
    case 155: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false); break;
    case 160: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true); break;
    case 165: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false); break;
    case 170: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, true); break;
    case 175: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, false); break;
    case 180: {
        const bool ok = pause.open && pause.tab == TAB_SAVE && pause.saves.note == SAVE_NOTE_DONE && savefile_load(&game, &rom, 0);
        SDL_Log("selftest: game %s", ok ? "saved and loaded" : "not saved");
        if (!ok) return 1;
        break;
    }
    case 190: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_BACK, true); break;
    case 195: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_BACK, false); break;
    case 200: { /* back on the map, which closes with the same button */
        const bool ok = pause.open && pause.tab == TAB_MAP;
        SDL_Log("selftest: %s", ok ? "from the slots to the map" : "the map button fails on the slots");
        if (!ok) return 1;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_BACK, true);
        break;
    }
    case 215: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_BACK, false); break;
    case 220: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true); break;
    case 225: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 230: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true); break;
    case 240: {
        const bool ok = pause.open && pause.tab == TAB_INV && menu.open == MENU_STATUS && menu.place == 1;
        SDL_Log("selftest: status screen %s", ok ? "open, moved to the second item" : "missing");
        if (!ok) return 1;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false);
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true);
        break;
    }
    case 245: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 250: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true); break;
    case 255: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true); break;
    case 260: /* down to "Everything original" */
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, false);
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false);
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
        break;
    case 265: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false); break;
    case 270: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, true); break;
    case 280: {
        const bool ok = !pause.open && !menu.open && console.open && !change_on(&game, CHANGE_GRAPHICS) && !change_on(&game, CHANGE_MINIMAP);
        SDL_Log("selftest: debug console %s", ok ? "open, set everything to the original" : "missing");
        if (!ok) return 1;
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, false);
        console.open = false;
        game_start(&game, &rom);
        title_open(&title, &game, &rom, savefile_exists());
        break;
    }
    case 285: case 295: case 325: case 335: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true); break;
    case 290: case 300: case 330: case 340: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 305: {
        const bool ok = !title.open && game.own_slot == 1;
        SDL_Log("selftest: Continue %s", ok ? "loads the saved game" : "fails");
        if (!ok || !savefile_store(&game, 2)) return 1;
        game_start(&game, &rom);
        title_open(&title, &game, &rom, true);
        break;
    }
    case 310: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true); break;
    case 313: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 316: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true); break;
    case 320: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false); break;
    case 333:
        SDL_Log("selftest: Load %s", load_open ? "lists the saves" : "fails");
        if (!load_open) return 1;
        break;
    case 345: { /* the one saved last is highlighted */
        const bool ok = !title.open && !load_open && game.own_slot == 3;
        SDL_Log("selftest: the third slot %s", ok ? "is loaded" : "is not loaded");
        if (!ok) return 1;
        break;
    }
    /* The pause screen: up to the buttons, right to Options, and the first option flipped. */
    case 355: change_set_all(&game, true); break; /* the original has no map or Save page */
    case 360: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, true); break;
    case 365: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_START, false); break;
    case 370: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_UP, true); break;
    case 375: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_UP, false); break;
    case 380: case 390: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true); break;
    case 385: case 395: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false); break;
    case 400: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true); break;
    case 405: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false); break;
    case 410: t->crt = change_on(&game, CHANGE_CRT); SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true); break;
    case 415: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false); break;
    case 420: {
        const bool now = change_on(&game, CHANGE_CRT);
        bool ok = pause.open && pause.tab == TAB_OPTS && now != t->crt && settings_load().crt == now;
        SDL_Log("selftest: options %s", ok ? "changed and kept" : "fail");
        if (!ok) return 1;
        break;
    }
    /* The next row, for Signal has no use without the CRT, is the shape of the picture. */
    case 425: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true); break;
    case 430: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false); break;
    case 445: case 465: t->picture_w = picture.w; SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true); break;
    case 450: case 470: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false); break;
    case 460: case 480: { /* to the original's, and back */
        const bool wide = t->step > 480;
        const bool ok = settings_load().wide == wide && (wide ? picture.w > VIEW_W && t->picture_w == VIEW_W : picture.w == VIEW_W && t->picture_w > VIEW_W);
        SDL_Log("selftest: the picture %s, %d dots after %d", ok ? "changes its shape" : "fails", picture.w, t->picture_w);
        if (!ok) return 1;
        break;
    }
    case 485: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true); break;
    case 490: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false); break;
    case 495: {
        const bool ok = pause.open && pause.tab == TAB_SAVE;
        SDL_Log("selftest: a shoulder button %s", ok ? "turns the page" : "fails");
        if (!ok) return 1;
        break;
    }
    /* Back to the options, and out: he is asked first. */
    case 500: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true); break;
    case 505: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, false); break;
    case 510: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true); break;
    case 515: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false); break;
    /* The upper button becomes the one that attacks, and then Reset All takes that back. */
    case 520: pause.option = OPTION_BUTTONS; break;
    case 525: case 532: case 562: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, true); break;
    case 528: case 535: case 565: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, false); break;
    case 540: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_NORTH, true); break;
    case 545: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_NORTH, false); break;
    case 550: {
        const Settings kept = settings_load();
        const bool ok = pause.bind.open && kept.controls.code[ON_PAD][ACT_ATTACK][0] == PAD_CODE(SDL_GAMEPAD_BUTTON_NORTH);
        SDL_Log("selftest: another button for the sword %s", ok ? "is kept" : "is not");
        if (!ok) return 1;
        pause.bind.place = ACTION_COUNT;
        break;
    }
    case 568: {
        const Settings kept = settings_load();
        const bool ok = kept.controls.code[ON_PAD][ACT_ATTACK][0] == PAD_CODE(SDL_GAMEPAD_BUTTON_WEST);
        SDL_Log("selftest: Reset All %s", ok ? "takes it back" : "fails");
        if (!ok) return 1;
        break;
    }
    case 570: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_EAST, true); break;
    case 575:
        SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_EAST, false);
        if (pause.bind.open || !pause.open) return 1;
        break;
    case 580: pause.option = OPTION_QUIT; break;
    case 585: case 600: case 620: case 720: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, true); break;
    case 590: case 605: case 625: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_SOUTH, false); break;
    case 595:
        SDL_Log("selftest: Quit to Title %s", pause.open && pause.sure ? "asks" : "does not ask");
        if (!pause.open || !pause.sure) return 1;
        break;
    case 615:
        SDL_Log("selftest: and %s", title.open && !pause.open ? "leaves the game" : "stays");
        if (!title.open || pause.open) return 1;
        break;
    case 630: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true); break;
    case 633: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false); break;
    case 635: title.choice = TITLE_QUIT; break;
    case 640: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_NORTH, true); break;
    case 645: SDL_SetJoystickVirtualButton(t->stick, SDL_GAMEPAD_BUTTON_NORTH, false); break;
    case 655: case 715: { /* a test asks nobody, so it closes by itself */
        const bool open = t->step == 656, ok = update_box.open == open && title.open && (!open || update_box.page == BOX_CHECK);
        SDL_Log("selftest: the check for updates %s", ok ? open ? "opens" : "closes" : "fails");
        if (!ok) return 1;
        break;
    }
    case 745: SDL_Log("selftest: Quit fails"); return 1;
    default: break;
    }
    return -1;
}

/* With Continue if there is a save, or a game that a phone kept. */
static void show_title(void) {
    static Game kept;
    kept = game;
    title_open(&title, &game, &rom, savefile_exists() || (PHONE && suspend_load(&kept, &rom)));
}

static void open_pause(PauseTab tab) {
    SaveSlot slot[SAVE_SLOTS];
    savefile_slots(slot);
    pause_open(&pause, &menu, &game, slot, tab);
}

static void save_from_pause(void) {
    SaveSlot slot[SAVE_SLOTS];
    const bool done = savefile_store(&game, pause.saves.place);
    if (done && PHONE) suspend_forget();
    savefile_slots(slot);
    pause_saved(&pause, &game, done, slot);
}

/* The largest window that fits on the screen it is on, with some room for its frame. */
static int largest_window(SDL_Window *window, bool wide) {
    enum { FRAME = 32 };
    SDL_Rect room;
    if (!SDL_GetDisplayUsableBounds(window ? SDL_GetDisplayForWindow(window) : SDL_GetPrimaryDisplay(), &room)) return WINDOW_USUAL;
    int most = WINDOW_LEAST;
    while (most < WINDOW_MOST && window_width(most + 1, wide) <= room.w && window_height(most + 1) + FRAME <= room.h) most++;
    return most;
}

/* How the window is now: he or the system may have changed it. */
static void look_at_window(SDL_Window *window) {
    display.fullscreen = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
    const bool wide = change_on(&game, CHANGE_WIDE);
    display.window_most = largest_window(window, wide);
    if (display.fullscreen) return;
    SDL_GetWindowSize(window, &display.window_w, &display.window_h);
    display.window = 0;
    for (int i = WINDOW_LEAST; i <= display.window_most; i++)
        if (window_width(i, wide) == display.window_w && window_height(i) == display.window_h) display.window = i;
}

static void size_window(SDL_Window *window) {
    if (!display.window) return;
    const SDL_DisplayID on = SDL_GetDisplayForWindow(window);
    SDL_RestoreWindow(window);
    SDL_SetWindowSize(window, window_width(display.window, change_on(&game, CHANGE_WIDE)), window_height(display.window));
    SDL_SetWindowPosition(window, (int)SDL_WINDOWPOS_CENTERED_DISPLAY(on), (int)SDL_WINDOWPOS_CENTERED_DISPLAY(on));
}

/* An option has a new value: does what it says, and remembers it. */
static void option_changed(SDL_Window *window, Option option) {
    switch (option) {
    case OPTION_CRT: settings.crt = change_on(&game, CHANGE_CRT); break;
    case OPTION_SIGNAL: settings.signal = display.signal; break;
    case OPTION_PICTURE: /* a window takes the shape of its picture */
        settings.wide = change_on(&game, CHANGE_WIDE);
        display.window_most = largest_window(window, settings.wide);
        if (display.window > display.window_most) display.window = display.window_most;
        if (!display.fullscreen) size_window(window);
        break;
    case OPTION_FULLSCREEN:
        settings.fullscreen = display.fullscreen;
        SDL_SetWindowFullscreen(window, display.fullscreen);
        break;
    case OPTION_WINDOW:
        if (display.window) settings.window = display.window;
        size_window(window);
        break;
    case OPTION_CONTROLLER: settings.pad = display.pad; break;
    case OPTION_UPDATES: settings.updates = display.updates; break;
    case OPTION_SECOND: settings.second = display.second_map ? SECOND_MAP_ON : SECOND_MAP_OFF; break;
    default: {
        const Modern modern = (Modern)(MODERN_GRAPHICS + option - OPTION_GRAPHICS);
        settings.modern[modern] = modern_state(&game, modern) == MODERN_ON;
        if (option == OPTION_GRAPHICS) settings.sixteen = graphics_look(&game) == GRAPHICS_16BIT;
        break;
    }
    }
    settings_store(&settings);
}

/* F9: the drawings alone, from the original's to the 8-bit ones and on to the 16-bit ones. */
static void step_graphics(void) {
    const bool all = art_rich(&game);
    change_set(&game, CHANGE_SIXTEEN, game.new_art && !all);
    change_set(&game, CHANGE_GRAPHICS, !all);
}

/* The right stick pressed in: the next of the three that the options have, kept as there. */
static void next_look(SDL_Window *window) {
    graphics_set(&game, (GraphicsLook)((graphics_look(&game) + 1) % GRAPHICS_COUNT));
    option_changed(window, OPTION_GRAPHICS);
}

/* Where in the picture a finger tapped. False beside it. */
static bool tap_place(const Screen *screen, int *x, int *y) {
    const SDL_FRect a = screen->area;
    if (a.w <= 0 || a.h <= 0 || touch.tap.x < a.x || touch.tap.y < a.y) return false;
    *x = (int)((touch.tap.x - a.x) * (float)picture.w / a.w) - (picture.w - VIEW_W) / 2; /* menus are in its middle */
    *y = (int)((touch.tap.y - a.y) * VIEW_H / a.h);
    return true;
}

/* A finger on the pause screen. */
static void tap_pause(const Screen *screen) {
    int x, y;
    if (tap_place(screen, &x, &y)) pause_tap(&pause, &menu, &game, x, y);
}

/* The map on the second screen, if there is one and he wants it. A handheld's own is there
 * for the taking, but on another, such as a television, he may be playing the game itself.
 * False if the map isn't there. */
static bool show_second(unsigned clock) {
    static Color map[VIEW_H][VIEW_W];
    const SecondKind kind = second_there();
    display.second = kind != SECOND_NONE;
    display.second_map = settings.second == SECOND_MAP_USUAL ? kind == SECOND_BUILT_IN : settings.second == SECOND_MAP_ON;
    if (!display.second || !display.second_map) {
        second_hide();
        return false;
    }
    const bool there = !title.open && secondmap_there(&game);
    if (there) render_secondmap(&game, clock, map);
    else color_fill(map[0], COLOR_BLACK, VIEW_H * VIEW_W); /* dark, so that what lies behind it doesn't come and go */
    if (art_rich(&game)) rich_rest(map[0], VIEW_H * VIEW_W);
    second_show(map, SECONDMAP_TOP);
    return there;
}

/* How the picture is shown, and how wide it is: the game has to know what he sees. */
static void size_picture(Screen *screen, SDL_Window *window) {
    if (touch.on) {
        touch_resize(&touch, window);
        screen->within = touch_picture(&touch);
    }
    screen->settings = (ScreenSettings){ .crt = change_on(&game, CHANGE_CRT), .signal = display.signal };
    picture.w = change_on(&game, CHANGE_WIDE) ? screen_wide(screen) : VIEW_W;
    game.extra = (uint16_t)(picture.w - VIEW_W);
}

/* The room, or the merchant's counter in it, and what is laid over it. */
static void draw_play(const Screen *screen, bool minimap) {
    render_wide(&game, &rom, &picture);
    const int middle = (picture.w - VIEW_W) / 2;
    wide_take(&picture, middle, view);
    render_menu(&menu, &game, &rom, view);
    const bool over = !menu.open && !ending_fills_view(&game), bar = change_on(&game, CHANGE_BAR);
    if (over && !bar) render_health(&game, &rom, view);
    wide_put(&picture, middle, view);
    if (ending_scrolls(&game)) rich_beside(RICH_NIGHT, &picture);
    if (!over) return;
    if (minimap && change_on(&game, CHANGE_MINIMAP)) {
        int left = picture.w - VIEW_W;
        if (touch.on && screen->area.w > 0) { /* clear of the buttons on the glass */
            const int corner = (int)((touch_corner(&touch) - screen->area.x) * (float)picture.w / screen->area.w);
            left = SDL_clamp(corner - VIEW_W, 0, left);
        }
        wide_take(&picture, left, view);
        render_minimap(&game, view);
        wide_put(&picture, left, view);
    }
    if (bar) render_status_wide(&game, &picture);
}

static void quit_to_title(void) {
    pause_close(&pause, &menu);
    if (PHONE) suspend_forget();
    game_start(&game, &rom); /* nothing of the old one is to be seen or heard there */
    show_title();
}

/* The title's choice, if he made one. */
static void leave_title(TitleChoice choice) {
    if (choice == TITLE_QUIT) quitting = true;
    if (choice == TITLE_NEW_GAME) game_start(&game, &rom);
    else if (choice == TITLE_CONTINUE && !(PHONE && suspend_load(&game, &rom)) && !savefile_load_latest(&game, &rom)) show_title();
    else if (choice == TITLE_LOAD) {
        SaveSlot slot[SAVE_SLOTS];
        savefile_slots(slot);
        savemenu_open(&load_menu, SAVEMENU_LOAD, &game, slot);
        load_open = true;
    }
}

static void answer_update(UpdateBoxAsk ask) {
    if (ask == BOX_CLOSED) update_cancel();
    if (ask != BOX_UPDATE) return;
    updatebox_show(&update_box, BOX_LOAD);
    update_load();
}

/* He asks for it on the title. */
static void check_updates(void) {
    if (!title_checks(&title, &game)) return;
    game.effect = SOUND_MOVE;
    title.scene_clock = 0;
    updatebox_open(&update_box, GAME_VERSION, NULL, PHONE);
    if (!offline) update_look();
}

/* Offers the new version once the title's picture stands still, and never in a game. Says
 * whether to leave, so that the new version can start. */
static bool follow_update(void) {
    const UpdateState now = update_now();
    if (now == UPDATE_FOUND && !update_box.open && title.open && title.scene == TITLE_WAIT && !load_open && !console.open && !paused)
        updatebox_open(&update_box, GAME_VERSION, update_version(), PHONE);
#ifdef UPDATE_SOURCE /* only in the builds for tests/compare_update.py, which has no fingers */
    static bool checked;
    if (!checked && !update_box.open && title_checks(&title, &game) && SDL_getenv("UPDATE_CHECK")) check_updates(), checked = true;
#endif
    if (!update_box.open || updatebox_hurries(&update_box)) return false;
#ifdef UPDATE_SOURCE
    const char *answer = SDL_getenv("UPDATE_ANSWER");
    if (answer && update_box.page == BOX_ASK && update_box.clock > 60) answer_update(SDL_strcmp(answer, "yes") == 0 ? BOX_UPDATE : BOX_CLOSED);
#endif
    switch (now) {
    case UPDATE_NOTHING: update_box.open = false; break;
    case UPDATE_FOUND:
        if (update_box.page == BOX_CHECK) updatebox_open(&update_box, GAME_VERSION, update_version(), PHONE);
        if (update_box.page == BOX_ASK && !update_possible()) updatebox_show(&update_box, BOX_ELSEWHERE);
        break;
    case UPDATE_NEWEST: if (update_box.page != BOX_NEWEST) updatebox_show(&update_box, BOX_NEWEST); break;
    case UPDATE_NO_ANSWER: if (update_box.page != BOX_NO_ANSWER) updatebox_show(&update_box, BOX_NO_ANSWER); break;
    case UPDATE_LOADING: update_box.percent = update_percent(); break;
    case UPDATE_READY: update_install(); break;
    case UPDATE_CONFIRM: if (update_box.page != BOX_CONFIRM) updatebox_show(&update_box, BOX_CONFIRM); break;
    case UPDATE_FAILED:
        update_box.problem = update_problem();
        if (update_box.page != BOX_FAILED) updatebox_show(&update_box, BOX_FAILED);
        break;
    default: break;
    }
    return update_now() == UPDATE_INSTALLED;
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
    return console.open || title.open || menu.open || pause.open || shop_here(&game) >= 0 || ending_fills_view(&game);
}

/* The buttons on the glass are A and B. */
static void show_buttons(const Input *input) {
    ButtonStyle style;
    ButtonFace face[SIGNS];
    const bool known = input_style(input, &style), glass = touch.on && touch.shown;
    input_faces(input, style, face);
    buttons_show(glass ? BUTTONS_TOUCH : style, known, face);
    if (!pause.bind.open) return;
    for (int action = 0; action < ACTION_COUNT; action++) {
        BindRow *row = &pause.bind.row[action];
        const uint16_t key = input->controls.code[ON_KEYS][action][0];
        row->face[ON_PAD] = pad_face(input->controls.code[ON_PAD][action][0], input_pad_style(input));
        row->face[ON_KEYS] = key_face(key);
        key_short_name(key, row->key_name, sizeof row->key_name);
    }
}

static void keep_controls(const Input *input) {
    settings.controls = input->controls;
    settings_store(&settings);
}

/* What the screen for the buttons asked for. */
static void bind_asked(Input *input, BindAsk ask) {
    if (ask == BIND_WAIT) input_wait(input, pause.bind.side);
    if (ask == BIND_STOP) bindmenu_answer(&pause.bind, &game, false, false);
    if (ask != BIND_RESET) return;
    for (int side = 0; side < CONTROL_SIDES; side++) controls_usual(&input->controls, (ControlSide)side);
    input_changed(input);
    keep_controls(input);
}

/* While he is to press the button that he chooses. */
static void follow_bind(Input *input) {
    if (!input->waiting) return;
    const bool still = pause.open && pause.bind.open && pause.bind.waiting;
    if (still && !input->chosen && !input->refused) return;
    if (still) {
        const bool done = input->chosen != 0;
        const bool moved = done && controls_bind(&input->controls, input->wanted, (Action)pause.bind.place, input->chosen);
        bindmenu_answer(&pause.bind, &game, done, moved);
        if (done) keep_controls(input);
    }
    input_wait_end(input);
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
    if (playing) suspend_store(&game);
    if (playing && !pause.open && !menu.open && !console.open) paused = true;
    touch_release(&touch);
    return true;
}

/* A phone's Back: closes what is open, else opens the pause screen. */
static uint8_t go_back(SDL_Window *window) {
    if (console.open) console.open = false;
    else if (title.open && (load_open || update_box.open)) return BTN_B;
    else if (title.open) SDL_MinimizeWindow(window);
    else if (pause.open) return BTN_START;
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
    sound_coins(&sound, game.coins_heard);
    game.jingle = game.music = game.effect = SOUND_NONE;
    game.coins_heard = 0;
    sound.waits = pause.open && sound.flows; /* on every page, and goes on from there */
    sound_mute(&sound, pause.open || menu.open || paused || shop_here(&game) >= 0);
    sound_step(&sound, &rom);
    audio_step(&audio, &sound, console.mute);
}

int main(int argc, char **argv) {
    /* A version that was just downloaded is asked this before it replaces the one that asks. */
    if (argc == 3 && SDL_strcmp(argv[1], "--is-version") == 0) return SDL_strcmp(argv[2], GAME_VERSION) != 0;
    const char *rom_path = NULL, *screenshot = NULL, *save_path = NULL, *options_path = NULL, *error = NULL;
    bool no_crt = false, old_art = false, touch_on = PHONE, windowed = false;
    /* RecompLauncher's view for a television and a controller. */
    const char *mode = SDL_getenv("RECOMPLAUNCHER_MODE");
    bool fullscreen = PHONE || (mode && SDL_strcmp(mode, "bigpicture") == 0);
    SelfTest test = { 0 };
    for (int i = 1; i < argc; i++) {
        if (SDL_strcmp(argv[i], "--selftest") == 0) test.on = true;
        else if (SDL_strcmp(argv[i], "--no-crt") == 0) no_crt = true;
        else if (SDL_strcmp(argv[i], "--old-art") == 0) old_art = true;
        else if (SDL_strcmp(argv[i], "--mute") == 0) console.mute = true;
        else if (SDL_strcmp(argv[i], "--fullscreen") == 0) fullscreen = true, windowed = false;
        else if (SDL_strcmp(argv[i], "--windowed") == 0) fullscreen = false, windowed = true;
        else if (SDL_strcmp(argv[i], "--game") == 0 && i + 1 < argc) rom_path = argv[++i];
        else if (SDL_strcmp(argv[i], "--touch") == 0) touch_on = true; /* the mouse is the finger */
        else if (SDL_strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) screenshot = argv[++i];
        else if (SDL_strcmp(argv[i], "--save") == 0 && i + 1 < argc) save_path = argv[++i];
        else if (SDL_strcmp(argv[i], "--options") == 0 && i + 1 < argc) options_path = argv[++i];
        else if (SDL_strcmp(argv[i], "--rom-home") == 0 && i + 1 < argc) romfile_at(argv[++i]);
        else rom_path = argv[i];
    }
    SDL_SetAppMetadata(TITLE, GAME_VERSION, "MurderousMinarets");
    offline = test.on;
    if (test.on) { /* never the player's own saves and options, and never a sound */
        console.mute = true;
        savefile_at(SELFTEST_SAVE);
        savefile_remove_all();
        options_path = SELFTEST_OPTIONS;
        SDL_RemovePath(options_path);
    } else {
        savefile_at(save_path);
    }
    settings_at(options_path);
    settings = settings_load();
    fullscreen |= settings.fullscreen && !windowed;
    if (test.on) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); /* its window stays hidden */
    if (touch_on) {
        touch_open(&touch);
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
    display.signal = settings.signal;
    display.windows = !PHONE;
    display.pad = settings.pad;
    display.updates = settings.updates;
    display.launcher = SDL_getenv("RECOMPLAUNCHER") != NULL;
    title.version = GAME_VERSION;
    title.checks = update_may_look();
    display.window = SDL_min(settings.window, largest_window(NULL, settings.wide));
    if (!SDL_CreateWindowAndRenderer(TITLE, window_width(display.window, settings.wide), window_height(display.window),
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (test.on ? SDL_WINDOW_HIDDEN : fullscreen ? SDL_WINDOW_FULLSCREEN : 0),
                                     &window, &renderer)) {
        SDL_Log("Could not open a window: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    icon_set(window);
    change_set(&game, CHANGE_WIDE, settings.wide);
    look_at_window(window);
    display.fullscreen = fullscreen; /* it may take a moment */
    SDL_SetRenderVSync(renderer, 1);
    Screen screen;
    if (!screen_open(&screen, renderer)) {
        SDL_Log("Could not create the picture: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    Input input;
    input_begin(&input);
    input.controls = settings.controls;
    input.choice = settings.pad;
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
    change_defaults(&game);
    for (int i = 0; i < MODERN_COUNT; i++) modern_set(&game, (Modern)i, settings.modern[i]);
    change_set(&game, CHANGE_SIXTEEN, settings.sixteen && settings.modern[MODERN_GRAPHICS]);
    if (old_art) change_set(&game, CHANGE_GRAPHICS, false);
    change_set(&game, CHANGE_CRT, settings.crt && !no_crt);
    change_set(&game, CHANGE_WIDE, settings.wide);
    game_start(&game, &rom);
    show_title();
    if (PHONE) SDL_AddEventWatch(app_event, NULL);
    if (!test.on) update_begin(settings.updates);
    uint8_t before = 0, chose_with = 0, asked = 0; /* asked for by something other than a button */
    if (test.on && !selftest_begin(&test)) {
        SDL_Log("selftest: no virtual controller: %s", SDL_GetError());
        result = 1;
        running = false;
    }

    Uint64 last = SDL_GetTicksNS();
    double due = 0;
    unsigned steps = 0; /* the picture's snow and dots move with them, also while the game waits */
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
            if (input.waiting && event.type == SDL_EVENT_KEY_DOWN) continue; /* it is only the key he chooses, or Escape */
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
            if (event.type == SDL_EVENT_WINDOW_RESIZED || event.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN || event.type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN ||
                event.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED) look_at_window(window);
            if (event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED) set_title(window, &input);
            if (event.type == SDL_EVENT_GAMEPAD_REMOVED && !test.on) paused = true;
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                const bool alt_enter = event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT);
                if (event.key.scancode == SDL_SCANCODE_ESCAPE) running = false;
                if (event.key.scancode == SDL_SCANCODE_F9) step_graphics();
                if (event.key.scancode == SDL_SCANCODE_F10) {
                    option_change(&display, &game, OPTION_CRT, 1);
                    option_changed(window, OPTION_CRT);
                }
                if ((event.key.scancode == SDL_SCANCODE_F11 || alt_enter) && display.windows) {
                    option_change(&display, &game, OPTION_FULLSCREEN, 1);
                    option_changed(window, OPTION_FULLSCREEN);
                }
            }
        }
        touch_controller(&touch, input_pad_name(&input) != NULL);
        if (touch.wants_console) {
            if (console.open) console.open = false;
            else console_open(&console);
        }
        /* On glass the keyboard takes half the window, so there it waits for a touch on the console. */
        const bool typing = console.open && (!touch.on || input.typing != touch.tapped);
        if (typing != input.typing) {
            input.typing = typing;
            if (typing) SDL_StartTextInput(window);
            else SDL_StopTextInput(window);
        }
        if (touch.tapped && !console.open) {
            int x, y;
            if (paused) paused = false;
            else if (update_box.open && title.open) {
                if (tap_place(&screen, &x, &y)) answer_update(updatebox_tap(&update_box, x, y));
            }
            else if (title.open && !load_open) {
                if (!tap_place(&screen, &x, &y)) x = y = -1;
                if (title_tap_version(&title, &game, x, y)) check_updates();
                else if (title_tap(&title, &game, x, y)) asked |= BTN_START;
            }
            else if (!title.open && pause.open && input.waiting) input.refused = true;
            else if (!title.open && pause.open) tap_pause(&screen);
        }
        touch.tapped = touch.wants_console = false;
        if (follow_update()) running = false;
        size_picture(&screen, window);
        const Uint64 now = SDL_GetTicksNS();
        due += (double)(now - last) / 1e9;
        last = now;
        if (due > 0.1) due = 0.1; /* after a stall, carry on instead of racing to catch up */
        for (; due >= STEP_SECONDS && running; due -= STEP_SECONDS) {
            if (test.on) SDL_UpdateJoysticks(); /* after a stall many steps follow one poll, and its taps are short */
            follow_bind(&input);
            input_use(&input, on_screen());
            const uint8_t buttons = input_take(&input) | touch_take(&touch) | asked;
            const int turned = input.turned;
            const bool checks = input.checks;
            asked = 0;
            input.turned = 0;
            input.checks = false;
            if (input.looks && !console.open) next_look(window);
            input.looks = false;
            const uint8_t fresh = buttons & (uint8_t)~before;
            before = buttons;
            const bool waited = pause.open || menu.open, console_was_open = console.open, title_was_open = title.open;
            chose_with &= buttons; /* the button that left the title does nothing more until he lets go */
            if (console.open) {
                console_step(&console, &game, &rom, buttons);
            } else if (title.open && !paused) {
                if (load_open) step_load_menu(buttons);
                else if (update_box.open) answer_update(updatebox_step(&update_box, &game, buttons)); /* the title waits */
                else if (checks && title_checks(&title, &game)) check_updates();
                else leave_title(title_step(&title, &game, buttons));
                title.before = buttons; /* what closed the list does nothing on the title */
                if (!title.open) chose_with = buttons;
            } else if (pause.open) {
                const PauseAsk ask = pause_step(&pause, &menu, &display, &game, &rom, buttons, turned);
                if (ask == PAUSE_SAVE) save_from_pause();
                if (ask == PAUSE_QUIT) quit_to_title();
                if (ask == PAUSE_OPTION) {
                    option_changed(window, pause.option);
                    if (input.choice != display.pad) {
                        input.choice = display.pad;
                        input_changed(&input);
                    }
                }
                if (ask == PAUSE_BIND) bind_asked(&input, pause.bind_ask);
            } else if (menu.open) {
                menu_step(&menu, &game, &rom, buttons);
            } else if (paused) { /* a controller was unplugged */
                if (fresh & BTN_START) paused = false;
            } else if (fresh & BTN_SELECT) {
                open_pause(TAB_MAP);
            } else if (fresh & BTN_START) {
                open_pause(TAB_INV);
            } else if (fresh & BTN_A) {
                menu_open_shop(&menu, &game);
            }
            if (console.went) {
                title.open = load_open = console.went = false;
                if (update_box.open) update_cancel();
                update_box.open = false;
                pause_close(&pause, &menu); /* its page shows another place */
            }
            if (!paused && !waited && !pause.open && !menu.open && !console_was_open && !title_was_open) {
                const bool ending = game.ending != ENDING_NONE;
                console_tick(&console, &game);
                game_step(&game, &rom, buttons & (uint8_t)~chose_with);
                if (ending && game.ending == ENDING_NONE) { /* after the credits */
                    if (PHONE) suspend_forget();
                    show_title();
                }
            }
            play_sound(paused);
            steps++;
            if (test.on && (result = selftest_step(&test)) >= 0) running = false;
            if (quitting) running = false;
        }
        show_buttons(&input);
        const bool map_away = show_second(steps);
        if (title.open) {
            if (load_open) render_savemenu(&load_menu, &rom, true, art_rich(&game), view);
            else render_title(&title, &game, &rom, view);
            if (update_box.open) render_updatebox(&update_box, view);
            if (art_rich(&game) && (load_open || update_box.open)) rich_page(view[0], VIEW_W, VIEW_H, VIEW_W, load_open ? RICH_WEAVE : RICH_DARK);
            wide_center(view, &picture);
            if (!load_open) render_title_beside(&title, &game, &picture);
            else if (art_rich(&game)) rich_beside(RICH_WEAVE, &picture);
        } else if (pause.open) {
            render_pause(&pause, &menu, &display, &game, &rom, view);
            wide_center(view, &picture);
            if (art_rich(&game)) rich_beside(RICH_WEAVE, &picture);
        } else {
            draw_play(&screen, !map_away);
        }
        if (art_rich(&game))
            for (int y = 0; y < VIEW_H; y++) rich_rest(picture.dot[y], picture.w);
        screen_draw(&screen, &picture, steps, paused && !pause.open ? 0.44f : 1.0f);
        if (console.open) {
            SDL_Rect within = screen.within;
            if (input.typing && within.w > within.h) within.h = within.h * 36 / 100; /* above the keyboard */
            overlay_draw(renderer, &console, &game, touch.on ? &within : NULL);
        }
        char note[40];
        if (touch.on && touch.shown) SDL_strlcpy(note, "PAUSED - TAP TO GO ON", sizeof note);
        else SDL_snprintf(note, sizeof note, "PAUSED - PRESS %s", buttons_start_word());
        touch_draw(&touch, renderer, !paused || pause.open || console.open ? NULL : note);
        if (!running && screenshot) {
            SDL_Surface *shot = SDL_RenderReadPixels(renderer, NULL);
            if (!shot || !SDL_SavePNG(shot, screenshot)) SDL_Log("Screenshot failed: %s", SDL_GetError());
            SDL_DestroySurface(shot);
        }
        SDL_RenderPresent(renderer);
    }

    if (PHONE) SDL_RemoveEventWatch(app_event, NULL);
    update_end();
    if (test.on) {
        savefile_remove_all();
        SDL_RemovePath(SELFTEST_OPTIONS);
    }
    if (test.stick) SDL_CloseJoystick(test.stick);
    input_close(&input);
    audio_close(&audio);
    screen_close(&screen);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    update_restart(argc, argv);
    SDL_Quit();
    return result;
}
