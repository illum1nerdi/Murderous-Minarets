/* Checks how the music follows the prince: it plays on into like rooms, jingles are
 * played to their end, shops are silent, and every piece keeps within the speakers' bounds;
 * all with the original's music and with the new. And how effects and the switch cut into the new.
 *
 * usage: sound_check ROM */
#include "game/game.h"
#include "game/world.h"
#include "platform/chip.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

/* That nothing sounds on, whatever is written. */
static bool quiet(void) {
    return s.written & 1 && !(s.reg[0] & 15) && !(s.reg[4] & 15) && !(s.reg[8] & 127) && !(s.reg[12] & 15) && !(s.reg[16] & 15) && !(s.reg[20] & 15);
}

static void check_flow(bool arranged) {
    sound_init(&s);
    s.flows = s.clean = true;
    s.arranged = arranged;
    sound_music(&s, &rom, SOUND_START);
    sound_music(&s, &rom, 0x11);
    run(20);
    check(s.music.id == SOUND_START, "the first jingle is played");
    run(200);
    check(s.music.id == 0x11 && s.music.playing, "then the room's music");
    const uint16_t at = s.music.voice[0].at;
    const int score_at = s.score_at;
    sound_music(&s, &rom, 0x11);
    check(s.music.voice[0].at == at && s.score_at == score_at && !s.music.starts, "the same music plays on");
    sound_music(&s, &rom, 0x18);
    check(s.music.id == 0x18 && s.music.starts, "other music starts at once");
    sound_music(&s, &rom, SOUND_DEATH);
    sound_music(&s, &rom, 0x18);
    sound_music(&s, &rom, 0x11);
    run(300);
    check(s.music.id == 0x11, "after a jingle comes the last music asked for");
    sound_mute(&s, true);
    sound_step(&s, &rom);
    check(quiet() && !run(300), "a shop is silent");
    sound_effect(&s, &rom, SOUND_FOUND);
    check(run(30) > 0, "but for the effects");
    sound_mute(&s, false);
    check(run(300) > 0, "and the music comes back");
    const uint16_t stopped_at = s.music.voice[0].at;
    const int score_stopped_at = s.score_at;
    s.waits = true;
    sound_mute(&s, true);
    sound_step(&s, &rom);
    check(quiet() && !run(1000), "the pause screen is silent");
    sound_effect(&s, &rom, SOUND_MOVE);
    check(run(30) > 0, "but for the effects");
    check(s.music.voice[0].at == stopped_at && s.score_at == score_stopped_at, "and the music waits there");
    sound_mute(&s, false);
    sound_step(&s, &rom);
    check(!arranged || s.score_at == score_stopped_at + 1, "and goes on from there");
    check(run(300) > 0, "and is heard");
    sound_music(&s, &rom, SOUND_START);
    sound_music(&s, &rom, 0x18);
    run(5);
    sound_mute(&s, true);
    run(1000);
    check(s.music.id == SOUND_START && s.music.playing, "a jingle waits too");
    sound_mute(&s, false);
    run(300);
    check(s.music.id == 0x18, "and is played to its end");
    s.waits = false;
    sound_music(&s, &rom, SOUND_STOP);
    sound_step(&s, &rom);
    check(quiet() && !run(300), "music can be stopped");
    s.flows = false;
    sound_music(&s, &rom, SOUND_START);
    run(5);
    sound_music(&s, &rom, 0x11);
    check(s.music.id == 0x11, "the original's way cuts a jingle short");
}

static uint32_t channel(int i) { return s.written >> i * 4 & 15; }

/* Counts the coins that sound to their last note, while he throws a sword or strikes every few steps. */
static int coins_heard(int steps, int every) {
    static const uint8_t last[] = { 0x35, 0x00 }; /* its period */
    int count = 0;
    for (int i = 0; i < steps; i++) {
        if (every && i % every == 0) sound_effect(&s, &rom, i / every & 1 ? SOUND_THROW : SOUND_HURT);
        sound_step(&s, &rom);
        count += s.coin.voice[0].changed && s.reg[2] == last[0] && (s.reg[3] & 7) == last[1];
    }
    return count;
}

