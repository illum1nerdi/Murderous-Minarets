/* The camera that looks ahead: it keeps the prince a third of the way in from the edge
 * behind him, and glides across when he turns around. */
#pragma once

struct Game;

/* How many steps until the camera believes a turn. A step of walking counts for WALKING,
 * so sideways it follows after 8 steps of walking or 24 of standing: a tap moves nothing.
 * Up and down takes 20 of walking, for the floors of the towers are that deep, and he
 * goes to and fro on them in a fight. */
enum { WALKING = 3, TURN_ACROSS = 24, TURN_ALONG = 60 };

/* His place on the screen by the way he looks, and the most pixels the camera moves in
 * a step. The NES can draw one new column or row of tiles in a frame, as the original
 * does, so 8 is as far as it could go. */
enum { AHEAD_RIGHT = 77, AHEAD_LEFT = 163, AHEAD_DOWN = 69, AHEAD_UP = 139, GLIDE_MOST = 4 };

typedef struct {
    unsigned char look;  /* 0: not known yet; 1: right or down; 2: left or up */
    unsigned char turn;  /* counts up while he faces the other way */
    unsigned char speed; /* pixels in the last step */
} CameraAxis;

/* Forgets where he looked, in a new room. */
void camera_enter(struct Game *game);

/* Follows him; after he has moved, and before the enemies' places on the screen are worked out. */
void camera_step(struct Game *game);

/* Moves the view by a pixel. What is held by its place on the screen stays put in the room. */
void view_right(struct Game *game);
void view_left(struct Game *game);
void view_down(struct Game *game);
void view_up(struct Game *game);
