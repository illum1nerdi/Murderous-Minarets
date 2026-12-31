/* The three saves on a screen of their own, to save into one or to load one. It knows no
 * files: whoever opens it hands over what is in the slots, and does what it asks for. */
#pragma once
#include "save.h"

/* The lines above this one are left alone when saving: the buttons of the pause menu lie there. */
enum { SAVEMENU_TOP = 24 };

typedef enum { SAVEMENU_SAVE, SAVEMENU_LOAD } SaveMenuUse;

typedef enum {
    ASK_NOTHING,
    ASK_STORE, ASK_LOAD, /* the slot menu->place */
    ASK_UP,              /* up from the first slot */
    ASK_BACK
} SaveMenuAsk;

typedef struct {
    SaveMenuUse use;
    SaveSlot slot[SAVE_SLOTS];
    uint8_t place; /* the highlighted slot */
    bool sure;     /* he is asked whether to replace what is in it */
    uint8_t note;  /* SaveNote: what came of it */
    uint8_t before;
    unsigned clock;
} SaveMenu;

/* The highlight starts on the slot this game was last saved in or loaded from, else on an
 * empty one to save, and on the latest to load. */
void savemenu_open(SaveMenu *menu, SaveMenuUse use, const Game *game, const SaveSlot slot[SAVE_SLOTS]);

/* One step, with the buttons that are down. */
SaveMenuAsk savemenu_step(SaveMenu *menu, Game *game, uint8_t buttons);

/* The answer to ASK_STORE or ASK_LOAD, with what is in the slots now. */
void savemenu_answer(SaveMenu *menu, Game *game, bool done, const SaveSlot slot[SAVE_SLOTS]);

/* active: the highlight is here, not on the buttons above. */
void render_savemenu(const SaveMenu *menu, const Rom *rom, bool active, bool rich, Color out[VIEW_H][VIEW_W]);
