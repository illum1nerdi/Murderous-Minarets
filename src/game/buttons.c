#include "buttons.h"

enum { SIGNS = 6 };

static ButtonStyle shown = BUTTONS_XBOX;
static bool is_known;

void buttons_show(ButtonStyle style, bool known) {
    shown = style;
    is_known = known;
}

bool buttons_known(void) { return is_known && shown != BUTTONS_TOUCH; }

const char *buttons_start_word(void) {
    static const char *const word[BUTTON_STYLES] = {
        [BUTTONS_XBOX] = "MENU", [BUTTONS_PLAYSTATION] = "OPTIONS", [BUTTONS_SWITCH] = "+", [BUTTONS_KEYBOARD] = "ENTER",
    };
    return buttons_known() ? word[shown] : "START";
}

/* 1 is the button, 2 its shaded edge and 3 what is on it: three colors, as an NES sprite has. */
typedef struct {
    uint8_t color[3];
    char dot[BUTTON_ART][BUTTON_ART + 1];
} Sign;

#define GREEN { 0x1A, 0x0A, 0x30 }
#define RED { 0x16, 0x06, 0x30 }
#define BLUE { 0x11, 0x01, 0x30 }
#define DARK(mark) { 0x2D, 0x00, mark }
#define PALE { 0x10, 0x00, 0x0F }

#define LETTER_A { \
    "...11111...", "..1111111..", ".111333111.", "11133133112", \
    "11133133112", "11133333112", "11133133112", "11133133112", \
    ".113313322.", "..1111122..", "...22222..." }
#define LETTER_B { \
    "...11111...", "..1111111..", ".113333111.", "11133133112", \
    "11133133112", "11133331112", "11133133112", "11133133112", \
    ".113333122.", "..1111122..", "...22222..." }
#define LETTER_X { \
    "...11111...", "..1111111..", ".113313311.", "11133133112", \
    "11113331112", "11111311112", "11113331112", "11133133112", \
    ".113313322.", "..1111122..", "...22222..." }
#define LETTER_Y { \
    "...11111...", "..1111111..", ".113313311.", "11133133112", \
    "11113331112", "11113331112", "11111311112", "11111311112", \
    ".111131122.", "..1111122..", "...22222..." }
#define KEY_Z { \
    ".111111111.", "11111111112", "11133333112", "11111133112", \
    "11111331112", "11111311112", "11113311112", "11133111112", \
    "11133333112", "11111111122", ".222222222." }
#define KEY_X { \
    ".111111111.", "11111111112", "11133133112", "11133133112", \
    "11113331112", "11111311112", "11113331112", "11133133112", \
    "11133133112", "11111111122", ".222222222." }
#define KEY_M { \
    ".111111111.", "11111111112", "11131113112", "11133133112", \
    "11133333112", "11131313112", "11131113112", "11131113112", \
    "11131113112", "11111111122", ".222222222." }
#define KEY_ENTER { \
    ".111111111.", "11111111112", "11111113112", "11111113112", \
    "11111313112", "11113313112", "11133333112", "11113311112", \
    "11111311112", "11111111122", ".222222222." }
#define VIEW { \
    "...11111...", "..1111111..", ".133333111.", "11311131112", \
    "11311333312", "11311311312", "11333311312", "11111311312", \
    ".111133332.", "..1111122..", "...22222..." }
#define MENU { \
    "...11111...", "..1111111..", ".111111111.", "11333333312", \
    "11111111112", "11333333312", "11111111112", "11333333312", \
    ".111111122.", "..1111122..", "...22222..." }
#define CROSS { \
    "...11111...", "..1111111..", ".131111131.", "11331113312", \
    "11133133112", "11113331112", "11133133112", "11331113312", \
    ".131111132.", "..1111122..", "...22222..." }
#define CIRCLE { \
    "...11111...", "..1133311..", ".113333311.", "11331113312", \
    "11311111312", "11311111312", "11311111312", "11331113312", \
    ".113333322.", "..1133322..", "...22222..." }
#define SQUARE { \
    "...11111...", "..1111111..", ".133333331.", "11311111312", \
    "11311111312", "11311111312", "11311111312", "11311111312", \
    ".133333332.", "..1111122..", "...22222..." }
#define SHARE { \
    ".....3.....", ".3...3...3.", "..3..3..3..", "...........", \
    "...11111...", "..1111111..", "..1111112..", "..1111112..", \
    "..1111112..", "..1111122..", "...22222..." }
#define OPTIONS { \
    "..3333333..", "...........", "..3333333..", "...........", \
    "..3333333..", "...........", "...11111...", "..1111111..", \
    "..1111112..", "..1111122..", "...22222..." }
#define MINUS { \
    "...11111...", "..1111111..", ".111111111.", "11111111112", \
    "11333333312", "11333333312", "11333333312", "11111111112", \
    ".111111122.", "..1111122..", "...22222..." }
#define PLUS { \
    "...11111...", "..1111111..", ".111333111.", "11113331112", \
    "11333333312", "11333333312", "11333333312", "11113331112", \
    ".111333122.", "..1111122..", "...22222..." }

/* By style and sign, in the order of buttons.h. */
static const Sign sign[BUTTONS_TOUCH][SIGNS] = {
    [BUTTONS_XBOX] = { { GREEN, LETTER_A }, { RED, LETTER_B }, { BLUE, LETTER_X }, { GREEN, LETTER_A }, { DARK(0x30), VIEW }, { DARK(0x30), MENU } },
    [BUTTONS_PLAYSTATION] = { { DARK(0x31), CROSS }, { DARK(0x26), CIRCLE }, { DARK(0x35), SQUARE }, { DARK(0x31), CROSS }, { DARK(0x30), SHARE }, { DARK(0x30), OPTIONS } },
    [BUTTONS_SWITCH] = { { PALE, LETTER_B }, { PALE, LETTER_A }, { PALE, LETTER_Y }, { PALE, LETTER_B }, { PALE, MINUS }, { PALE, PLUS } },
    [BUTTONS_KEYBOARD] = { { PALE, KEY_Z }, { PALE, KEY_X }, { PALE, KEY_Z }, { PALE, KEY_X }, { PALE, KEY_M }, { PALE, KEY_ENTER } },
};

/* Which one a letter stands for, or -1. */
static int sign_number(char c) { return c >= SIGN_OK[0] && c <= SIGN_START[0] ? c - SIGN_OK[0] : -1; }

/* The glass has plain letters. Its other buttons have words, which nothing here can write. */
char buttons_letter(char c) {
    const int number = sign_number(c);
    if (number < 0) return c;
    return shown == BUTTONS_TOUCH ? "ABAB  "[number] : ' ';
}

void buttons_draw(const char *text, int count, int x, int y, uint8_t out[VIEW_H][VIEW_W]) {
    enum { LETTER = 8, OVER = 2 /* the letters fill the upper left 7x7 of their places */ };
    for (int i = 0; i < count && text[i]; i++) {
        const int number = sign_number(text[i]);
        if (number < 0 || shown == BUTTONS_TOUCH) continue;
        const Sign *s = &sign[shown][number];
        for (int row = 0; row < BUTTON_ART; row++)
            for (int col = 0; col < BUTTON_ART; col++) {
                const int px = x + i * LETTER - OVER + col, py = y - OVER + row;
                if (s->dot[row][col] != '.' && px >= 0 && px < VIEW_W && py >= 0 && py < VIEW_H) out[py][px] = s->color[s->dot[row][col] - '1'];
            }
    }
}
