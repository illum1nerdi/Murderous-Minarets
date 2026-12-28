/* Tiles and text in the look of the "Royal ledger", for the pages of the pause screen and the merchants'. */
#pragma once
#include "render.h"

enum { WHITE_TEXT, GOLD_TEXT, DIM_TEXT };
enum { GOLD = 0, RED = 1, COLS = 32, TEXT_COL = 2 }; /* GOLD and RED are palettes; the explanations start at TEXT_COL */

void menu_draw_tile(int number, int palette, int x, int y, bool see_through, bool flip_x, bool flip_y, uint8_t out[VIEW_H][VIEW_W]);

/* A whole picture from menu_art.h. */
void menu_draw_screen(const uint16_t name[], const uint8_t block[], uint8_t out[VIEW_H][VIEW_W]);

int menu_text_length(const char *text);
void menu_draw_text(const char *text, int count, int col, int row, int font, uint8_t out[VIEW_H][VIEW_W]);
void menu_draw_words(const char *text, int col, int row, int font, uint8_t out[VIEW_H][VIEW_W]);

/* Ends just before the column. */
void menu_draw_number(int value, int end, int row, uint8_t out[VIEW_H][VIEW_W]);

/* An explanation, broken between words. */
void menu_draw_help(const char *text, int row, uint8_t out[VIEW_H][VIEW_W]);

/* A black panel in the status bar's gold frame, or in a dull one. All four edges belong to it. */
void menu_draw_frame(int left, int top, int right, int bottom, bool bright, uint8_t out[VIEW_H][VIEW_W]);
