#include "savefile.h"

#include <SDL3/SDL.h>

#include "folder.h"

static const char *chosen;

void savefile_at(const char *path) { chosen = path; }

/* To be freed. NULL if there is no place for it. The first slot has the name from when there
 * was only one save. */
static char *file_path(int slot, const char *ending) {
    static const char *const number[SAVE_SLOTS] = { "", "2", "3" };
    char *path = NULL;
    if (chosen) {
        if (SDL_asprintf(&path, "%s%s%s", chosen, number[slot], ending) < 0) path = NULL;
        return path;
    }
    char *folder = data_folder();
    if (folder && SDL_asprintf(&path, "%sgame%s.sav%s", folder, number[slot], ending) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

static uint8_t *read_save(int slot, size_t *size) {
    char *path = file_path(slot, "");
    uint8_t *data = path ? SDL_LoadFile(path, size) : NULL;
    /* A file that is there but can't be read must not pass for an empty slot. */
    if (!data && path && SDL_GetPathInfo(path, NULL)) {
        data = SDL_calloc(1, 1);
        *size = 0;
    }
    SDL_free(path);
    return data;
}

void savefile_slots(SaveSlot slot[SAVE_SLOTS]) {
    for (int i = 0; i < SAVE_SLOTS; i++) {
        size_t size = 0;
        uint8_t *data = read_save(i, &size);
        slot[i] = save_describe(data, size);
        SDL_free(data);
    }
}

bool savefile_exists(void) {
    SaveSlot slot[SAVE_SLOTS];
    savefile_slots(slot);
    return save_latest(slot) >= 0;
}

bool savefile_load(Game *game, const Rom *rom, int slot) {
    size_t size = 0;
    uint8_t *data = read_save(slot, &size);
    const bool loaded = data && save_load(game, rom, data, size);
    if (loaded) game->own_slot = (uint8_t)(slot + 1);
    SDL_free(data);
    return loaded;
}

bool savefile_load_latest(Game *game, const Rom *rom) {
    SaveSlot slot[SAVE_SLOTS];
    savefile_slots(slot);
    const int latest = save_latest(slot);
    return latest >= 0 && savefile_load(game, rom, latest);
}

/* Written beside the old one first, which it then replaces, so that a crash can't spoil both. */
bool savefile_store(Game *game, int slot) {
    uint8_t data[SAVE_SIZE];
    SaveSlot slots[SAVE_SLOTS];
    const uint8_t own = game->own_slot;
    savefile_slots(slots);
    game->own_slot = (uint8_t)(slot + 1);
    save_store(game, save_next_order(slots), data);
    char *path = file_path(slot, ""), *fresh = file_path(slot, ".new");
    const bool stored = path && fresh && SDL_SaveFile(fresh, data, sizeof data) && SDL_RenamePath(fresh, path);
    if (!stored) {
        SDL_Log("The game could not be saved: %s", SDL_GetError());
        game->own_slot = own;
    }
    SDL_free(path);
    SDL_free(fresh);
    return stored;
}

void savefile_remove_all(void) {
    for (int i = 0; chosen && i < SAVE_SLOTS; i++) {
        char *path = file_path(i, "");
        if (path) SDL_RemovePath(path);
        SDL_free(path);
    }
}
