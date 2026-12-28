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

void suspend_store(const Game *game) {
    char *path = save_check(game) == SAVE_READY ? file_path() : NULL;
    if (!path) return;
    uint8_t data[SAVE_SIZE];
    save_store(game, 0, data);
    if (!replace_file(path, data, sizeof data)) SDL_Log("The game could not be kept: %s", SDL_GetError());
    SDL_free(path);
}

void suspend_forget(void) {
    char *path = file_path();
    if (path) SDL_RemovePath(path);
    SDL_free(path);
}

bool suspend_load(Game *game, const Rom *rom) {
    size_t size = 0;
    char *path = file_path();
    uint8_t *data = path ? SDL_LoadFile(path, &size) : NULL;
    const bool loaded = data && save_load(game, rom, data, size);
    SDL_free(data);
    SDL_free(path);
    return loaded;
}
