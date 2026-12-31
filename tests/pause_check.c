/* Plays the pause screen with buttons: the row across its top, the pages behind it, every
 * option, what is remembered of them, and that all their words fit.
 *
 * usage: pause_check ROM EMPTY_FOLDER
 * Writes pictures there: the pages as they are, and one through each of the television's cables. */
#include "game/pause.h"
#include "game/secondmap.h"
#include "game/world.h"
#include "platform/settings.h"
#include "platform/signal.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "game/colors.h"

static Rom rom;
static Game g;
static Menu m = { .look = &menu_look_ledger };
static Pause p;
static Display d = { .signal = SIGNAL_RCA, .window = 4, .window_w = 1170, .window_h = 960, .windows = true, .window_most = 5, .updates = true };
static Color view[VIEW_H][VIEW_W];
static const char *folder;
enum { DECODED_W = VIEW_W * SIGNAL_DOTS };
static int problems;
static const SaveSlot none[SAVE_SLOTS];

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

static void write_picture(const char *name, uint32_t *pixels, int w) {
    char path[600];
    SDL_snprintf(path, sizeof path, "%s/%s.png", folder, name);
    SDL_Surface *s = SDL_CreateSurfaceFrom(w, VIEW_H, SDL_PIXELFORMAT_XRGB8888, pixels, w * 4);
    check(s && SDL_SavePNG(s, path), path);
    SDL_DestroySurface(s);
}

static void save(const char *name) {
    static uint32_t pixels[VIEW_H][VIEW_W];
    render_game(&g, &rom, view);
    if (p.open) render_pause(&p, &m, &d, &g, &rom, view);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) pixels[y][x] = color_rgb(view[y][x]);
    write_picture(name, pixels[0], VIEW_W);
}

static PauseAsk press(uint8_t buttons) {
    const PauseAsk ask = pause_step(&p, &m, &d, &g, &rom, buttons, 0);
    pause_step(&p, &m, &d, &g, &rom, 0, 0);
    return ask;
}

static void turn(int way) { pause_step(&p, &m, &d, &g, &rom, 0, way); }

static void begin(PauseTab tab) {
    p = (Pause){ 0 };
    pause_open(&p, &m, &g, none, tab);
    pause_step(&p, &m, &d, &g, &rom, BTN_START | BTN_SELECT, 0); /* still down from opening it */
    pause_step(&p, &m, &d, &g, &rom, 0, 0);
    check(p.open && p.tab == tab, "it opens on that page, and stays open");
}

static bool at(PauseTab tab, bool on_row) { return p.open && p.tab == tab && p.on_row == on_row && (m.open == MENU_STATUS) == (tab == TAB_INV); }

/* All switches, with the 8-bit graphics, whose colors the checks know. */
static void all_changes(void) {
    change_set_all(&g, true);
    graphics_set(&g, GRAPHICS_8BIT);
}

