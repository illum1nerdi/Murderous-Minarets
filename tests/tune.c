/* Plays pieces without a sound card.
 *   tune ROM STEPS PIECE [EFFECT AT]            prints what each step writes to the sound chip
 *   tune ROM STEPS PIECE [EFFECT AT] --wav OUT  writes the sound itself, 48 kHz mono floats
 * With --new as the last word it plays the new arrangement, with the level of the sample channel in
 * place from the start; the samples are printed as P and their speed, place and size.
 * On its input it takes what the piece before left in each voice: whether it was in a phrase,
 * where to go on after it, and by how much the notes were moved. */
#include "platform/chip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    static uint8_t image[ROM_PRG_SIZE + 16 + 1];
    static Rom rom;
    static Sound sound;
    static Apu apu;
    const char *error = "no file";
    const bool arranged = !strcmp(argv[argc - 1], "--new");
    argc -= arranged;
    FILE *f = argc > 3 ? fopen(argv[1], "rb") : NULL;
    if (!f || !rom_load(&rom, image, fread(image, 1, sizeof image, f), &error)) return fprintf(stderr, "%s\n", error), 1;
    fclose(f);
    const int steps = atoi(argv[2]), piece = (int)strtol(argv[3], NULL, 16);
    const int effect = argc > 5 && argv[4][0] != '-' ? (int)strtol(argv[4], NULL, 16) : 0, at = effect ? atoi(argv[5]) : 0;
    FILE *wave = !strcmp(argv[argc - 2], "--wav") ? fopen(argv[argc - 1], "wb") : NULL;
    sound_init(&sound);
    apu_init(&apu);
    for (int i = 0; i < VOICES; i++) {
        unsigned in_phrase, back, transpose;
        if (wave || scanf("%x %x %x", &in_phrase, &back, &transpose) != 3) break;
        sound.music.voice[i].in_phrase = in_phrase != 0;
        sound.music.voice[i].back = (uint16_t)back;
        sound.music.voice[i].transpose = (uint8_t)transpose;
    }
    if (arranged) sound.arranged = sound.clean = true, sound.level = apu.level = SCORE_LEVEL;
    sound_music(&sound, &rom, piece);
    for (int n = 0; n < steps; n++) {
        if (effect && n == at) sound_effect(&sound, &rom, effect);
        sound_step(&sound, &rom);
        if (wave) {
            float out[APU_STEP_SAMPLES];
            chip_write(&apu, &sound);
            apu_run(&apu, out);
            fwrite(out, sizeof out, 1, wave);
            continue;
        }
        printf("%d", n);
        for (int i = 0; i < SOUND_REGISTERS; i++)
            if (sound.written >> i & 1) printf(" %X=%02X", (unsigned)i, sound.reg[i]);
        if (sound.sample.data) printf(" P%d,%d,%d", sound.sample.rate, (int)(sound.sample.data - sample_data), sound.sample.size);
        printf(" %d %d\n", sound.music.playing, sound.effect.playing);
    }
    if (wave) fclose(wave);
    return 0;
}
