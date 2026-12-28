/* Finding, refusing and remembering the ROM file. Wants the ROM's path and an empty folder. */
#include "platform/romfile.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static Rom rom;
static const char *folder, *error;
static int failures;

static void check(bool ok, const char *what) {
    printf("%s: %s%s%s\n", ok ? "ok" : "FAILED", what, error ? " - " : "", error ? error : "");
    failures += !ok;
}

static char *at(const char *name) {
    char *path = NULL;
    return SDL_asprintf(&path, "%s/%s", folder, name) < 0 ? NULL : path;
}

static void refuses(const char *name, const void *data, size_t size, const char *what) {
    char *path = at(name);
    SDL_SaveFile(path, data, size);
    check(!romfile_choose(&rom, path, &error) && error, what);
    check(!romfile_find(&rom, NULL, &error) && !error, "and is not remembered");
    SDL_RemovePath(path);
    SDL_free(path);
}

/* A zip with one file in it as it is, without its checksum if told so. To be freed. */
static uint8_t *zip_with(const char *name, const uint8_t *data, size_t size, bool sum, size_t *zip_size) {
    const size_t n = strlen(name), list = 30 + n + size;
    uint8_t *zip = SDL_calloc(1, *zip_size = list + 46 + n + 22), *entry = zip + list, *end = entry + 46 + n;
    const Uint32 crc = SDL_Swap32LE(sum ? SDL_crc32(0, data, size) : 1), length = SDL_Swap32LE((Uint32)size), at = SDL_Swap32LE((Uint32)list), entries = SDL_Swap32LE((Uint32)(46 + n));
    memcpy(zip, "PK\3\4", 4);
    zip[26] = (uint8_t)n;
    memcpy(zip + 30, name, n);
    memcpy(zip + 30 + n, data, size);
    memcpy(entry, "PK\1\2", 4);
    memcpy(entry + 16, &crc, 4);
    memcpy(entry + 20, &length, 4);
    memcpy(entry + 24, &length, 4);
    entry[28] = (uint8_t)n;
    memcpy(entry + 46, name, n);
    memcpy(end, "PK\5\6", 4);
    end[8] = end[10] = 1;
    memcpy(end + 12, &entries, 4);
    memcpy(end + 16, &at, 4);
    return zip;
}

static void refuses_zip(const char *name, const uint8_t *data, size_t size, bool sum, const char *what) {
    size_t zip_size;
    uint8_t *zip = zip_with(name, data, size, sum, &zip_size);
    refuses("packed.zip", zip, zip_size, what);
    SDL_free(zip);
}

int main(int argc, char **argv) {
    size_t size = 0;
    uint8_t *image = argc == 3 ? SDL_LoadFile(argv[1], &size) : NULL;
    if (!image) return fprintf(stderr, "usage: romfile_check ROM EMPTY_FOLDER\n"), 1;
    folder = argv[2];
    romfile_at(folder);
    check(!romfile_find(&rom, NULL, &error) && !error, "nothing there the first time");
    check(romfile_find(&rom, argv[1], &error), "a given path is found");
    check(!romfile_find(&rom, NULL, &error) && !error, "and is not remembered");
    check(!romfile_find(&rom, "nowhere.nes", &error) && error, "a given path that is missing");

    refuses("empty.nes", "", 0, "an empty file is refused");
    refuses("text.nes", "hello", 5, "a text is refused");
    refuses("packed.zip", "PK\3\4....", 8, "a zip file cut short is refused");
    refuses_zip("readme.txt", (const uint8_t *)"hello", 5, true, "a zip file without a game is refused");
    refuses_zip("other.nes", image, size - 1, true, "a zip file with another game is refused");
    refuses_zip("game.nes", image, size, false, "a damaged zip file is refused");
    refuses("short.nes", image, size - 1, "a file cut short is refused");
    uint8_t *longer = SDL_calloc(1, size * 3);
    memcpy(longer, image, size);
    refuses("long.nes", longer, size * 3, "a longer file is refused");
    SDL_free(longer);
    image[size / 2] ^= 1;
    refuses("changed.nes", image, size, "a changed ROM is refused");
    refuses_zip("changed.nes", image, size, true, "a changed ROM in a zip file is refused");
    image[size / 2] ^= 1;

    char *path = at("Meine T\xC3\xBCrme.nes"), *moved = at("moved.nes"), *home = at("rom"), *hand = at("rom/any.nes");
    SDL_SaveFile(path, image, size);
    check(romfile_choose(&rom, path, &error), "the right file is taken");
    memset(&rom, 0, sizeof rom);
    check(romfile_find(&rom, NULL, &error) && memcmp(rom.prg, image + 16, ROM_PRG_SIZE) == 0, "and found the next time");
    SDL_RenamePath(path, moved);
    check(!romfile_find(&rom, NULL, &error) && error, "gone");
    check(romfile_choose(&rom, moved, &error) && romfile_find(&rom, NULL, &error), "chosen again in its new place");
    SDL_RemovePath(moved);
    SDL_CreateDirectory(home);
    SDL_SaveFile(hand, image, size);
    check(romfile_find(&rom, NULL, &error), "gone, but there is one in the rom folder");
    SDL_RemovePath(hand);
    SDL_RemovePath(home);

    size_t zip_size;
    uint8_t *zip = zip_with("folder/Game.NES", image, size, true, &zip_size);
    char *packed = at("rom/any.zip"), *chosen = at("chosen.zip");
    memset(&rom, 0, sizeof rom);
    SDL_CreateDirectory(home);
    SDL_SaveFile(packed, zip, zip_size);
    check(romfile_find(&rom, NULL, &error) && memcmp(rom.prg, image + 16, ROM_PRG_SIZE) == 0, "a zip file in the rom folder");
    SDL_RemovePath(packed);
    SDL_RemovePath(home);
    SDL_SaveFile(chosen, zip, zip_size);
    memset(&rom, 0, sizeof rom);
    check(romfile_choose(&rom, chosen, &error) && romfile_find(&rom, NULL, &error) && memcmp(rom.prg, image + 16, ROM_PRG_SIZE) == 0, "a zip file is chosen and remembered");
    SDL_RemovePath(chosen);
    char *memory = at("rom.txt");
    SDL_RemovePath(memory);
    printf("%d failed\n", failures);
    return failures != 0;
}
