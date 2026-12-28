/* The screen where he chooses the buttons and keys, opened from the Options page. It only says
 * what he wants; src/main.c waits for the button and changes the Controls. */
#pragma once
#include "buttons.h"
#include "controls.h"

typedef enum { BIND_NOTHING, BIND_WAIT /* for a button or key, then bindmenu_answer */, BIND_STOP /* waiting */, BIND_RESET, BIND_CLOSE } BindAsk;

enum { KEY_NAME_MAX = 8 };

/* How the buttons of an action look now. src/main.c keeps these right. */
typedef struct {
    ButtonFace face[CONTROL_SIDES];
    char key_name[KEY_NAME_MAX]; /* for a key whose face is only short for it */
} BindRow;

typedef struct {
    bool open;
    int place; /* an Action, or ACTION_COUNT for the way back to the usual ones */
    ControlSide side;
    const char *note;
    uint16_t waiting; /* counts down while a button is awaited */
    uint8_t before;
    unsigned clock;
    BindRow row[ACTION_COUNT];
} BindMenu;

void bindmenu_open(BindMenu *menu);
BindAsk bindmenu_step(BindMenu *menu, Game *game, uint8_t buttons);

/* What came of BIND_WAIT. Moved: another action got another button. */
void bindmenu_answer(BindMenu *menu, Game *game, bool changed, bool moved);

void render_bindmenu(const BindMenu *menu, uint8_t out[VIEW_H][VIEW_W]);
