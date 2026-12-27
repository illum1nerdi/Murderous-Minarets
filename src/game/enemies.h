/* The creatures of a room: where they start, how they move, and how they die. */
#pragma once
#include "rom.h"

struct Game;

enum { ENEMY_MAX = 20 };

/* Not an enemy: the hidden heart in most castle rooms, which raises the prince's
 * most health for good. Each can be taken once. */
enum { KIND_HEART = 0xFF, HEART_SLOT = 18 };

/* In the dungeons: the upper half of a tall enemy or a piece of the worm, and the
 * one shot that can be in the air. */
enum { KIND_PART = 0x19, KIND_SHOT = 0xFE, SHOT_SLOT = 19 };

/* What a slain enemy leaves behind. */
enum { DROP_NONE = 0, DROP_HEART = 3 /* other values are coins */ };

typedef struct {
    uint8_t type;
    bool built; /* its behavior exists; otherwise it stays out of the game */

    uint8_t screen, x, y;    /* place in the room */
    uint8_t above;           /* screens above this one, in a dungeon */
    uint8_t view_x, view_y;  /* place on the screen, as of the last step */
    bool hidden, bumped;     /* off the screen; stopped by a wall this step */

    uint8_t frame;           /* sprite number */
    uint8_t stun;            /* counts up after a hit; it blinks and holds still */
    uint8_t timer, heading;  /* each kind uses these its own way */
    uint8_t stage;           /* so does the worm this, and a shot for its speed */
    int8_t swing_x, swing_y; /* the worm's head */
    uint8_t hp, damage;
    bool slain, gone;        /* gone follows slain once the remains are over */
    uint8_t remains, drop;
} Enemy;

void enemies_enter(struct Game *game, const Rom *rom);

/* The room is empty until he comes back. */
void enemies_clear(struct Game *game);

/* The parts of a step, in the original's order. Touching goes first, then sword
 * hits, moves, and after the prince has moved, the places on the screen. */
void enemies_touch(struct Game *game);
void enemies_struck(struct Game *game, const Rom *rom);
void enemies_move(struct Game *game, const Rom *rom);
void enemies_settle(struct Game *game, const Rom *rom);
