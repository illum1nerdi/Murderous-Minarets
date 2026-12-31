#include "buttons.h"

#include "menu_art.h"

static ButtonStyle shown = BUTTONS_XBOX, pad_style = BUTTONS_XBOX;
static bool is_known;
static ButtonFace faces[SIGNS] = { { CAP_LOWER, "" }, { CAP_RIGHT, "" }, { CAP_LEFT, "" }, { CAP_LOWER, "" }, { CAP_SELECT, "" }, { CAP_START, "" }, { CAP_UPPER, "" } };

void buttons_show(ButtonStyle style, bool known, const ButtonFace face[SIGNS]) {
    shown = style;
    if (style < BUTTONS_KEYBOARD) pad_style = style;
    is_known = known;
    for (int i = 0; i < SIGNS; i++) faces[i] = face[i];
}

bool buttons_known(void) { return is_known && shown != BUTTONS_TOUCH; }

const char *buttons_start_word(void) {
    static const char *const word[BUTTONS_KEYBOARD][CAP_START] = {
        [BUTTONS_XBOX] = { "A", "B", "X", "Y", "VIEW", "MENU" }, [BUTTONS_PLAYSTATION] = { "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "CREATE", "OPTIONS" },
        [BUTTONS_SWITCH] = { "B", "A", "Y", "X", "-", "+" },
    };
    static const char *const arrow[] = { "UP", "DOWN", "LEFT", "RIGHT", "ENTER" };
    const ButtonFace *start = &faces[SIGN_START[0] - SIGN_OK[0]];
    if (!buttons_known()) return "START";
    if (start->kind == CAP_TEXT) return start->text;
    return start->kind >= CAP_ARROW_UP ? arrow[start->kind - CAP_ARROW_UP] : word[pad_style][start->kind - CAP_LOWER];
}

/* 1 is the button, 2 its shaded edge and 3 what is on it: three colors, as an NES sprite has. */
typedef struct {
    uint8_t color[3];
    char dot[BUTTON_ART][BUTTON_ART + 1];
} Sign;

#define GREEN { 0x1A, 0x0A, 0x30 }
#define RED { 0x16, 0x06, 0x30 }
#define BLUE { 0x11, 0x01, 0x30 }
#define YELLOW { 0x27, 0x17, 0x0F }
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

#define TRIANGLE { \
    "...11111...", "..1111111..", ".111131111.", "11111311112", \
    "11113131112", "11113131112", "11131113112", "11133333112", \
    ".111111122.", "..1111122..", "...22222..." }

#define AROUND { \
    "...11111...", "..1111111..", ".111333131.", "11131113312", \
    "11311133312", "11311111112", "11311111312", "11131113112", \
    ".111333122.", "..1111122..", "...22222..." }

/* By style and kind of face, from CAP_LOWER on. */
static const Sign sign[BUTTONS_KEYBOARD][CAP_START] = {
    [BUTTONS_XBOX] = { { GREEN, LETTER_A }, { RED, LETTER_B }, { BLUE, LETTER_X }, { YELLOW, LETTER_Y }, { DARK(0x30), VIEW }, { DARK(0x30), MENU } },
    [BUTTONS_PLAYSTATION] = { { DARK(0x31), CROSS }, { DARK(0x26), CIRCLE }, { DARK(0x35), SQUARE }, { DARK(0x2A), TRIANGLE }, { DARK(0x30), SHARE }, { DARK(0x30), OPTIONS } },
    [BUTTONS_SWITCH] = { { PALE, LETTER_B }, { PALE, LETTER_A }, { PALE, LETTER_Y }, { PALE, LETTER_X }, { PALE, MINUS }, { PALE, PLUS } },
};
static const Sign enter = { PALE, KEY_ENTER }, around = { DARK(0x30), AROUND };

static void put(int x, int y, uint8_t color, uint8_t out[VIEW_H][VIEW_W]) {
    if (x >= 0 && x < VIEW_W && y >= 0 && y < VIEW_H) out[y][x] = color;
}

static void draw_sign(const Sign *s, int x, int y, uint8_t out[VIEW_H][VIEW_W]) {
    for (int row = 0; row < BUTTON_ART; row++)
        for (int col = 0; col < BUTTON_ART; col++)
            if (s->dot[row][col] != '.') put(x + col, y + row, s->color[s->dot[row][col] - '1'], out);
}

