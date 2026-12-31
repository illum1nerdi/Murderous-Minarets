/* The title screen: how long its scenes take, what the buttons do, and that both ways of
 * drawing it stay inside the picture. With a file name, writes the original's way of
 * showing it, a picture for each step, which compare_title.py checks.
 *
 * usage: title_check ROM [FILE STEPS] */
#include "game/buttons.h"
#include "game/title.h"
#include "view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GUARD = 0xEE, EDGE = 64 };

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static struct { uint8_t before[EDGE]; Color view[VIEW_H][VIEW_W]; uint8_t after[EDGE]; } p;
static Rom rom;
static Game g;
static Title t;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s\n", what);
    problems++;
}

static TitleChoice press(uint8_t buttons) {
    const TitleChoice choice = title_step(&t, &g, buttons);
    return choice ? choice : title_step(&t, &g, 0);
}

/* A new game: the story, and then the game. */
static bool begins(uint8_t chosen_with, uint8_t skipped_with) {
    if (press(chosen_with) != TITLE_STAY || !t.open || t.scene != TITLE_OPENING) return false;
    for (int i = 0; i < 60; i++) title_step(&t, &g, 0);
    static const uint8_t others[] = { BTN_B, BTN_SELECT, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT };
    for (size_t i = 0; i < sizeof others; i++)
        if (press(others[i]) != TITLE_STAY || !t.open || t.scene != TITLE_OPENING) return false;
    return title_step(&t, &g, skipped_with) == TITLE_NEW_GAME && !t.open;
}

static void draw(void) {
    memset(&p, GUARD, sizeof p);
    render_title(&t, &g, &rom, p.view);
    for (int i = 0; i < EDGE; i++) check(p.before[i] == GUARD && p.after[i] == GUARD, "it draws outside the picture");
    int odd = 0;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) odd += p.view[y][x] >= 64;
    check(!odd, "every dot has an NES color");
}

static int steps_until(TitleScene scene, bool drawing) {
    int n = 0;
    for (; n < 10000 && t.scene != scene; n++) {
        check(title_step(&t, &g, 0) == TITLE_STAY, "it waits for a button");
        if (drawing && n % 7 == 0) draw();
    }
    return n;
}

