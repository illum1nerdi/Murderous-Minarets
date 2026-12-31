#include "updatebox.h"

#include "buttons.h"
#include "menu_art.h"
#include "menu_draw.h"

#include <stdio.h>
#include <string.h>

/* In letters of 8x8. */
enum { LEFT_COL = 2, RIGHT_COL = 29, TOP_ROW = 9, BOTTOM_ROW = 21, TEXT = 4, WIDTH = 24, ANSWER_ROW = 19, YES_COL = 7, NO_COL = 18, TILE_SIZE = 8 };

/* A button he was about to press on the title must not answer. */
enum { DEAF = 30, LOOKS_AT_LEAST = 45 };

void updatebox_open(UpdateBox *b, const char *now, const char *fresh, bool confirms) {
    *b = (UpdateBox){ .open = true, .now = now, .fresh = fresh, .confirms = confirms, .before = 0xFF, .page = fresh ? BOX_ASK : BOX_CHECK };
}

bool updatebox_hurries(const UpdateBox *b) { return b->page == BOX_CHECK && b->clock < LOOKS_AT_LEAST; }

/* It only tells him something, so any button will do. */
static bool only_tells(UpdateBoxPage page) { return page == BOX_FAILED || page >= BOX_NEWEST; }

void updatebox_show(UpdateBox *b, UpdateBoxPage page) {
    b->page = page;
    b->clock = 0;
}

static UpdateBoxAsk close(UpdateBox *b) {
    b->open = false;
    return BOX_CLOSED;
}

UpdateBoxAsk updatebox_step(UpdateBox *b, Game *g, uint8_t buttons) {
    const uint8_t fresh = buttons & (uint8_t)~b->before;
    b->before = buttons;
    if (++b->clock <= DEAF) return BOX_NOTHING;
    if (b->page != BOX_ASK) return fresh & BTN_B || (only_tells(b->page) && fresh & (BTN_A | BTN_START)) ? close(b) : BOX_NOTHING;
    if (fresh & BTN_B) return close(b);
    if (fresh & (BTN_A | BTN_START)) return b->no ? close(b) : BOX_UPDATE;
    if (fresh & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN | BTN_SELECT)) {
        b->no = !b->no;
        g->effect = SOUND_MOVE;
    }
    return BOX_NOTHING;
}

UpdateBoxAsk updatebox_tap(UpdateBox *b, int x, int y) {
    const int col = x / TILE_SIZE, row = y / TILE_SIZE;
    if (b->clock <= DEAF || x < 0 || y < 0 || row < ANSWER_ROW - 1 || row > BOTTOM_ROW || col < LEFT_COL || col > RIGHT_COL) return BOX_NOTHING;
    if (b->page != BOX_ASK) return close(b);
    return col * 2 < LEFT_COL + RIGHT_COL ? BOX_UPDATE : close(b);
}

/* ---- the picture ---- */

static void middle(const char *text, int row, int font, uint8_t out[VIEW_H][VIEW_W]) {
    menu_draw_words(text, (COLS - menu_text_length(text)) / 2, row, font, out);
}

/* Broken between words. */
static void words(const char *text, int row, uint8_t out[VIEW_H][VIEW_W]) {
    while (*text) {
        int count = menu_text_length(text);
        if (count > WIDTH)
            for (count = WIDTH; count > 1 && text[count] != ' '; count--) {}
        menu_draw_text(text, count, TEXT, row++, WHITE_TEXT, out);
        text += count;
        if (*text == ' ') text++;
    }
}

static void answer(const char *text, int col, bool here, uint8_t out[VIEW_H][VIEW_W]) {
    if (here) menu_draw_words(">", col - 2, ANSWER_ROW, GOLD_TEXT, out);
    menu_draw_words(text, col, ANSWER_ROW, here ? GOLD_TEXT : DIM_TEXT, out);
}

static void draw_bar(int percent, int row, uint8_t out[VIEW_H][VIEW_W]) {
    enum { LEFT = TEXT * TILE_SIZE, W = WIDTH * TILE_SIZE };
    for (int y = 0; y < TILE_SIZE; y++)
        for (int x = 0; x < W; x++) {
            const bool edge = y == 0 || y == TILE_SIZE - 1 || x == 0 || x == W - 1;
            out[row * TILE_SIZE + y][LEFT + x] = menu_palette[GOLD][edge ? 1 : x < W * percent / 100 ? 2 : 0];
        }
}

