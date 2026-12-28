/* Where the game keeps what it writes: the save, and anything else it remembers. */
#pragma once

/* With its last slash; to be freed with SDL_free. NULL if there is no place for it.
 * RecompLauncher names a folder of its own, which it backs up and moves with the game;
 * without it, the player's usual folder. */
char *data_folder(void);