static void check_row(void) {
    begin(TAB_INV);
    check(at(TAB_INV, false) && m.place == 0, "Start is ready to choose an item, as before");
    save("inventory");
    press(BTN_DOWN);
    press(BTN_UP);
    check(at(TAB_INV, false) && m.place == 0, "up goes back to the first row of items");
    press(BTN_UP);
    check(at(TAB_INV, true) && m.away, "and then to the buttons");
    save("inventory-row");
    press(BTN_LEFT);
    check(at(TAB_INV, true), "there is nothing left of it");
    press(BTN_DOWN);
    check(at(TAB_INV, false) && !m.away && m.place == 0, "down goes back in, and no further");
    press(BTN_UP);
    press(BTN_RIGHT);
    check(at(TAB_MAP, true), "right is the map");
    save("map");
    press(BTN_A);
    check(!p.local_map, "A goes from the local map to the world's");
    save("map-world");
    press(BTN_RIGHT);
    check(at(TAB_OPTS, true), "then the options");
    save("options-row");
    press(BTN_RIGHT);
    check(at(TAB_SAVE, true), "then the save page");
    save("save-row");
    press(BTN_RIGHT);
    check(at(TAB_SAVE, true), "and that is the last");
    check(press(BTN_A) == PAUSE_NOTHING && at(TAB_SAVE, false), "A goes in, and does not save yet");
    save("save");
    check(p.saves.place == 0 && press(BTN_A) == PAUSE_SAVE, "A saves, first into the first slot");
    SaveSlot slot[SAVE_SLOTS] = { { .state = SLOT_GOOD, .order = 1, .hp = 100, .hp_max = 100 }, { .state = SLOT_GOOD, .order = 2, .hp = 9, .hp_max = 100 } };
    g.own_slot = 1;
    pause_saved(&p, &g, true, slot);
    check(p.saves.note == SAVE_NOTE_DONE && p.saves.slot[0].state == SLOT_GOOD, "and says so");
    save("save-done");
    press(BTN_DOWN);
    check(p.saves.place == 1 && press(BTN_A) == PAUSE_NOTHING && p.saves.sure, "another game's slot asks");
    save("save-replace");
    press(BTN_B);
    check(at(TAB_SAVE, false) && !p.saves.sure, "B is no, and stays");
    press(BTN_A);
    press(BTN_UP);
    check(at(TAB_SAVE, false) && p.saves.place == 0 && !p.saves.sure, "going away is no too");
    press(BTN_UP);
    check(at(TAB_SAVE, true), "up from the first slot goes to the buttons");
    turn(-1);
    turn(1);
    check(at(TAB_SAVE, true) && p.saves.slot[1].state == SLOT_GOOD && p.saves.place == 0, "the slots are still known on the way back");
    press(BTN_DOWN);
    press(BTN_B);
    check(!p.open, "B closes it from the slots");
    begin(TAB_SAVE);
    press(BTN_SELECT);
    check(at(TAB_MAP, true), "Select goes to the map");
    check(press(BTN_B) == PAUSE_NOTHING && !p.open, "where B closes it, and saves nothing");
    begin(TAB_MAP);
    press(BTN_A);
    const int scroll = p.map.scroll;
    press(BTN_UP | BTN_RIGHT);
    check(at(TAB_MAP, true) && p.map.scroll < scroll, "a slanted push scrolls the map and turns no page");
    press(BTN_LEFT);
    check(at(TAB_INV, true), "left of the map are the items");
    turn(1), turn(1);
    check(at(TAB_OPTS, true), "the shoulder buttons turn the page");
    press(BTN_DOWN);
    turn(-1);
    check(at(TAB_MAP, true), "from inside one too");
    press(BTN_SELECT);
    check(!p.open && !m.open, "Select closes the map");
    begin(TAB_OPTS);
    p.on_row = true;
    press(BTN_B);
    check(!p.open, "B closes it from the buttons");
    begin(TAB_INV);
    press(BTN_START);
    check(!p.open && !m.open, "Start closes it");
    for (int x = 0; x < VIEW_W; x++) check(tab_at(x, 30) < 0 && tab_at(x, 10) == (x < 8 ? -1 : x < 248 ? (x - 8) / 60 : -1), "a finger finds the buttons");
}

static void check_items(void) {
    begin(TAB_INV);
    item_take(&g, ITEM_BLUE_NECKLACE);
    press(BTN_A);
    check(!p.open && !m.open && g.inv.spell[SPELL_BLUE_NECKLACE] == 1, "a spell closes the whole screen");
    g.leaving = LEAVE_FADE;
    p.open = false;
    pause_open(&p, &m, &g, none, TAB_INV);
    check(!p.open, "no inventory on the way out of a room");
    begin(TAB_MAP);
    press(BTN_LEFT);
    check(at(TAB_MAP, true), "nor from the map");
    g.leaving = LEAVE_NO;
    change_set(&g, CHANGE_SAVE, false);
    change_set(&g, CHANGE_WORLD_MAP, false);
    change_set(&g, CHANGE_AREA_MAP, false);
    begin(TAB_OPTS);
    save("no-map-no-save");
    turn(1);
    check(at(TAB_OPTS, false), "a page that is switched off is passed over");
    turn(-1);
    check(at(TAB_INV, true), "both ways");
    all_changes();
}

