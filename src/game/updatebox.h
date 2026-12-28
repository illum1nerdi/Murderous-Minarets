/* The box on the title screen that offers a newer version, and tells how getting it goes. It
 * knows nothing of the internet: src/main.c opens it, and does what it asks for. */
#pragma once
#include "render.h"

typedef enum {
    BOX_ASK,     /* whether to update */
    BOX_LOAD,    /* the download runs */
    BOX_CONFIRM, /* the system asks him as well */
    BOX_FAILED
} UpdateBoxPage;

typedef enum { BOX_NOTHING, BOX_UPDATE /* yes, get it */, BOX_CLOSED /* no, or stop it, or he has read what failed */ } UpdateBoxAsk;

typedef struct {
    bool open;
    UpdateBoxPage page;
    const char *now, *fresh; /* the versions, without the v */
    bool confirms;           /* the system will ask him, and the game doesn't start again by itself */
    const char *problem;     /* what failed, a line or two */
    int percent;             /* of the download; at 100 it is being checked */
    bool no;                 /* the highlight is on No */
    uint8_t before;
    unsigned clock;          /* on this page */
} UpdateBox;

void updatebox_open(UpdateBox *box, const char *now, const char *fresh, bool confirms);
void updatebox_show(UpdateBox *box, UpdateBoxPage page);

/* One step, with the buttons that are down. Sounds are asked for through the game. */
UpdateBoxAsk updatebox_step(UpdateBox *box, Game *game, uint8_t buttons);

/* A finger at this place in the picture. */
UpdateBoxAsk updatebox_tap(UpdateBox *box, int x, int y);

/* Over what is there. */
void render_updatebox(const UpdateBox *box, uint8_t out[VIEW_H][VIEW_W]);
