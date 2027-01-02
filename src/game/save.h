/* The saved game: everything he has found and carries, and how he came into the room he is
 * in, as a row of bytes with no trace of the machine, so that it fits a cartridge's battery
 * RAM as well as a file. src/platform/savefile.c keeps it. */
#pragma once
#include "render.h"

/* Raise it when the bytes change their meaning; save_load still reads the older ones. Version 1
 * had only one save, and none of the last lines of fields in save.c; 2 lacks the last four, 3 the last two, and 4
 * the last one. 5 has the same bytes, but is from before the dungeons' hearts were worth 20. */
enum { SAVE_VERSION = 6, SAVE_HEAD = 5,
       SAVE_SIZE_1 = SAVE_HEAD + 28 + CARRY_MAX + WORN_COUNT + SPELL_COUNT + 9 + ENTRANCE_COUNT + ROOM_COUNT
                     + ENTRANCE_COUNT * (MAZE_CELLS / 8 * 2 + FIND_KINDS * 4), /* 854 */
       SAVE_SIZE_2 = SAVE_SIZE_1 + 7, SAVE_SIZE_3 = SAVE_SIZE_2 + 2, SAVE_SIZE_4 = SAVE_SIZE_3 + 1, SAVE_SIZE = SAVE_SIZE_4 + 2 };

/* There are three saves. What a screen can say about one without loading it: */
enum { SAVE_SLOTS = 3 };
typedef enum { SLOT_EMPTY, SLOT_GOOD, SLOT_BAD /* there is something, but it is damaged or newer than this program */ } SlotState;
typedef struct {
    uint8_t state, area; /* SlotState, AreaId */
    uint16_t order;      /* the latest save has the highest */
    uint16_t hp, hp_max, coins;
    uint8_t bells_taken, bells_burned;
    uint8_t worn[WORN_COUNT];
    uint32_t seconds; /* played */
} SaveSlot;

/* What is in these bytes; data is NULL when there are none. */
SaveSlot save_describe(const uint8_t *data, size_t size);

/* The slot saved last, or -1, and the order the next save should have. */
int save_latest(const SaveSlot slot[SAVE_SLOTS]);
uint16_t save_next_order(const SaveSlot slot[SAVE_SLOTS]);

/* Whether he can save at this moment. */
typedef enum {
    SAVE_READY,
    SAVE_NOT_NOW,  /* he is dying, walking out, or in some scene */
    SAVE_TAKE_BELL /* the boss is beaten, and would be back if he saved without its bell */
} SaveAnswer;
SaveAnswer save_check(const Game *game);

void save_store(const Game *game, uint16_t order, uint8_t out[SAVE_SIZE]);

/* Whole, and of a version we know. */
bool save_good(const uint8_t *data, size_t size);

/* In place of game_start: he is back where he came into the room he saved in. False, and
 * nothing is changed, if the save is not good. */
bool save_load(Game *game, const Rom *rom, const uint8_t *data, size_t size);

/* What came of saving or loading. */
typedef enum {
    SAVE_NOTE_NONE,
    SAVE_NOTE_DONE, SAVE_NOTE_FAILED, SAVE_NOTE_NOT_NOW, SAVE_NOTE_TAKE_BELL
} SaveNote;
