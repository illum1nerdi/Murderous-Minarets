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
    refuses("packed.zip", "PK\3\4....", 8, "a zip file is refused");
    refuses("short.nes", image, size - 1, "a file cut short is refused");
    uint8_t *longer = SDL_calloc(1, size * 3);
    memcpy(longer, image, size);
    refuses("long.nes", longer, size * 3, "a longer file is refused");
    SDL_free(longer);
    image[size / 2] ^= 1;
    refuses("changed.nes", image, size, "a changed ROM is refused");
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
    char *memory = at("rom.txt");
    SDL_RemovePath(memory);
    printf("%d failed\n", failures);
    return failures != 0;
}
