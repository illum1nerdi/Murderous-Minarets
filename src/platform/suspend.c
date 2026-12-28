#include "suspend.h"

#include <SDL3/SDL.h>

#include "folder.h"

/* To be freed. */
static char *file_path(void) {
    char *path = NULL, *folder = data_folder();
    if (folder && SDL_asprintf(&path, "%ssuspended.sav", folder) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

void suspend_store(const Game *game, bool playing) {
    char *path = file_path();
    if (!path) return;
    uint8_t data[SAVE_SIZE];
    const bool keep = playing && save_check(game) == SAVE_READY;
    if (keep) save_store(game, data);
    if (!keep) SDL_RemovePath(path);
    else if (!SDL_SaveFile(path, data, sizeof data)) SDL_Log("The game could not be kept: %s", SDL_GetError());
    SDL_free(path);
}

bool suspend_load(Game *game, const Rom *rom) {
    size_t size = 0;
    char *path = file_path();
    uint8_t *data = path ? SDL_LoadFile(path, &size) : NULL;
    const bool loaded = data && save_load(game, rom, data, size);
    /* The save may be of another game, so the map asks before it replaces that one. */
    if (loaded) game->own_save = false;
    SDL_free(data);
    SDL_free(path);
    return loaded;
}