void render_updatebox(const UpdateBox *b, uint8_t out[VIEW_H][VIEW_W]) {
    char text[40];
    menu_draw_frame(LEFT_COL * TILE_SIZE, TOP_ROW * TILE_SIZE - 4, RIGHT_COL * TILE_SIZE + 7, BOTTOM_ROW * TILE_SIZE + 3, true, out);
    switch (b->page) {
    case BOX_ASK:
        middle("A new version is out", TOP_ROW + 1, GOLD_TEXT, out);
        snprintf(text, sizeof text, "v%.10s, you have v%.10s", b->fresh, b->now);
        middle(text, TOP_ROW + 3, WHITE_TEXT, out);
        words(b->confirms ? "Update now? Android asks too. Then open the game again." : "Update now? The game then starts again by itself.", TOP_ROW + 5, out);
        answer("Yes", YES_COL, !b->no, out);
        answer("Not now", NO_COL, b->no, out);
        break;
    case BOX_LOAD:
        snprintf(text, sizeof text, "Getting v%.10s", b->fresh);
        middle(text, TOP_ROW + 1, GOLD_TEXT, out);
        draw_bar(b->percent, TOP_ROW + 4, out);
        if (b->percent < 100) snprintf(text, sizeof text, "%d%%", b->percent);
        middle(b->percent < 100 ? text : "Checking it", TOP_ROW + 6, WHITE_TEXT, out);
        middle(SIGN_BACK " Stop", ANSWER_ROW, GOLD_TEXT, out);
        break;
    case BOX_CONFIRM:
        middle("One more step", TOP_ROW + 1, GOLD_TEXT, out);
        words("Android asks whether to update the game. Say yes there, then open the game again.", TOP_ROW + 3, out);
        middle(SIGN_BACK " Back", ANSWER_ROW, GOLD_TEXT, out);
        break;
    case BOX_CHECK: {
        enum { DOTS = 3, DOT_CLOCK = 15 };
        middle("Checking for updates", TOP_ROW + 1, GOLD_TEXT, out);
        words("Asking GitHub", TOP_ROW + 4, out);
        menu_draw_text("...", (int)(b->clock / DOT_CLOCK % (DOTS + 1)), TEXT + 13, TOP_ROW + 4, WHITE_TEXT, out);
        snprintf(text, sizeof text, "You have v%.10s", b->now);
        words(text, TOP_ROW + 6, out);
        middle(SIGN_BACK " Stop", ANSWER_ROW, GOLD_TEXT, out);
        break;
    }
    case BOX_NEWEST:
        middle("You are up to date", TOP_ROW + 1, GOLD_TEXT, out);
        snprintf(text, sizeof text, "v%.10s is the newest version.", b->now);
        words(text, TOP_ROW + 4, out);
        middle(SIGN_OK " Go on", ANSWER_ROW, GOLD_TEXT, out);
        break;
    case BOX_NO_ANSWER:
        middle("Couldn't check", TOP_ROW + 1, GOLD_TEXT, out);
        words("GitHub gave no answer. Are you connected to the internet? If so, try again later.", TOP_ROW + 4, out);
        middle(SIGN_OK " Go on", ANSWER_ROW, GOLD_TEXT, out);
        break;
    case BOX_ELSEWHERE:
        middle("A new version is out", TOP_ROW + 1, GOLD_TEXT, out);
        snprintf(text, sizeof text, "v%.10s, you have v%.10s", b->fresh, b->now);
        middle(text, TOP_ROW + 3, WHITE_TEXT, out);
        words("This copy can't update itself. Get the new one from the game's GitHub page.", TOP_ROW + 5, out);
        middle(SIGN_OK " Go on", ANSWER_ROW, GOLD_TEXT, out);
        break;
    default:
        middle("The update failed", TOP_ROW + 1, GOLD_TEXT, out);
        words(b->problem ? b->problem : "", TOP_ROW + 3, out);
        words("You still have the version from before.", TOP_ROW + 7, out);
        middle(SIGN_OK " Go on", ANSWER_ROW, GOLD_TEXT, out);
        break;
    }
}
