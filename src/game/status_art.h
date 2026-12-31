/* The status bar's picture, made by tools/art/status.py. */
#pragma once
#include <stdint.h>

extern const uint8_t status_palette[4][4];
extern const uint8_t status_steel[4];     /* by sword: color 1 of palette 2 */
extern const uint8_t status_block[2 * 16]; /* palette of each 16x16 block */
extern const uint8_t status_name[4 * 32]; /* tiles with nothing filled in */
extern const uint8_t status_digit[10];
extern const uint8_t status_gauge[3][9];  /* left end, middle, right end; by pixels lit */
extern const uint8_t status_sword[4 * 4]; /* by sword: upper left, upper right, lower left, lower right */
extern const uint8_t status_bell[3 * 6];  /* by state: two rows of a bell's two halves and the whole of the next */
extern const uint8_t status_necklace[2];  /* the Red Necklace at the end of the gauge, over two rows */
extern const uint8_t status_agate[2];     /* the Agate Necklace, in palette 0 */
extern const uint8_t status_empty[2];     /* the bells' two rows without any */
extern const uint8_t status_spell[6][2];  /* by Spell, then a broken Red Necklace: palette and tile */
extern const uint8_t status_curse[2 * 4]; /* the curse as the first in the row and as a later one: two tiles above two, from the column before */
extern const uint8_t status_second[20][2]; /* the digits as they stand in the bells' two rows, and then in red for a curse */
extern const uint8_t status_tile[][16];
