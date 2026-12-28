#include "savefile.h"

#include <SDL3/SDL.h>

#define FOLDER "Murderous Minarets"
#define NAME "game.sav"

static const char *chosen;

void savefile_at(const char *path) { chosen = path; }

/* To be freed. NULL if there is no place for it. */
static char *file_path(const char *ending) {
    char *path = NULL;
    if (chosen) {
        if (SDL_asprintf(&path, "%s%s", chosen, ending) < 0) path = NULL;
        return path;
    }
    char *folder = SDL_GetPrefPath(NULL, FOLDER);
    if (folder && SDL_asprintf(&path, "%s" NAME "%s", folder, ending) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

static uint8_t *read_save(size_t *size) {
    char *path = file_path("");
    uint8_t *data = path ? SDL_LoadFile(path, size) : NULL;
    SDL_free(path);
    return data;
}

bool savefile_exists(void) {
    size_t size = 0;
    uint8_t *data = read_save(&size);
    const bool good = data && save_good(data, size);
    SDL_free(data);
    return good;
}

bool savefile_load(Game *game, const Rom *rom) {
    size_t size = 0;
    uint8_t *data = read_save(&size);
    const bool loaded = data && save_load(game, rom, data, size);
    SDL_free(data);
    return loaded;
}

/* Written beside the old one first, which it then replaces, so that a crash can't spoil both. */
bool savefile_store(Game *game) {
    uint8_t data[SAVE_SIZE];
    save_store(game, data);
    char *path = file_path(""), *fresh = file_path(".new");
    const bool stored = path && fresh && SDL_SaveFile(fresh, data, sizeof data) && SDL_RenamePath(fresh, path);
    if (!stored) SDL_Log("The game could not be saved: %s", SDL_GetError());
    if (stored) game->own_save = true;
    SDL_free(path);
    SDL_free(fresh);
    return stored;
}
