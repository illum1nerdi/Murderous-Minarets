/* The creatures of a room: where they start, how they move, and how they die. */
#pragma once
#include "rom.h"

struct Game;

enum { ENEMY_MAX = 20 };

/* Some slots are not enemies. The hidden heart in most rooms raises the prince's most
 * health for good, and can be taken once; a treasure (treasures.h) takes its slot in some,
 * and a beaten boss's bell (bells.h) in others. The shot is whatever an enemy last threw. */
enum { KIND_HEART = 0xFF, KIND_SHOT = 0xFE, KIND_TREASURE = 0xFD, KIND_BELL = 0xFC, KIND_NONE = 0x19, HEART_SLOT = 18, SHOT_SLOT = 19 };

/* Whether a room's bit in Game.hearts_taken is for a heart: a hidden one, or a tower boss's. */
static inline bool is_heart_room(int room) { return (room >= 0x01 && room <= 0x15) || (room >= 0x27 && room <= 0x2F); }

/* The hearts hidden in the castle and the towers lie elsewhere: one in each dungeon's last cell, and three in the
 * castle, on its second, fifth and eighth floors. */
enum { LATE_HEART_ROOM = 0x2E };

/* The room whose bit in Game.hearts_taken is for the heart of the place he is in. Each that was moved keeps the bit
 * of its old room, so that one he took there, as an older save may say, is not in its new place again. */
int heart_bit(const struct Game *game);

/* Whether the heart in this room is a dungeon's, which is bigger and worth twice as much. */
bool heart_is_big(const struct Game *game);

/* As much as his most health can be. */
uint16_t health_limit(const struct Game *game);

/* A save from before the dungeons' hearts were worth 20: he gets the rest for those he has taken. */
void hearts_make_up(struct Game *game);

/* Whether he has been in this dungeon's last cell and has its heart. Without hearts there, the cell is enough. */
bool dungeon_done(const struct Game *game, int dungeon);

/* Lays the heart in a dungeon's last cell or on the castle's eighth floor, if he is there and it was not taken. */
void enemies_place_heart(struct Game *game, const Rom *rom);

/* What a slain enemy leaves behind. */
enum { DROP_NONE = 0, DROP_HEART = 3, DROP_TWO_HEARTS = 6, DROP_THREE_HEARTS = 9 /* other values are coins */ };

/* How many steps a drop lies there, and how many of them it blinks at the end. */
enum { DROP_STEPS = 600, DROP_BLINK = 120 };

/* How many hearts that is: 0 for a coin. */
static inline int drop_hearts(int drop) {
    return drop == DROP_HEART ? 1 : drop == DROP_TWO_HEARTS ? 2 : drop == DROP_THREE_HEARTS ? 3 : 0;
}

typedef struct {
    uint8_t type;
    bool built; /* its behavior exists; otherwise it stays out of the game */

    uint8_t screen, x;       /* place in the room; */
    uint8_t above, y;        /* above counts 256 pixels upward, in tall rooms and dungeons */
    int8_t twin;             /* the other half of a creature made of two, or -1 */
    int8_t body;             /* the first slot of a creature of four parts, or -1 */
    int16_t view_x;          /* place on the screen, as of the last step; left of the NES's it is negative */
    uint8_t view_y;
    bool hidden, bumped;     /* off the screen; stopped by a wall this step */

    uint8_t frame;           /* sprite number */
    uint8_t stun;            /* counts up after a hit; it blinks and holds still */
    uint8_t timer, heading;  /* each kind uses these its own way */
    uint8_t stage;           /* so does the worm this, */
    int8_t swing_x, swing_y; /* and these for its head */
    uint8_t height;          /* how far a ball has bounced off the floor; see depth.h */
    uint8_t hp, damage;
    uint8_t worn;            /* sixths that blows have taken off the last of hp */
    bool slain, gone;        /* gone follows slain once the remains are over */
    uint8_t drop;
    uint16_t remains;        /* counts the steps since it was slain */
} Enemy;

/* A shot flies straight, or is lobbed up and falls. */
typedef struct {
    bool straight;
    uint8_t lobbed; /* counts up from 1 while in the air */
    uint8_t way, speed, diagonal_step;
    uint16_t flown; /* straight on, in dots */
} Shot;

void enemies_enter(struct Game *game, const Rom *rom);

/* The room is empty until he comes back. */
void enemies_clear(struct Game *game);

/* The parts of a step, in the original's order. Touching goes first, then sword
 * hits, moves, and after the prince has moved, the places on the screen. */
void enemies_touch(struct Game *game);
void enemies_struck(struct Game *game, const Rom *rom);

/* Whether the monsters of a dungeon room still sleep, having just been come in on. They keep still and can't hurt him. */
bool enemies_asleep(const struct Game *game);

/* What it left is about to vanish, and not to be drawn at this moment. */
bool drop_blinks(const struct Game *game, const Enemy *enemy);

/* Whether the Blue Crystal would strike anyone now. */
bool enemies_in_crystals_reach(const struct Game *game);

/* Finds where in the view something is that stands in the room, or that it is hidden. */
void enemies_place(const struct Game *game, Enemy *enemy);

void enemies_move(struct Game *game, const Rom *rom);
void enemies_settle(struct Game *game, const Rom *rom);