static void check_options(void) {
    begin(TAB_OPTS);
    save("options");
    d.second = true;
    save("options-long");
    for (int i = 0; i < OPTION_COUNT; i++) {
        check((int)p.option == i, "down goes through all of them");
        press(BTN_DOWN);
    }
    check(p.option == OPTION_QUIT, "and stops at the last");
    save("options-long-end");
    d.second = false;
    save("options-quit");
    check(press(BTN_LEFT) == PAUSE_NOTHING && press(BTN_RIGHT) == PAUSE_NOTHING && !p.sure, "Quit to Title has no value");
    check(press(BTN_A) == PAUSE_NOTHING && p.sure, "and asks");
    save("options-sure");
    check(press(BTN_B) == PAUSE_NOTHING && p.open && !p.sure, "B is no, and stays");
    press(BTN_A);
    press(BTN_LEFT);
    check(!p.sure, "any other button is no too");
    press(BTN_A);
    turn(1), turn(-1);
    check(!p.sure && p.option == OPTION_QUIT, "and going away");
    press(BTN_DOWN);
    press(BTN_A);
    check(press(BTN_A) == PAUSE_QUIT, "A twice quits");
    press(BTN_A);
    change_set(&g, CHANGE_QUIT, false);
    check(press(BTN_A) == PAUSE_OPTION && p.option == OPTION_CRT && !p.sure, "switched off, it is gone");
    press(BTN_A);
    change_set(&g, CHANGE_QUIT, true);
    d.second = true;
    while (p.option != OPTION_UPDATES) press(BTN_DOWN);
    check(press(BTN_A) == PAUSE_OPTION && !d.updates, "no more looking for updates");
    save("options-updates");
    d.launcher = true;
    save("options-launcher");
    check(press(0) == PAUSE_NOTHING && !d.updates && p.option == OPTION_CRT, "under RecompLauncher there is no such choice");
    for (int i = 0; i < OPTION_COUNT; i++) press(BTN_DOWN);
    press(BTN_UP);
    press(BTN_UP);
    press(BTN_UP);
    check(p.option == OPTION_GAMEPLAY, "and it is passed over");
    d.launcher = false;
    press(BTN_DOWN);
    check(p.option == OPTION_UPDATES && press(BTN_LEFT) == PAUSE_OPTION && d.updates, "looking for them again");
    press(BTN_UP);
    check(press(BTN_A) == PAUSE_OPTION && modern_state(&g, MODERN_GAMEPLAY) == MODERN_OFF, "modern gameplay off");
    check(!change_on(&g, CHANGE_MINIMAP) && !change_on(&g, CHANGE_CHESTS) && !change_on(&g, CHANGE_DOOR), "with the rules, the small map and the fixes");
    check(change_on(&g, CHANGE_SAVE) && change_on(&g, CHANGE_WORLD_MAP) && change_on(&g, CHANGE_AREA_MAP) && change_on(&g, CHANGE_DUNGEON_MAP), "but the pages stay");
    check(change_on(&g, CHANGE_NEW_MUSIC) && change_on(&g, CHANGE_BAR), "and the rest is not touched");
    press(BTN_UP);
    press(BTN_LEFT);
    check(modern_state(&g, MODERN_MUSIC) == MODERN_OFF && !change_on(&g, CHANGE_NEW_MUSIC) && !change_on(&g, CHANGE_TUNES), "modern music off");
    press(BTN_UP);
    graphics_set(&g, GRAPHICS_8BIT);
    check(p.option == OPTION_GRAPHICS && graphics_look(&g) == GRAPHICS_8BIT, "the graphics have 8 bits");
    press(BTN_RIGHT);
    check(graphics_look(&g) == GRAPHICS_16BIT && modern_state(&g, MODERN_GRAPHICS) == MODERN_ON && g.new_art && g.sixteen, "then 16");
    save("options-16-bit");
    press(BTN_RIGHT);
    check(graphics_look(&g) == GRAPHICS_ORIGINAL && !g.sixteen, "then the original's");
    press(BTN_LEFT);
    check(graphics_look(&g) == GRAPHICS_16BIT, "and back");
    press(BTN_A);
    check(modern_state(&g, MODERN_GRAPHICS) == MODERN_OFF && !g.new_art && !change_on(&g, CHANGE_BAR) && change_on(&g, CHANGE_CRT), "modern graphics off, and the CRT is its own");
    save("options-off");
    change_set(&g, CHANGE_WALK, true);
    check(modern_state(&g, MODERN_GRAPHICS) == MODERN_PARTLY, "a switch of the console makes it partly");
    save("options-partly");
    press(BTN_A);
    check(modern_state(&g, MODERN_GRAPHICS) == MODERN_ON && graphics_look(&g) == GRAPHICS_8BIT, "and then it goes on");
    press(BTN_UP);
    check(p.option == OPTION_SECOND && press(BTN_A) == PAUSE_OPTION && d.second_map, "the map on the second screen");
    save("options-second");
    d.second = false;
    check(press(0) == PAUSE_NOTHING && p.option == OPTION_CRT, "a second screen that goes away takes its option along");
    for (int i = 0; i < OPTION_COUNT; i++) press(BTN_DOWN);
    while (p.option != OPTION_GRAPHICS) press(BTN_UP);
    modern_set(&g, MODERN_MUSIC, true);
    modern_set(&g, MODERN_GAMEPLAY, true);
    for (int i = 0; i < CHANGE_COUNT; i++) check(change_on(&g, (Change)i) == (i != CHANGE_SIXTEEN), "the three together are all switches");

    press(BTN_UP);
    check(p.option == OPTION_WINDOW, "the window's size");
    press(BTN_RIGHT);
    check(d.window == 5, "a larger one");
    press(BTN_RIGHT);
    check(d.window == 2, "round to the smallest");
    press(BTN_LEFT);
    check(d.window == 5, "and back");
    d.window = 0, d.window_w = 1000, d.window_h = 700;
    save("options-own-window");
    press(BTN_RIGHT);
    check(d.window == 3, "from his own size up");
    d.window = 0;
    press(BTN_LEFT);
    check(d.window == 2, "or down");
    d.window = 0, d.window_w = 300, d.window_h = 200;
    press(BTN_LEFT);
    check(d.window == 2, "never below the smallest");
    press(BTN_UP);
    press(BTN_A);
    check(d.fullscreen && !option_there(&d, &g, OPTION_WINDOW), "full screen has no size");
    save("options-fullscreen");
    press(BTN_DOWN);
    check(p.option == OPTION_GRAPHICS, "which is passed over");
    press(BTN_UP);
    press(BTN_A);
    press(BTN_UP);
    check(p.option == OPTION_PICTURE && press(BTN_A) == PAUSE_OPTION && !change_on(&g, CHANGE_WIDE), "the original's picture");
    save("options-original-picture");
    press(BTN_LEFT);
    check(change_on(&g, CHANGE_WIDE), "and the wide one again");
    press(BTN_UP);
    check(p.option == OPTION_SIGNAL && d.signal == SIGNAL_RCA, "the signal");
    press(BTN_LEFT);
    check(d.signal == SIGNAL_RF, "RF is left of it");
    press(BTN_LEFT);
    check(d.signal == SIGNAL_RGB, "round to RGB");
    press(BTN_UP);
    press(BTN_A);
    press(BTN_DOWN);
    check(p.option == OPTION_PICTURE && !change_on(&g, CHANGE_CRT), "without the CRT there is no signal");
    save("options-no-crt");
    press(BTN_UP);
    press(BTN_A);
    press(BTN_UP);
    check(at(TAB_OPTS, true), "up from the first goes to the buttons");
    press(BTN_DOWN);
    d.windows = false, d.second = true;
    save("options-handheld");
    d.second = false;
    save("options-phone");
    press(BTN_DOWN);
    press(BTN_DOWN);
    press(BTN_DOWN);
    check(p.option == OPTION_GRAPHICS, "a phone has no window");
    d.windows = true;
}