static void check_coins(bool arranged) {
    enum { CHEST = 15 };
    sound_init(&s);
    s.flows = s.clean = true;
    s.arranged = arranged;
    sound_music(&s, &rom, 0x14);
    run(50);
    sound_coins(&s, 1);
    check(coins_heard(30, 0) == 1, "a coin is heard");
    for (int every = 1; every < 12; every++) {
        sound_coins(&s, 1);
        check(coins_heard(30, every) == 1, "through swords and blows");
        sound_coins(&s, 1);
        const int first = coins_heard(3, every);
        sound_coins(&s, 2);
        check(first + coins_heard(60, every) == 3, "each of three close together");
    }
    sound_coins(&s, CHEST);
    check(coins_heard(CHEST * 8, 0) == CHEST, "a chest's, in two seconds");
    sound_coins(&s, CHEST);
    run(10);
    sound_effect(&s, &rom, SOUND_STOP);
    check(coins_heard(200, 0) == 0, "and they stop when effects do");
}

/* An effect takes its channels and gives them back; the switch changes the music at once. */
static void check_new(void) {
    sound_init(&s);
    s.flows = s.clean = s.arranged = true;
    sound_music(&s, &rom, 0x14);
    run(3);
    check(s.scored && !s.sample.data && s.level < SCORE_LEVEL, "samples wait for their level");
    run(400);
    check(s.level == SCORE_LEVEL, "which comes");
    sound_effect(&s, &rom, SOUND_COIN);
    run(2);
    const uint8_t period = s.reg[2];
    bool kept = true;
    for (int i = 0; i < 6; i++) sound_step(&s, &rom), kept &= !channel(0) || s.effect.voice[0].changed;
    check(kept && period, "an effect keeps its channel");
    int wait = 0;
    while (channel(0) != 15 && wait < 60) sound_step(&s, &rom), wait++;
    check(wait < 20 && (s.reg[2] | (s.reg[3] & 7) << 8) == s.score.square[0].period[s.score_at - 1], "and the music takes it back whole");
    s.arranged = false;
    sound_step(&s, &rom);
    check(quiet() && !s.scored && s.music.id == 0x14, "the switch stops the new music");
    check(run(200) > 5 && !s.level && !(s.reg[16] & 15), "and the original's plays");
    s.arranged = true;
    run(200);
    check(s.scored && s.level == SCORE_LEVEL, "and back");
    sound_music(&s, &rom, SOUND_BURNING);
    run(100);
    check(!s.scored && s.music.playing && !(s.reg[16] & 15) && !(s.reg[20] & 15), "a piece with no arrangement plays as it was");
    sound_mute(&s, true);
    sound_music(&s, &rom, 0x18);
    run(50);
    sound_mute(&s, false);
    sound_step(&s, &rom);
    check(s.written >> 16 == 0xDD && channel(0) == 15, "music heard again after a shop starts whole");
}

/* The original's notes must be in the arrangement, and at most a frame's worth of work goes into it. */
/* Where a square changes its note five times within twelve steps, or -1. The user wants none of that
 * but in the courtyard. */
static int trill_at(const Score *score, int square) {
    int change[5] = { -99, -99, -99, -99, -99 };
    for (int f = 1; f < score->steps; f++) {
        const int now = score->square[square].period[f], before = score->square[square].period[f - 1];
        if (!(score->square[square].volume[f] & 15) || !(score->square[square].volume[f - 1] & 15) || abs(now - before) * 30 < before) continue;
        memmove(change, change + 1, sizeof change - sizeof *change);
        change[4] = f;
        if (f - change[0] < 12) return change[0];
    }
    return -1;
}

