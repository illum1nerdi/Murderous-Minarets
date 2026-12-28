#include "folder.h"

#include <SDL3/SDL.h>

#define FOLDER "Murderous Minarets"

char *data_folder(void) {
    const char *given = SDL_getenv("RECOMPLAUNCHER_DATA");
    if (!given || !*given) return SDL_GetPrefPath(NULL, FOLDER);
    char *folder = NULL;
    if (!SDL_CreateDirectory(given) || SDL_asprintf(&folder, "%s/", given) < 0) return NULL;
    return folder;
}