/* As src/main.c does it. */
static void show_faces(ButtonStyle style, bool keys) {
    Controls c;
    ButtonFace face[SIGNS];
    static const Action sign[SIGNS] = { ACT_CONFIRM, ACT_BACK, ACT_ATTACK, ACT_SHIELD, ACT_MAP, ACT_PAUSE };
    for (int side = 0; side < CONTROL_SIDES; side++) controls_usual(&c, (ControlSide)side);
    if (keys) {
        controls_bind(&c, ON_KEYS, ACT_SHIELD, SDL_SCANCODE_LSHIFT);
        controls_bind(&c, ON_KEYS, ACT_MAP, SDL_SCANCODE_KP_7);
        controls_bind(&c, ON_KEYS, ACT_PAGE_LEFT, SDL_SCANCODE_PAGEUP);
        controls_bind(&c, ON_KEYS, ACT_PAGE_RIGHT, SDL_SCANCODE_SPACE);
        controls_bind(&c, ON_PAD, ACT_MAP, PAD_TRIGGERS);
        controls_bind(&c, ON_PAD, ACT_ATTACK, PAD_CODE(SDL_GAMEPAD_BUTTON_NORTH));
    }
    for (int i = 0; i < SIGNS; i++) face[i] = keys ? key_face(c.code[ON_KEYS][sign[i]][0]) : pad_face(c.code[ON_PAD][sign[i]][0], style);
    buttons_show(keys ? BUTTONS_KEYBOARD : style, true, face);
    for (int i = 0; i < ACTION_COUNT; i++) {
        p.bind.row[i].face[ON_PAD] = pad_face(c.code[ON_PAD][i][0], style);
        p.bind.row[i].face[ON_KEYS] = key_face(c.code[ON_KEYS][i][0]);
        key_short_name(c.code[ON_KEYS][i][0], p.bind.row[i].key_name, KEY_NAME_MAX);
    }
}