/* Letters of 3x5, for two on one button: each digit is a row. */
static const uint16_t SMALL[36] = {
    075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717, /* 0 to 9 */
    025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227, 011152, 055655, 044447, 057755, /* A to M */
    065555, 025552, 065644, 025563, 065655, 034216, 072222, 055557, 055552, 055775, 055255, 055222, 071247, /* N to Z */
};

static int small_number(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : -1; }

/* A square button with letters or an arrow. */
static void draw_cap(const ButtonFace *face, const uint8_t color[3], int x, int y, uint8_t out[VIEW_H][VIEW_W]) {
    enum { LAST = BUTTON_ART - 1 };
    static const char arrow[2][7][8] = {
        { "...#...", "..###..", ".#####.", "...#...", "...#...", "...#...", "......." }, { "...#...", "..##...", ".######", "..##...", "...#...", ".......", "......." },
    };
    for (int row = 0; row < BUTTON_ART; row++)
        for (int col = 0; col < BUTTON_ART; col++)
            if ((row && row != LAST) || (col && col != LAST)) put(x + col, y + row, color[row == LAST || col == LAST], out);
    if (face->kind >= CAP_ARROW_UP) {
        const bool across = face->kind == CAP_ARROW_LEFT || face->kind == CAP_ARROW_RIGHT;
        for (int row = 0; row < 7; row++)
            for (int col = 0; col < 7; col++)
                if (arrow[across][row][col] == '#')
                    put(x + 2 + (face->kind == CAP_ARROW_RIGHT ? 6 - col : col), y + (across ? 3 + row : face->kind == CAP_ARROW_UP ? 2 + row : 8 - row), color[2], out);
        return;
    }
    if (!face->text[1]) {
        const char c = face->text[0] > ' ' ? face->text[0] : '?';
        const uint8_t *tile = menu_tile[menu_font[0][c - ' ']];
        for (int row = 0; row < 8; row++)
            for (int col = 0; col < 8; col++)
                if ((tile[row] | tile[row + 8]) >> (7 - col) & 1) put(x + 2 + col, y + 2 + row, color[2], out);
        return;
    }
    for (int i = 0; i < 2; i++) {
        const int number = small_number(face->text[i]);
        for (int dot = 0; number >= 0 && dot < 15; dot++)
            if (SMALL[number] >> (14 - dot) & 1) put(x + 2 + i * 4 + dot % 3, y + 3 + dot / 3, color[2], out);
    }
}

enum { LETTER = 8, OVER = 2 /* the letters fill the upper left 7x7 of their places */ };

void button_draw_face(const ButtonFace *face, bool key, int x, int y, uint8_t out[VIEW_H][VIEW_W]) {
    static const uint8_t dark[3] = DARK(0x30), pale[3] = PALE;
    x -= OVER, y -= OVER;
    if (face->kind == CAP_ENTER) draw_sign(&enter, x, y, out);
    else if (face->kind == CAP_TEXT || face->kind >= CAP_ARROW_UP) draw_cap(face, key || pad_style == BUTTONS_SWITCH ? pale : dark, x, y, out);
    else draw_sign(&sign[pad_style][face->kind - CAP_LOWER], x, y, out);
}

/* Which one a letter stands for, or -1. */
static int sign_number(char c) { return c >= SIGN_OK[0] && c <= SIGN_CHECK[0] ? c - SIGN_OK[0] : -1; }

/* The glass has plain letters. Its other buttons have words, which nothing here can write. */
char buttons_letter(char c) {
    const int number = sign_number(c);
    if (number < 0) return c;
    return shown == BUTTONS_TOUCH ? "ABAB   "[number] : ' ';
}

void buttons_draw(const char *text, int count, int x, int y, uint8_t out[VIEW_H][VIEW_W]) {
    for (int i = 0; i < count && text[i]; i++) {
        const int number = sign_number(text[i]);
        if (shown == BUTTONS_TOUCH && text[i] == SIGN_CHECK[0]) draw_sign(&around, x + i * LETTER - OVER, y - OVER, out);
        if (number >= 0 && shown != BUTTONS_TOUCH) button_draw_face(&faces[number], shown == BUTTONS_KEYBOARD, x + i * LETTER, y, out);
    }
}