int main(int argc, char **argv) {
    const char *error = NULL;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return puts("usage: title_check ROM [FILE STEPS]"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    if (!rom_load(&rom, image, size, &error)) return puts(error), 2;
    g.new_art = true;
    game_start(&g, &rom);

    if (argc > 3) {
        change_set(&g, CHANGE_TITLE, false);
        change_set(&g, CHANGE_QUIT, false);
        change_set(&g, CHANGE_STORY_TEXT, false);
        title_open(&t, &g, &rom, false);
        f = fopen(argv[2], "wb");
        if (!f) return puts("can't write"), 2;
        for (int n = atoi(argv[3]); n > 0; n--) {
            draw();
            write_view(p.view[0], VIEW_H * VIEW_W, f);
            title_step(&t, &g, 0);
        }
        return fclose(f) != 0;
    }

    const bool japan = rom.release == ROM_JAPAN;
    for (int way = 0; way < 8; way++) { /* new and original, without and with a save, and with either text */
        change_set(&g, CHANGE_TITLE, way % 4 < 2);
        change_set(&g, CHANGE_STORY_TEXT, way < 4);
        title_open(&t, &g, &rom, way & 1);
        check(g.music == (way % 4 < 2 ? SOUND_TITLE : SOUND_STOP) && !g.jingle, "its music");
        draw();
        const int slide = steps_until(TITLE_WAIT, true), wait = steps_until(TITLE_STORY, true), story = steps_until(TITLE_SLIDE, true);
        check(slide == 222 && wait == 390 && story == (way < 4 ? japan ? 4875 : 5472 : japan ? 5038 : 5706), "how long its scenes take");
    }
    change_set(&g, CHANGE_STORY_TEXT, true);
    change_set(&g, CHANGE_TITLE, true);
    g.music = SOUND_NONE;
    press(0);
    check(g.music == SOUND_TITLE, "the switch brings its music back");

    for (int way = 0; way < 4; way++) { /* Quit, by button and by finger */
        change_set(&g, CHANGE_TITLE, way < 2);
        title_open(&t, &g, &rom, way & 1);
        steps_until(TITLE_WAIT, false);
        const TitleChoice usual = way & 1 ? TITLE_CONTINUE : TITLE_NEW_GAME;
        check(t.choice == usual && title_tap(&t, &g, -1, -1) && t.choice == usual, "a finger beside the picture is Start");
        press(BTN_UP);
        if (way & 1) press(BTN_UP);
        check(t.choice == TITLE_QUIT, "up from the first is Quit");
        draw();
        check(!title_tap(&t, &g, 100, 60), "which a finger anywhere does not choose");
        const int top = way < 2 ? 212 : 137;
        static const TitleChoice with[] = { TITLE_NEW_GAME, TITLE_CONTINUE, TITLE_LOAD, TITLE_QUIT }, without[] = { TITLE_NEW_GAME, TITLE_QUIT };
        for (int i = 0; i < (way & 1 ? 4 : 2); i++)
            for (int dy = 0; dy < 8; dy++) check(title_tap(&t, &g, way & 1 ? 70 + i / 2 * 80 : 120, top + i % 2 * 10 + dy) && t.choice == (way & 1 ? with : without)[i], "a finger chooses the line it is on");
        if (way & 1) {
            press(BTN_LEFT);
            check(t.choice == TITLE_CONTINUE, "left goes to the other column");
            press(BTN_RIGHT);
        }
        check(press(BTN_START) == TITLE_QUIT && t.open, "and Quit leaves the title up");
        press(BTN_DOWN);
        check(t.choice == TITLE_NEW_GAME, "round to the first");
        press(BTN_UP);
        change_set(&g, CHANGE_QUIT, false);
        press(0);
        check(t.choice == TITLE_NEW_GAME, "switched off, it is gone");
        draw();
        change_set(&g, CHANGE_QUIT, true);
    }
    change_set(&g, CHANGE_TITLE, true);
    change_set(&g, CHANGE_QUIT, false);
    title_open(&t, &g, &rom, false);
    check(title_step(&t, &g, BTN_START) == TITLE_STAY && t.scene == TITLE_SLIDE, "a button held from before does nothing");
    title_step(&t, &g, 0);
    check(press(BTN_START) == TITLE_STAY && t.scene == TITLE_WAIT, "Start brings the picture down at once");
    press(BTN_DOWN);
    check(t.choice == TITLE_NEW_GAME, "without a save there is nothing to choose");
    check(begins(BTN_START, BTN_START), "Start begins a new game with the story, and skips that");

    for (int way = 0; way < 3; way++) { /* the story of a new game: to its end, in each look, then without it */
        title_open(&t, &g, &rom, false);
        title_step(&t, &g, 0);
        press(BTN_START);
        change_set(&g, CHANGE_TITLE, !way);
        change_set(&g, CHANGE_OPENING, way < 2);
        TitleChoice choice = title_step(&t, &g, BTN_A);
        check((choice == TITLE_NEW_GAME) == (way == 2), "the switch takes the story away");
        int steps = 0;
        for (; steps < 10000 && choice == TITLE_STAY; steps++) {
            if (steps % 7 == 0) draw();
            choice = title_step(&t, &g, steps < 100 ? BTN_A : 0); /* the button that chose it, still held, does not skip it */
        }
        check(choice == TITLE_NEW_GAME && !t.open && steps == (way == 2 ? 0 : japan ? 4875 : 5472), "the game begins when the story is over");
    }
    change_set(&g, CHANGE_TITLE, true);
    change_set(&g, CHANGE_OPENING, true);

    change_set(&g, CHANGE_QUIT, true);
    title_open(&t, &g, &rom, true);
    steps_until(TITLE_STORY, false);
    check(press(BTN_A) == TITLE_STAY && t.scene == TITLE_WAIT, "a button ends the story");
    check(t.choice == TITLE_CONTINUE, "with a save he is offered to continue");
    press(BTN_DOWN);
    check(t.choice == TITLE_LOAD && g.effect == SOUND_MOVE, "down moves to load");
    draw();
    check(press(BTN_START) == TITLE_LOAD && t.open && t.scene == TITLE_WAIT, "which keeps the title open");
    press(BTN_DOWN);
    press(BTN_DOWN);
    check(t.choice == TITLE_NEW_GAME, "down again, past Quit, is a new game");
    press(BTN_UP);
    press(BTN_UP);
    press(BTN_UP);
    check(press(BTN_START) == TITLE_CONTINUE && !t.open, "and up twice is back at continue");
    title_open(&t, &g, &rom, true);
    title_step(&t, &g, 0);
    press(BTN_START);
    press(BTN_SELECT);
    press(BTN_SELECT);
    press(BTN_SELECT);
    check(begins(BTN_A, BTN_A), "Select moves too, and A chooses, and skips the story");

    /* The button beside the version. */
    t.version = "0.123";
    t.checks = true;
    title_open(&t, &g, &rom, true);
    title_step(&t, &g, 0);
    check(!title_checks(&t, &g), "it can't be used before the picture stands still");
    press(BTN_START);
    for (int way = 0; way < 2; way++) {
        change_set(&g, CHANGE_TITLE, !way);
        for (int style = BUTTONS_XBOX; style < BUTTON_STYLES; style++) {
            static const ButtonFace faces[SIGNS] = { [SIGNS - 1] = { CAP_UPPER, "" } }, keys[SIGNS] = { [SIGNS - 1] = { CAP_TEXT, "Y" } };
            static Color with[VIEW_H][VIEW_W];
            buttons_show((ButtonStyle)style, true, style == BUTTONS_KEYBOARD ? keys : faces);
            draw();
            memcpy(with, p.view, sizeof with);
            t.checks = false;
            draw();
            t.checks = true;
            int outside = 0, dots = 0;
            for (int y = 0; y < VIEW_H; y++)
                for (int x = 0; x < VIEW_W; x++) {
                    if (with[y][x] == p.view[y][x]) continue;
                    dots++;
                    outside += !title_tap_version(&t, &g, x, y) || (y >= 212 && x < 178);
                }
            check(dots > 40 && !outside, "its sign is there, where a finger finds it, and clear of Quit");
        }
        check(title_checks(&t, &g) && !title_tap_version(&t, &g, 150, 225) && !title_tap_version(&t, &g, 128, 100), "a finger elsewhere is not for it");
    }
    change_set(&g, CHANGE_VERSION, false);
    check(!title_checks(&t, &g) && !title_tap_version(&t, &g, 230, 228), "without the version there is none");
    change_set(&g, CHANGE_VERSION, true);
    t.checks = false;
    check(!title_checks(&t, &g) && !title_tap_version(&t, &g, 230, 228), "nor for a copy that may not look");
    printf("%d problems\n", problems);
    return problems != 0;
}