static void check_bind(void) {
    begin(TAB_OPTS);
    for (int i = 0; i < OPTION_COUNT; i++) press(BTN_DOWN);
    press(BTN_UP);
    press(BTN_UP);
    check(p.option == OPTION_CONTROLLER && press(BTN_LEFT) == PAUSE_OPTION && d.pad == PAD_NINTENDO, "round to the last controller");
    show_faces(BUTTONS_SWITCH, false);
    save("options-controller");
    check(press(BTN_RIGHT) == PAUSE_OPTION && d.pad == PAD_AUTO, "and back to Auto");
    press(BTN_DOWN);
    check(p.option == OPTION_BUTTONS && press(BTN_RIGHT) == PAUSE_NOTHING && !p.bind.open, "Set Buttons has no value");
    save("options-buttons");
    press(BTN_A);
    check(p.bind.open && p.bind.place == ACT_ATTACK, "it opens the screen");
    show_faces(BUTTONS_SWITCH, false);
    save("bind-switch");
    show_faces(BUTTONS_PLAYSTATION, false);
    save("bind-playstation");
    show_faces(BUTTONS_XBOX, false);
    save("bind-xbox");
    turn(1);
    check(at(TAB_OPTS, false) && p.bind.open, "a shoulder button turns no page there");
    check(pause_step(&p, &m, &d, &g, &rom, BTN_A, 0) == PAUSE_BIND && p.bind_ask == BIND_WAIT, "it asks for a button");
    for (int i = 0; i < 16; i++) pause_step(&p, &m, &d, &g, &rom, 0, 0);
    save("bind-wait");
    bindmenu_answer(&p.bind, &g, true, true);
    save("bind-moved");
    pause_step(&p, &m, &d, &g, &rom, 0, 0);
    press(BTN_RIGHT);
    show_faces(BUTTONS_XBOX, true);
    save("bind-keys");
    PauseAsk ask = press(BTN_A);
    int steps = 1;
    while (steps < 1000 && !(ask == PAUSE_BIND && p.bind_ask == BIND_STOP)) ask = pause_step(&p, &m, &d, &g, &rom, 0, 0), steps++;
    check(steps > 200 && steps < 400, "without one it gives up after five seconds");
    bindmenu_answer(&p.bind, &g, false, false);
    pause_step(&p, &m, &d, &g, &rom, 0, 0);
    while (p.bind.place != ACTION_COUNT) press(BTN_DOWN);
    save("bind-reset");
    pause_step(&p, &m, &d, &g, &rom, BTN_A, 0);
    check(p.bind_ask == BIND_RESET, "and the way back to the usual ones");
    pause_step(&p, &m, &d, &g, &rom, 0, 0);
    press(BTN_B);
    check(p.open && !p.bind.open && p.option == OPTION_BUTTONS, "B goes back to the options");
    press(BTN_A);
    press(BTN_START);
    check(p.open && !p.bind.open, "and so does Start");
    press(BTN_A);
    pause_tap(&p, &m, &g, 140, 10);
    check(p.open && !p.bind.open, "and a finger on Opts");
    /* All its words fit: nothing in the third line of an explanation, nor beside the frame. */
    press(BTN_A);
    for (int i = 0; i < ACTION_COUNT * 4 + 8; i++) {
        p.bind.place = i % (ACTION_COUNT + 1), p.bind.side = (ControlSide)(i / 2 & 1), p.bind.waiting = i % 3 == 0;
        p.bind.note = NULL;
        render_bindmenu(&p.bind, view);
        for (int y = 27 * 8; y < 28 * 8 - 2; y++)
            for (int x = 16; x < 240; x++) check(view[y][x] == 0x0F, "an explanation of a button is too long");
    }
    p.bind.waiting = 0;
    show_faces(BUTTONS_XBOX, false);
}

