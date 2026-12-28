/* Looks on GitHub for a newer release, gets it, and puts it in this one's place. The slow parts
 * run in a thread of their own: ask update_now() from time to time. Without internet, or
 * with an answer that makes no sense, there is simply nothing new.
 *
 * What was downloaded must have the checksum GitHub names and must be able to run before
 * anything of the old version is touched. docs/development.md, "Updates", tells more. */
#pragma once
#include <SDL3/SDL.h>

typedef enum {
    UPDATE_NOTHING,   /* nothing new, or not looked yet */
    UPDATE_FOUND,
    UPDATE_LOADING,
    UPDATE_READY,     /* downloaded and tried: update_install */
    UPDATE_CONFIRM,   /* Android asks the player */
    UPDATE_INSTALLED, /* leave, and call update_restart at the very end */
    UPDATE_FAILED     /* update_problem says why */
} UpdateState;

/* Whether this copy may replace itself: not one that RecompLauncher keeps up to date, that
 * lies in a build folder, or that has no version number. */
bool update_possible(void);

/* Tidies up after an update, and looks for a new one if asked to. */
void update_begin(bool look);

UpdateState update_now(void);
const char *update_version(void); /* the new one's, once it is found */
const char *update_problem(void);
int update_percent(void);

void update_load(void);    /* he wants it */
void update_cancel(void);  /* he doesn't, or not any longer; or he has read the problem */
void update_install(void); /* takes a moment */

/* Before the program ends. Ends a download that still runs. */
void update_end(void);

/* Starts the new version with the same arguments, if one was installed. On Linux it takes this
 * program's place, so this doesn't return. */
void update_restart(int argc, char **argv);
