#include "romfile.h"

#include <SDL3/SDL.h>

#include "folder.h"

static bool try_file(Rom *rom, const char *path, const char **error) {
    size_t size = 0;
    void *data = SDL_LoadFile(path, &size);
    if (!data) {
        *error = "The file could not be opened.";
        return false;
    }
    const bool ok = rom_load(rom, data, size, error);
    SDL_free(data);
    return ok;
}

static bool try_folder(Rom *rom, const char *folder, const char **error) {
    int count = 0;
    bool ok = false;
    char **names = SDL_GlobDirectory(folder, "*.nes", SDL_GLOB_CASEINSENSITIVE, &count);
    for (int i = 0; names && i < count && !ok; i++) {
        char *path = NULL;
        if (SDL_asprintf(&path, "%s/%s", folder, names[i]) < 0) continue;
        ok = try_file(rom, path, error);
        SDL_free(path);
    }
    SDL_free(names);
    return ok;
}

/* The start is a folder with its slash, or empty. */
static bool try_below(Rom *rom, const char *start, const char **error) {
    /* Case matters to most systems but Windows, though not to people. */
    static const char *const names[] = { "rom", "Rom", "ROM" };
    for (size_t i = 0; start && i < SDL_arraysize(names); i++) {
        char *folder = NULL;
        if (SDL_asprintf(&folder, "%s%s", start, names[i]) < 0) continue;
        const bool ok = try_folder(rom, folder, error);
        SDL_free(folder);
        if (ok) return true;
    }
    return false;
}

bool romfile_find(Rom *rom, const char *path, const char **error) {
    *error = "Put your Deadly Towers (USA) .nes file in a folder named \"rom\" beside the program.";
    if (path) return try_file(rom, path, error);
    if (try_below(rom, "", error)) return true;
    const char *base = SDL_GetBasePath();
    if (base) {
        if (try_below(rom, base, error)) return true;
        char *up = NULL;
        const bool ok = SDL_asprintf(&up, "%s../", base) >= 0 && try_below(rom, up, error);
        SDL_free(up);
        if (ok) return true;
    }
    char *own = data_folder();
    const bool ok = try_below(rom, own, error);
    SDL_free(own);
    return ok;
}