static void check_scores(void) {
    static Score score;
    static SoundNote notes[2048];
    int pieces = 0, found = 0, all = 0;
    double most = 0;
    for (int id = 1; id < SOUND_COUNT; id++) {
        const clock_t from = clock();
        if (!score_arrange(&score, &rom, id)) continue;
        most = fmax(most, (double)(clock() - from) / CLOCKS_PER_SEC);
        pieces++;
        check(score.steps && score.steps <= SCORE_STEPS, "a piece's length");
        for (int i = 0; i < 4; i++) for (int f = 0; f < score.steps; f++)
            if (score.square[i].period[f] < 8 || score.square[i].period[f] > 2047 || !(score.square[i].volume[f] & 0x30)) check(false, "a square's values"), i = 4, f = SCORE_STEPS;
        for (int i = 0; i < 4 && id != 0x03; i++) {
            const int at = trill_at(&score, i);
            if (at >= 0) printf("piece %02X, square %d, step %d\n", (unsigned)id, i + 1, at), check(false, "no trills");
        }
        if (id == 0x03 || id == SOUND_BOSS || id == 0x27 || id == 0x11 || !score.loops) continue; /* no tune, or it is elsewhere */
        const int count = sound_read(&rom, id, 0, id == 0x14 ? 864 : 384, notes, 2048);
        for (int i = 0; i < count; i++) {
            if (notes[i].period < 8 || notes[i].length < 4) continue;
            const int have = score.square[0].period[notes[i].at + 3], off = have - notes[i].period;
            all++;
            found += (off < 0 ? -off : off) * 40 < notes[i].period + 40;
        }
    }
    check(pieces == 25, "all have their arrangement");
    check(found == all, "the tune is there note for note");
    printf("%d new pieces, %d of %d notes of their tunes found, %.0f ms at most to arrange one\n", pieces, found, all, most * 1000);
}

static void check_loudness(bool arranged) {
    float most = 0;
    int silent = 0;
    for (int id = 1; id < SOUND_COUNT; id++) {
        static Apu apu;
        float loudest = 0;
        sound_init(&s);
        s.clean = true;
        s.arranged = arranged;
        apu_init(&apu);
        sound_music(&s, &rom, id);
        for (int n = 0; n < 3000; n++) {
            float out[APU_STEP_SAMPLES];
            if (n % 97 == 0) sound_effect(&s, &rom, SOUND_HURT + n % 3);
            sound_step(&s, &rom);
            chip_write(&apu, &s);
            apu_run(&apu, out);
            for (int i = 0; i < APU_STEP_SAMPLES; i++) loudest = fmaxf(loudest, fabsf(out[i]));
        }
        silent += loudest < 0.01f;
        most = fmaxf(most, loudest);
    }
    check(!silent, "something can be heard");
    check(most < 0.5f, "twice as loud still fits");
    printf("%s music: loudest %.2f of 1, played twice as loud\n", arranged ? "new" : "original", most);
}

/* A dungeon has one piece in all its rooms, and the original's go by the room. */
static void check_dungeons(void) {
    static Game g;
    unsigned all = 0;
    game_start(&g, &rom);
    g.room.id = ROOM_MAZE;
    for (int dungeon = 0; dungeon < ENTRANCE_COUNT; dungeon++) {
        g.map.dungeon = (uint8_t)dungeon;
        for (int cell = 0, first = 0; cell < MAZE_CELLS; cell++) {
            g.map.cell = (uint8_t)cell;
            change_set(&g, CHANGE_DUNGEON_MUSIC, true);
            game_music(&g, &rom);
            if (!cell) first = g.music;
            check(g.music == first && first >= SOUND_DUNGEON && first < SOUND_DUNGEON + 8, "one piece for a dungeon");
            change_set(&g, CHANGE_DUNGEON_MUSIC, false);
            game_music(&g, &rom);
            check(g.music == SOUND_DUNGEON + cell / 32, "the switch brings back the original's");
            all |= 1u << (first - SOUND_DUNGEON);
        }
    }
    check(all == 0xFF, "every dungeon piece is heard somewhere");
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: sound_check ROM\n"), 2;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    for (int arranged = 0; arranged < 2; arranged++) {
        check_flow(arranged);
        check_coins(arranged);
        check_loudness(arranged);
    }
    check_new();
    check_scores();
    check_dungeons();
    for (int room = 0; room < 0x40; room++) check(sound_of_room(&rom, room, 255) < SOUND_COUNT, "every room has music");
    printf("%d problems\n", problems);
    return problems != 0;
}