static void check_words(void) {
    static Color second[VIEW_H][VIEW_W];
    d.second = true;
    for (int i = 0; i < OPTION_COUNT; i++)
        for (int value = 0; value < 4; value++) {
            char text[OPTION_TEXT_MAX];
            option_text(&d, &g, (Option)i, text);
            check(strlen(text) <= 11, text);
            render_options(&d, &g, (Option)i, false, i == OPTION_QUIT && value & 1, view);
            /* The explanation has two lines; the third would be in the one below. */
            memcpy(second, view, sizeof second);
            for (int y = 27 * 8; y < 28 * 8 - 2; y++) /* the signs of buttons start there */
                for (int x = 16; x < 240; x++) check(second[y][x] == 0x0F, "an explanation is too long");
            option_change(&d, &g, (Option)i, 1);
        }
    d.windows = true, d.fullscreen = false, d.window = 4, d.second = false;
    all_changes();
}

static void check_kept(void) {
    char path[600];
    SDL_snprintf(path, sizeof path, "%s/options.txt", folder);
    settings_at(path);
    Settings s = settings_load();
    Settings usual = SETTINGS_USUAL;
    for (int side = 0; side < CONTROL_SIDES; side++) controls_usual(&usual.controls, (ControlSide)side);
    check(memcmp(&s, &usual, sizeof s) == 0, "the usual ones without a file");
    for (int n = 0; n < 64; n++) {
        Settings out;
        memset(&out, 0, sizeof out);
        for (int side = 0; side < CONTROL_SIDES; side++) controls_usual(&out.controls, (ControlSide)side);
        out.pad = (PadChoice)(n % PAD_CHOICES);
        out.crt = n & 1, out.wide = n >> 5 & 1, out.sixteen = n >> 4 & 1, out.fullscreen = n & 2, out.updates = n % 3 == 0, out.signal = (SignalQuality)(n / 4 % SIGNAL_COUNT), out.window = WINDOW_LEAST + n % (WINDOW_MOST - 1), out.second = (SecondMap)(n % 3);
        for (int i = 0; i < MODERN_COUNT; i++) out.modern[i] = n >> (3 + i) & 1;
        settings_store(&out);
        s = settings_load();
        bool same = s.pad == out.pad && memcmp(&s.controls, &out.controls, sizeof s.controls) == 0 && s.crt == out.crt && s.wide == out.wide && s.sixteen == out.sixteen && s.fullscreen == out.fullscreen && s.updates == out.updates && s.signal == out.signal && s.window == out.window && s.second == out.second;
        for (int i = 0; i < MODERN_COUNT; i++) same &= s.modern[i] == out.modern[i];
        check(same, "they come back as they were");
    }
    static const char nonsense[] = "crt\n=\nsignal=blue\nwindow=400\ncrt=perhaps\ncontroller=broom\nbutton attack=nose\nkey shield=Z\nkey left=Escape\n\nmodern music=off";
    SDL_SaveFile(path, nonsense, sizeof nonsense - 1);
    s = settings_load();
    check(s.pad == PAD_AUTO && memcmp(&s.controls, &usual.controls, sizeof s.controls) == 0, "nor does it leave him without a button");
    check(s.crt && s.signal == SIGNAL_RCA && s.window == WINDOW_USUAL && !s.modern[MODERN_MUSIC] && s.modern[MODERN_GRAPHICS], "nonsense is passed over");
    SDL_RemovePath(path);
}

