/* Game rules, one call per 1/60 s step. Integer arithmetic only, and no
 * platform calls, so the same rules can later go back to the NES. */
#pragma once
#include "bosses.h"
#include "camera.h"
#include "changes.h"
#include "coins.h"
#include "enemies.h"
#include "inventory.h"
#include "room.h"
#include "sound.h"
#include "map.h"

/* Button bits, in the original's order. */
enum {
    BTN_A = 0x01, BTN_B = 0x02, BTN_SELECT = 0x04, BTN_START = 0x08,
    BTN_UP = 0x10, BTN_DOWN = 0x20, BTN_LEFT = 0x40, BTN_RIGHT = 0x80
};

typedef enum {
    FACE_NONE, FACE_RIGHT, FACE_LEFT, FACE_UP, FACE_DOWN,
    FACE_UP_RIGHT, FACE_UP_LEFT, FACE_DOWN_RIGHT, FACE_DOWN_LEFT, FACE_DOORWAY
} Facing;

typedef struct {
    uint8_t mode, room, spawn, screen, fixed_screen;
    uint8_t dungeon, cell, x, y; /* in place of spawn where given: when the room is a dungeon's, or out of a shop in the castle; x or y 0: unchanged */
    bool face_out;               /* back from a dungeon's shop */
} Warp;

/* Leaving a room: walk through the doorway or fade out, then arrive. Or plunge off
 * a deadly edge: it hurts him and he is back on safe ground, or he dies and is back in
 * the first room. */
typedef enum { LEAVE_NO, LEAVE_START, LEAVE_WALK_UP, LEAVE_WALK_DOWN, LEAVE_FADE, LEAVE_ARRIVE, LEAVE_DEAD, LEAVE_PLUNGE } Leaving;

/* The status bar covers the picture from this line down. */
enum { STATUS_TOP = 208 };

enum { SHIELD_CURSED = 4, SHIELD_RINGS = 8 };

enum { FADE_STEPS = 5 };

/* The mace circles him this far above where he stands. */
enum { MACE_HEIGHT = 8 };

/* A hit throws him back for so many steps, in the original and here, where that is half as
 * far; and here nothing hurts him for a second and a half from the hit. */
enum { HURT_LENGTH = 0x20, HURT_LENGTH_HALF = 0x11, HIT_SAFE = 90 };

/* What a fall off a deadly edge costs him, whatever he wears; and how many pixels from
 * one the ground is safe to come back to, a multiple of 8. */
enum { FALL_HARM = 15, FALL_CLEAR = 8 };

typedef struct {
    bool active;
    int16_t x; /* from sight_left on, so it may be negative */
    uint8_t y;
    uint8_t dir; /* Facing - 1 */
    uint8_t age;
} Sword;

