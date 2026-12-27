/* Checks how the music follows the prince: it plays on into like rooms, jingles are
 * played to their end, shops are silent, and every piece keeps within the speakers' bounds.
 *
 * usage: sound_check ROM */
#include "game/game.h"
#include "game/world.h"
#include "platform/apu.h"

#include <math.h>
#include <stdio.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Sound s;
static int problems;

static void check(bool ok, const char *what) {
    if (ok) return;
    printf("FAIL %s (music %02X)\n", what, s.music.id);
    problems++;
}

static int run(int steps) {
    int notes = 0;
    for (int i = 0; i < steps; i++) {
        sound_step(&s, &rom);
        notes += s.written != 0;
    }
    return notes;
}

static void check_flow(void) {
    sound_init(&s);
    s.flows = s.clean = true;
    sound_music(&s, &rom, SOUND_START);
    sound_music(&s, &rom, 0x11);
    run(20);
    check(s.music.id == SOUND_START, "the first jingle is played");
    run(200);
    check(s.music.id == 0x11 && s.music.playing, "then the room's music");
    const uint16_t at = s.music.voice[0].at;
    sound_music(&s, &rom, 0x11);
    check(s.music.voice[0].at == at && !s.music.starts, "the same music plays on");
    sound_music(&s, &rom, 0x18);
    check(s.music.id == 0x18 && s.music.starts, "other music starts at once");
    sound_music(&s, &rom, SOUND_DEATH);
    sound_music(&s, &rom, 0x18);
    sound_music(&s, &rom, 0x11);
    run(300);
    check(s.music.id == 0x11, "after a jingle comes the last music asked for");
    sound_mute(&s, true);
    sound_step(&s, &rom);
    check(s.written == 0x1111 && !run(300), "a shop is silent");
    sound_effect(&s, &rom, SOUND_FOUND);
    check(run(30) > 0, "but for the effects");
    sound_mute(&s, false);
    check(run(300) > 0, "and the music comes back");
    sound_music(&s, &rom, SOUND_STOP);
    sound_step(&s, &rom);
    check(s.written == 0x1111 && !run(300), "music can be stopped");
    s.flows = false;
    sound_music(&s, &rom, SOUND_START);
    run(5);
    sound_music(&s, &rom, 0x11);
    check(s.music.id == 0x11, "the original's way cuts a jingle short");
}

static void check_loudness(void) {
    float most = 0;
    int silent = 0;
    for (int id = 1; id < SOUND_COUNT; id++) {
        static Apu apu;
        float loudest = 0;
        sound_init(&s);
        s.clean = true;
        apu_init(&apu);
        sound_music(&s, &rom, id);
        for (int n = 0; n < 3000; n++) {
            float out[APU_STEP_SAMPLES];
            if (n % 97 == 0) sound_effect(&s, &rom, SOUND_HURT + n % 3);
            sound_step(&s, &rom);
            for (int i = 0; i < SOUND_REGISTERS; i++)
                if (s.written >> i & 1) apu_write(&apu, i, s.reg[i]);
            if (s.level_written) apu.level = s.level & 0x7F;
            apu_run(&apu, out);
            for (int i = 0; i < APU_STEP_SAMPLES; i++) loudest = fmaxf(loudest, fabsf(out[i]));
        }
        silent += loudest < 0.01f;
        most = fmaxf(most, loudest);
    }
    check(!silent, "something can be heard");
    check(most < 0.5f, "twice as loud still fits");
    printf("loudest %.2f of 1, played twice as loud\n", most);
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: sound_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    check_flow();
    check_loudness();
    for (int room = 0; room < 0x40; room++) check(sound_of_room(&rom, room, 255) < SOUND_COUNT, "every room has music");
    printf("%d problems\n", problems);
    return problems != 0;
}
