/* After the last boss: the tower burns down, and the prince comes home. */
#pragma once
#include "render.h"

typedef enum {
    ENDING_NONE,
    ENDING_FLASH,
    ENDING_FIRE, /* rains down */
    ENDING_FADE,
    ENDING_STORY,  /* scrolls by */
    ENDING_THRONE, /* the king waits, */
    ENDING_WALK,   /* the prince comes up to him, */
    ENDING_TALK,
    ENDING_CREDITS, /* scroll behind the two */
    ENDING_DONE    /* and a button starts a new game */
} EndingScene;

/* Starts it once the last boss is beaten, and says whether it did. */
bool ending_watch(Game *game);

/* Whether it is on, which this then carries on. */
bool ending_hold(Game *game, const Rom *rom, uint8_t buttons);

/* From the story on only the ending is in the picture. */
static inline bool ending_fills_view(const Game *game) { return game->ending >= ENDING_STORY; }