static void draw_signals(void) {
    static uint32_t out[VIEW_H][DECODED_W];
    static const char *const name[SIGNAL_COUNT] = { "signal-rf", "signal-rca", "signal-svhs", "signal-rgb" };
    begin(TAB_OPTS);
    render_pause(&p, &m, &d, &g, &rom, view);
    signal_decode(view[0], VIEW_W, VIEW_W, SIGNAL_RF, 0, out[0], sizeof out[0]);
    write_picture("signal-rf-options", out[0], DECODED_W);
    p.open = false;
    render_game(&g, &rom, view);
    double light[SIGNAL_COUNT][3] = { { 0 } };
    for (int i = 0; i < SIGNAL_COUNT; i++) {
        const Uint64 before = SDL_GetTicksNS();
        for (unsigned tick = 0; tick < 30; tick++) signal_decode(view[0], VIEW_W, VIEW_W, (SignalQuality)i, tick, out[0], sizeof out[0]);
        printf("%s: %.2f ms a picture\n", name[i], (double)(SDL_GetTicksNS() - before) / 30e6);
        for (int y = 0; y < VIEW_H; y++)
            for (int x = 0; x < DECODED_W; x++)
                for (int c = 0; c < 3; c++) light[i][c] += (out[y][x] >> (16 - c * 8) & 255) / (double)(VIEW_H * DECODED_W);
        write_picture(name[i], out[0], DECODED_W);
        for (int c = 0; c < 3; c++) check(SDL_fabs(light[i][c] - light[0][c]) < 9, "a cable makes the picture brighter or another color");
    }
}

/* Outside the dungeons: every square of an area fits on its map, with only what he has seen. */
/* The second screen's map is the Map page's, but for the buttons and what they do. */
static void check_second(const char *name) {
    static Color page[VIEW_H][VIEW_W];
    begin(TAB_MAP);
    check(secondmap_there(&g), "there is a map for the second screen");
    p.map.clock = 0;
    render_pause(&p, &m, &d, &g, &rom, page);
    render_secondmap(&g, 0, view);
    bool top = true, same = true, words = false;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            if (y < TABS_H) top &= view[y][x] == 0x0F;
            else if (p.local_map && x > 180 && y >= 184) words |= view[y][x] != 0x0F;
            else same &= view[y][x] == page[y][x];
        }
    check(top, "no buttons on the second screen");
    check(same, "the second screen has the same map");
    check(!words, "and no words about buttons");
    static uint32_t pixels[VIEW_H][VIEW_W];
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) pixels[y][x] = color_rgb(view[y][x]);
    write_picture(name, pixels[0], VIEW_W);
}

