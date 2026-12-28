/* Unpacks everything in the zip files it is given; tests/compare_zip.py checks the results. */
#include "platform/zip.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    enum { MOST = 1 << 24 };
    static const char *const words[] = { "ok", "locked", "unknown", "damaged" };
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        if (!f) return fprintf(stderr, "%s could not be opened\n", argv[i]), 1;
        fseek(f, 0, SEEK_END);
        const size_t size = (size_t)ftell(f);
        rewind(f);
        uint8_t *data = malloc(size ? size : 1); /* no longer than it is, so that reading past it shows */
        const bool read = fread(data, 1, size, f) == size;
        fclose(f);
        if (!read) return 1;
        Zip zip;
        ZipFile file;
        printf("%s\n", zip_open(&zip, data, size) ? "zip" : "no zip");
        for (bool more = zip_open(&zip, data, size); more && zip_next(&zip, &file);) {
            uint8_t *out = file.size <= MOST ? malloc(file.size ? file.size : 1) : NULL;
            const ZipResult result = out ? zip_unpack(&zip, &file, out) : ZIP_DAMAGED;
            printf(" %.*s %u %s\n", (int)file.name_length, file.name, (unsigned)file.size, words[result]);
            free(out);
        }
        free(data);
    }
    return 0;
}
