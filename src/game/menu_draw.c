#include "menu_draw.h"

#include "buttons.h"
#include "items.h"
#include "menu_art.h"

enum { ROWS = 30 };

void menu_draw_tile(int number, int palette, int x, int y, bool see_through, bool flip_x, bool flip_y, uint8_t out[VIEW_H][VIEW_W]) {
    const uint8_t *tile = menu_tile[number];
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 8; col++) {
            const int sy = flip_y ? 7 - row : row, sx = flip_x ? 7 - col : col;
            const int c = (tile[sy] >> (7 - sx) & 1) | (tile[sy + 8] >> (7 - sx) & 1) << 1;
            if (c || !see_through) out[y + row][x + col] = menu_palette[palette][c];
        }
}

void menu_draw_screen(const uint16_t name[], const uint8_t block[], uint8_t out[VIEW_H][VIEW_W]) {
    for (int i = 0; i < ROWS * COLS; i++) menu_draw_tile(name[i], block[i], i % COLS * 8, i / COLS * 8, false, false, false, out);
}

int menu_text_length(const char *text) {
    int n = 0;
    while (text[n]) n++;
    return n;
}

void menu_draw_text(const char *text, int count, int col, int row, int font, uint8_t out[VIEW_H][VIEW_W]) {
    for (int i = 0; i < count; i++) menu_draw_tile(menu_font[font][buttons_letter(text[i]) - ' '], GOLD, (col + i) * 8, row * 8, false, false, false, out);
    buttons_draw(text, count, col * 8, row * 8, out);
}

void menu_draw_words(const char *text, int col, int row, int font, uint8_t out[VIEW_H][VIEW_W]) {
    menu_draw_text(text, menu_text_length(text), col, row, font, out);
}

/* Ends just before the column. */
void menu_draw_number(int value, int end, int row, uint8_t out[VIEW_H][VIEW_W]) {
    do {
        const char digit = (char)('0' + value % 10);
        menu_draw_text(&digit, 1, --end, row, WHITE_TEXT, out);
    } while (value /= 10);
}

/* The explanation, broken between words. */
void menu_draw_help(const char *text, int row, uint8_t out[VIEW_H][VIEW_W]) {
    while (*text) {
        int count = menu_text_length(text);
        if (count > ITEM_HELP_WIDTH)
            for (count = ITEM_HELP_WIDTH; count > 1 && text[count] != ' '; count--) {}
        menu_draw_text(text, count, TEXT_COL, row, WHITE_TEXT, out);
        text += count;
        if (*text == ' ') text++;
        row++;
    }
}

void menu_draw_frame(int left, int top, int right, int bottom, bool bright, uint8_t out[VIEW_H][VIEW_W]) {
    enum { BLACK = 0x0F };
    const uint8_t light = menu_palette[GOLD][bright ? 3 : 1], body = menu_palette[GOLD][bright ? 2 : 1];
    for (int y = top; y <= bottom; y++)
        for (int x = left; x <= right; x++) {
            const int dx = x - left < right - x ? x - left : right - x, dy = y - top < bottom - y ? y - top : bottom - y;
            if (dx + dy < 1) continue;
            const int in = dx < dy ? dx : dy;
            const bool stud = bright && dx >= 2 && dx <= 3 && dy >= 2 && dy <= 3;
            out[y][x] = stud ? light : in == 0 ? (y == top || x == left ? light : body) : in == 1 && bright ? body : BLACK;
        }
}