static void check_areas(void) {
    for (int room = 0; room < ROOM_COUNT; room++) {
        if (world_area(room) == AREA_UNUSED || world_area(room) == AREA_SHOP || room == ROOM_MAZE || room == ROOM_MAZE_SHOP) continue;
        for (int screen = 0; screen < world_screens(room); screen++) {
            g.map = (Map){ 0 };
            g.room.id = room;
            map_visit(&g.map, room, screen);
            p = (Pause){ 0 };
            pause_open(&p, &m, &g, none, TAB_MAP);
            check(p.open && p.local_map, "every room outside the dungeons has a local map");
            p.map.clock = 0;
            render_pause(&p, &m, &d, &g, &rom, view);
            int you = 0, floor = 0;
            for (int y = 40; y < 232; y++)
                for (int x = 8; x < 176; x++) you += view[y][x] == 0x27, floor += view[y][x] == 0x1C || view[y][x] == 0x17;
            if (you != 36 || floor < 100 || floor > 192) printf("room %02X screen %d: %d and %d dots\n", room, screen, you, floor), problems++;
        }
    }
    g.map = (Map){ 0 };
    g.map.entrances = 0x3FF;
    for (int room = 0; room < ROOM_COUNT; room++)
        if (map_original(room) == room && world_area(room) != AREA_SHOP) g.map.visited[room] = 0xFF;
    static const struct { uint8_t room, screen; const char *name; } PLACE[] = { { 0x26, 0, "area-castle" }, { 1, 2, "area-tower-1" }, { 0x1F, 0, "area-tower-6" }, { 0x24, 0, "area-tower-7" }, { 0x39, 1, "area-last" } };
    for (size_t i = 0; i < sizeof PLACE / sizeof *PLACE; i++) {
        g.room.id = PLACE[i].room;
        map_visit(&g.map, PLACE[i].room, PLACE[i].screen);
        begin(TAB_MAP);
        render_pause(&p, &m, &d, &g, &rom, view);
        static uint32_t pixels[VIEW_H][VIEW_W];
        for (int y = 0; y < VIEW_H; y++)
            for (int x = 0; x < VIEW_W; x++) pixels[y][x] = color_rgb(view[y][x]);
        write_picture(PLACE[i].name, pixels[0], VIEW_W);
    }
    pause_tap(&p, &m, &g, 190, 200);
    check(!p.local_map, "a finger on the words goes to the world's");
    pause_tap(&p, &m, &g, 100, 150);
    check(!p.local_map, "but not one on the map");
    pause_tap(&p, &m, &g, 20, 40);
    check(p.local_map, "and one on its button goes back");
    pause_tap(&p, &m, &g, 150, 10);
    check(at(TAB_OPTS, true), "a finger on a page's button opens it");
    begin(TAB_MAP);
    press(BTN_A);
    press(BTN_SELECT);
    begin(TAB_MAP);
    check(p.local_map, "it starts with the local map every time");
    change_set(&g, CHANGE_AREA_MAP, false);
    begin(TAB_MAP);
    press(BTN_A);
    check(!p.local_map, "without its switch there is only the world's");
    check_second("second-world");
    change_set(&g, CHANGE_WORLD_MAP, false);
    check(!secondmap_there(&g), "without any map there is none for the second screen");
    all_changes();
    check_second("second-area");
    all_changes();
}

/* No page of the 16-bit graphics has a dot left in the NES's colors, and each has many colors. */
static void check_rich(void) {
    graphics_set(&g, GRAPHICS_16BIT);
    for (int page = 0; page < TAB_COUNT * 2; page++) {
        static bool used[1 << 16];
        int left = 0, colors = 0;
        begin((PauseTab)(page / 2));
        if (page & 1) press(BTN_A); /* the other map, or into the page */
        render_pause(&p, &m, &d, &g, &rom, view);
        memset(used, 0, sizeof used);
        for (int i = 0; i < VIEW_H * VIEW_W; i++) {
            const Color c = view[i / VIEW_W][i % VIEW_W];
            left += !(c & COLOR_RICH);
            colors += !used[c];
            used[c] = true;
        }
        check(left == 0, "a page of the 16-bit graphics has NES colors");
        check(colors > 40, "a page of the 16-bit graphics has few colors");
    }
    graphics_set(&g, GRAPHICS_8BIT);
}

int main(int argc, char **argv) {
    static uint8_t image[16 + ROM_PRG_SIZE + 1];
    FILE *f = argc > 2 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: pause_check ROM EMPTY_FOLDER\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    folder = argv[2];
    g.new_art = true;
    game_start(&g, &rom);
    for (int i = 0; i < 3; i++) game_step(&g, &rom, 0);
    check_row();
    check_items();
    check_options();
    check_bind();
    check_words();
    check_kept();
    draw_signals();
    game_enter(&g, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .cell = 0x77, .x = 0x78, .y = 0x87 });
    g.map.dungeon_maps = g.map.compasses = 0x3FF;
    for (int i = 0; i < 3; i++) game_step(&g, &rom, 0);
    begin(TAB_MAP);
    check(p.local_map, "in a dungeon its own map comes first");
    save("dungeon");
    press(BTN_A);
    check(!p.local_map && p.open, "and A goes to the world's");
    save("dungeon-world");
    press(BTN_A);
    check(p.local_map, "and back");
    check_areas();
    check_rich();
    printf("%d problems\n", problems);
    return problems > 0;
}