typedef struct Game {
    Room room;
    uint8_t clock;
    /* The NES's view, 256 dots wide, which the rules go by. It starts on this screen, offset by scroll: pixels to the right in
     * a wide room, pixels down (toward the screen below) in a tall one. */
    uint8_t screen, scroll;
    uint16_t extra; /* how many dots wider than the NES's the picture may be; see sight_left */
    uint8_t scroll_lag; /* turning the original's camera around costs one step */
    CameraAxis camera_h, camera_v; /* and what the one that looks ahead remembers */

    uint8_t x, y; /* the prince's lower half, relative to the view */
    uint8_t dir;  /* Facing this step */
    uint8_t shown_dir;
    uint8_t frame_top, frame_bottom; /* sprite numbers */
    bool frame_between; /* halfway to his next step: the new graphics have a picture for it */
    uint8_t last_h, last_v; /* last horizontal / vertical move: 0, 1 or 2 */
    uint8_t diagonal_step, slow_step, sword_diagonal_step, second_diagonal_step;
    bool slowed;
    uint8_t pit_contacts;
    struct { uint8_t x, y, screen, scroll; } footing; /* where he last stood clear of a deadly edge, and the view then */
    uint8_t brink; /* his y as he went over one */

    Sword sword, second; /* second: only with a Double or a Parallel Shot */
    Sword mace; /* circles him beside them; with the switch mace off it is the first sword instead, see mace_is_sword */
    uint8_t sword_button, second_button;

    uint16_t hp, hp_max;
    uint16_t coins;          /* the game calls them Ludder */
    Inventory inv;
    uint8_t shield; /* the one he holds up: 1 to 3, SHIELD_CURSED or 0; see shield.h */
    uint8_t shield_pace, shield_rings; /* rings: counts down after it stops a shot */
    uint8_t bells_taken, bells_burned; /* bit 0 is Tower 1's, as in world_bells */
    uint8_t bells_again, again_burned; /* how many more he took from towers whose bell he had; see bells.c */
    /* Set before game_start to play exactly as the original does. Only the tests set it,
     * and only change_on reads it: rules ask that about the one change they are. */
    bool original;
    ChangeBits undone; /* each Change that is switched back to the original's way */
    bool new_art; /* the new graphics (art.h) instead of the original's; no rule may read it */
    bool sixteen; /* with those, 16-bit colors (rich_art.h) instead of the NES's; nor this */
    uint8_t hurt; /* counts up after a hit: he is pushed back and can't be hit again */
    uint8_t hit_safe; /* counts down after a hit: he can move, and still nothing hurts him */
    uint8_t buttons, hurt_buttons;

    Enemy enemy[ENEMY_MAX];
    uint8_t asleep; /* counts down from when he comes into a dungeon room: its monsters sleep, then wake, and at 0 may throw things. See enemies_asleep */
    Shot shot;
    Coin coin[SHOWER_MOST];
    uint8_t chest_smoke; /* counts up while a broken chest goes up in smoke */
    Boss boss;
    uint8_t bell_scene, bell_clock; /* see bells.h */
    uint8_t ending;                /* see ending.h */
    uint16_t ending_clock;
    uint8_t flash, flash_color;     /* this color of each background palette is another for now; 0: none */
    uint8_t jingle, music, effect; /* the SoundIds to start, until whoever plays them clears them */
    uint8_t coins_heard; /* as many coins to be heard besides, cleared the same way */
    uint8_t roll;  /* this step's random number */
    uint32_t seed;
    uint64_t hearts_taken; /* one bit for each room, for its heart or its treasure */
    uint16_t maze_treasures_taken; /* and for each dungeon */
    Leaving leaving;
    uint8_t leave_clock, fade; /* fade: 0 (full color) to FADE_STEPS (black) */
    bool through_doorway, on_ring, arriving;
    Warp warp;
    Warp entered; /* how he came into this room */
    uint8_t own_slot; /* the save slot this game was last saved in or loaded from, from 1; 0: none yet. See save.h */
    uint32_t played;  /* steps since the game began, without the time in menus */

    uint8_t found, found_item, found_clock; /* the DungeonFind (or FOUND_HEART, FOUND_TREASURE) or ItemId he is holding up, and for how many more steps */
    bool hands_full; /* he stands on a treasure and can't take it */

    Map map;
} Game;

/* Begins a new game in the castle hall. */
void game_start(Game *game, const Rom *rom);

/* Puts the prince at an arrival point, keeping his health and equipment. */
void game_enter(Game *game, const Rom *rom, Warp warp);

/* Takes him elsewhere: the picture fades, and game_step does the rest. */
void game_leave(Game *game, Warp warp);

void game_step(Game *game, const Rom *rom, uint8_t buttons);

/* The same with the random number given, to replay a recorded run. */
void game_step_with(Game *game, const Rom *rom, uint8_t buttons, uint8_t roll);

/* No sword is thrown and no shield raised at a merchant's. */
bool game_in_shop(const Game *game);

/* In the original the Magic Mace takes the place of the first sword, and he throws none. */
bool mace_is_sword(const Game *game);

/* How long a hit throws him back. */
int hurt_length(const Game *game);

/* He blinks while he is safe after a hit, once he is on his feet again: true when he is
 * not to be drawn. */
bool game_blinks(const Game *game);

/* The music of where he is. */
void game_music(Game *game, const Rom *rom);

/* As many coins as he can hold. */
uint16_t coins_most(const Game *game);

/* The background cell at a view position. */
typedef struct { int row, col; } Cell;
Cell game_cell(const Game *game, int x, int y);

/* The screen of the room that the prince's feet are on. */
int game_screen_under(const Game *game);

/* The tile under one of the prince's four corners. */
int game_tile_under(const Game *game, int corner);
