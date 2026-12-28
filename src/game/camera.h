/* The camera that looks ahead: it keeps the prince a third of the way in from the edge
 * behind him, and glides across when he turns around. */
#pragma once

struct Game;

/* How many steps until the camera believes a turn. A step of walking counts for WALKING,
 * so sideways it follows after 8 steps of walking or 24 of standing: a tap moves nothing.
 * Up and down takes 20 of walking, for the floors of the towers are that deep, and he
 * goes to and fro on them in a fight. */
enum { WALKING = 3, TURN_ACROSS = 24, TURN_ALONG = 60 };

/* His place on the NES's screen by the way he looks. A wider one shows more on both sides,
 * so there he goes nearer to the edge of the NES's, but no nearer than NEAREST. */
enum { AHEAD_RIGHT = 77, AHEAD_LEFT = 163, AHEAD_DOWN = 69, AHEAD_UP = 139, NEAREST = 56 };

/* How fast it glides over, in PARTS of a pixel a step, besides keeping up with his walk;
 * and the most pixels it moves in a step in all. The NES can draw one new column or row of
 * tiles in a frame, as the original does, so 8 is as far as that could go. */
enum { PARTS = 16, GLIDE_SPEED = 24, MOVE_MOST = 4 };

typedef struct {
    unsigned char look;  /* 0: not known yet; 1: right or down; 2: left or up */
    unsigned char turn;  /* counts up while he faces the other way */
    unsigned char speed; /* of the glide, in PARTS */
    unsigned char part;  /* PARTS left over from the last step */
    unsigned char at;    /* his place on the screen after it */
} CameraAxis;

/* What a wide picture shows of a wide room, counted like Game.x: from sight_left up to
 * sight_right, 0 to 256 on the NES. It never shows what is beyond the room's ends, so there
 * all that is extra may be on one side. Other rooms are as wide as an NES's picture. */
int sight_extra(const struct Game *game);
int sight_left(const struct Game *game);
int sight_right(const struct Game *game);

/* Forgets where he looked, in a new room. */
void camera_enter(struct Game *game);

/* Follows him; after he has moved, and before the enemies' places on the screen are worked out. */
void camera_step(struct Game *game);

/* Moves the view by a pixel. What is held by its place on the screen stays put in the room. */
void view_right(struct Game *game);
void view_left(struct Game *game);
void view_down(struct Game *game);
void view_up(struct Game *game);
