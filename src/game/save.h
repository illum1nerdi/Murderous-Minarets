/* The saved game: everything he has found and carries, and how he came into the room he is
 * in, as a row of bytes with no trace of the machine, so that it fits a cartridge's battery
 * RAM as well as a file. src/platform/savefile.c keeps it. */
#pragma once
#include "render.h"

/* Raise it when the bytes change their meaning; older saves then need a way in, in save_load. */
enum { SAVE_VERSION = 1, SAVE_HEAD = 5,
       SAVE_SIZE = SAVE_HEAD + 28 + CARRY_MAX + WORN_COUNT + SPELL_COUNT + 9 + ENTRANCE_COUNT + ROOM_COUNT
                   + ENTRANCE_COUNT * (MAZE_CELLS / 8 * 2 + FIND_KINDS * 4) }; /* 854 */

/* Whether he can save at this moment. */
typedef enum {
    SAVE_READY,
    SAVE_NOT_NOW,  /* he is dying, walking out, or in some scene */
    SAVE_TAKE_BELL /* the boss is beaten, and would be back if he saved without its bell */
} SaveAnswer;
SaveAnswer save_check(const Game *game);

void save_store(const Game *game, uint8_t out[SAVE_SIZE]);

/* Whole, and of this version. */
bool save_good(const uint8_t *data, size_t size);

/* In place of game_start: he is back where he came into the room he saved in. False, and
 * nothing is changed, if the save is not good. */
bool save_load(Game *game, const Rom *rom, const uint8_t *data, size_t size);

/* Saving from a map, with the B button. */
typedef enum {
    SAVE_NOTE_NONE,
    SAVE_NOTE_DONE, SAVE_NOTE_FAILED, SAVE_NOTE_NOT_NOW, SAVE_NOTE_TAKE_BELL,
    SAVE_NOTE_REPLACE /* the save there is another game's: once more replaces it */
} SaveNote;

/* The line that says how to save, or what came of it, on the world map or the dungeon's. */
void render_save_note(SaveNote note, bool dungeon_map, uint8_t out[VIEW_H][VIEW_W]);
