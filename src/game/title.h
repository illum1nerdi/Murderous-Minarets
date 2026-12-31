/* The title screen: the picture slides in and waits for a button. If none comes, the
 * story scrolls by and it all starts over. A new game begins with the story too. */
#pragma once
#include "render.h"

typedef enum { TITLE_SLIDE, TITLE_WAIT, TITLE_DARK, TITLE_STORY, TITLE_OPENING /* the story once a new game is chosen */ } TitleScene;

typedef enum { TITLE_STAY, TITLE_NEW_GAME, TITLE_CONTINUE, TITLE_LOAD, TITLE_QUIT } TitleChoice;

typedef struct {
    bool open;
    bool has_save; /* offer to continue or load; else there is only a new game */
    TitleScene scene;
    uint16_t scene_clock;
    uint8_t release; /* RomRelease */
    uint8_t clock; /* for what moves */
    TitleChoice choice; /* highlighted */
    uint8_t before;
    bool plays; /* its music */
    const char *version; /* shown in the corner, if there is one; stays when the title is opened again */
    bool checks; /* and beside it, the button that looks for a newer one; stays too */
} Title;

void title_open(Title *title, Game *game, const Rom *rom, bool has_save);

/* Says once what he chose, and is closed then; but it stays open behind the list of saves
 * that TITLE_LOAD asks for, and until the program ends with TITLE_QUIT. Sounds are asked for
 * through the game, which otherwise waits. */
TitleChoice title_step(Title *title, Game *game, uint8_t buttons);

/* A finger at this place in the picture, beside it at -1. True if it counts as Start: anywhere,
 * but Quit takes a finger on it. */
bool title_tap(Title *title, const Game *game, int x, int y);

/* Whether he can ask for a newer version now, and whether this finger does. */
bool title_checks(const Title *title, const Game *game);
bool title_tap_version(const Title *title, const Game *game, int x, int y);

/* What goes on beside it in a wide picture. */
void render_title_beside(const Title *title, const Game *game, WidePicture *picture);

void render_title(const Title *title, const Game *game, const Rom *rom, Color out[VIEW_H][VIEW_W]);

/* Only the towers and the moving water, which need no ROM. */
void render_title_scene(unsigned clock, Color out[VIEW_H][VIEW_W]);
