#include "romfile.h"

#include <SDL3/SDL.h>

#include "folder.h"

#define MEMORY "rom.txt"    /* holds the path of the chosen file */
#define COPY "rom/game.nes" /* or this holds the file itself, where a path does not last */

static const char *only;

void romfile_at(const char *folder) { only = folder; }

static bool try_file(Rom *rom, const char *path, const char **error) {
    /* A byte more than the right file has, so that a longer one shows without being read whole. */
    static uint8_t image[16 + ROM_PRG_SIZE + 1];
    SDL_IOStream *file = SDL_IOFromFile(path, "rb");
    if (!file) {
        *error = "The file could not be opened.";
        return false;
    }
    size_t size = 0;
    for (size_t got; size < sizeof image && (got = SDL_ReadIO(file, image + size, sizeof image - size)) > 0;) size += got;
    const bool broken = SDL_GetIOStatus(file) == SDL_IO_STATUS_ERROR;
    SDL_CloseIO(file);
    if (broken) {
        *error = "The file could not be read.";
        return false;
    }
    if (size >= 4 && SDL_memcmp(image, "PK\3\4", 4) == 0) {
        *error = "This is a zip file. Unpack it, then choose the .nes file that was inside.";
        return false;
    }
    return rom_load(rom, image, size, error);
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
    static const char *const names[] = { "rom", "Rom", "ROM", "roms" };
    for (size_t i = 0; start && i < SDL_arraysize(names); i++) {
        char *folder = NULL;
        if (SDL_asprintf(&folder, "%s%s", start, names[i]) < 0) continue;
        const bool ok = try_folder(rom, folder, error);
        SDL_free(folder);
        if (ok) return true;
    }
    return false;
}

/* A place in the player's own folder. To be freed; NULL if there is none. */
static char *own_place(const char *name) {
    char *path = NULL;
    if (only) return SDL_asprintf(&path, "%s/%s", only, name) < 0 ? NULL : path;
    char *folder = data_folder();
    if (folder && SDL_asprintf(&path, "%s%s", folder, name) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

char *romfile_folder(void) { return own_place("rom"); }

static bool try_remembered(Rom *rom, const char **error) {
    char *memory = own_place(MEMORY);
    char *path = memory ? SDL_LoadFile(memory, NULL) : NULL;
    SDL_free(memory);
    bool ok = false;
    if (path && *path) {
        ok = try_file(rom, path, error);
        if (!ok && !SDL_GetPathInfo(path, NULL)) *error = "The ROM file you chose before is no longer there.";
    }
    SDL_free(path);
    return ok;
}

bool romfile_find(Rom *rom, const char *path, const char **error) {
    *error = NULL;
    if (path) return try_file(rom, path, error);
    if (try_remembered(rom, error)) return true;
    char *own = own_place("");
    bool ok = try_below(rom, own, error);
    SDL_free(own);
    if (ok || only) return ok;
    if (try_below(rom, "", error)) return true;
    const char *base = SDL_GetBasePath();
    if (!base) return false;
    if (try_below(rom, base, error)) return true;
    char *up = NULL;
    ok = SDL_asprintf(&up, "%s../", base) >= 0 && try_below(rom, up, error);
    SDL_free(up);
    return ok;
}

/* Written beside the old one first, which it then replaces. */
static bool store(const char *name, const void *data, size_t size) {
    char *path = own_place(name), *fresh = NULL;
    const bool ok = path && SDL_asprintf(&fresh, "%s.new", path) >= 0 && SDL_SaveFile(fresh, data, size) && SDL_RenamePath(fresh, path);
    SDL_free(fresh);
    SDL_free(path);
    return ok;
}

/* Android's addresses stop working when the game ends, so there the file itself is kept. */
static bool store_copy(const Rom *rom) {
    static uint8_t image[16 + ROM_PRG_SIZE] = { 'N', 'E', 'S', 0x1A, ROM_PRG_SIZE / 0x4000, 0, 0x20, 0x20 };
    SDL_memcpy(image + 16, rom->prg, ROM_PRG_SIZE);
    char *folder = romfile_folder();
    const bool ok = folder && SDL_CreateDirectory(folder) && store(COPY, image, sizeof image);
    SDL_free(folder);
    return ok;
}

bool romfile_choose(Rom *rom, const char *path, const char **error) {
    *error = NULL;
    if (!try_file(rom, path, error)) return false;
    const bool kept = SDL_strncmp(path, "content:", 8) == 0 ? store_copy(rom) : store(MEMORY, path, SDL_strlen(path));
    if (!kept) SDL_Log("The ROM file could not be remembered: %s", SDL_GetError());
    return true;
}
