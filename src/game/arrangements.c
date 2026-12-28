/* The plans for the new music: chords, parts and drums around the original's tunes, piece by
 * piece. arranger.h explains the words, arrange.c carries them out. */
#include "arranger.h"

#include "sound.h"

#include <math.h>
#include <string.h>

#define TONE(...) .duty = { __VA_ARGS__ }, .duties = sizeof((const uint8_t[]){ __VA_ARGS__ })
#define TUNE(...) { .kind = PART_TUNE, __VA_ARGS__ }
#define HARMONY(...) { .kind = PART_HARMONY, __VA_ARGS__ }
#define SECOND(...) { .kind = PART_SECOND, __VA_ARGS__ }
#define ECHO(...) { .kind = PART_ECHO, __VA_ARGS__ }
#define HARP(...) { .kind = PART_HARP, __VA_ARGS__ }
#define SHIMMER(...) { .kind = PART_SHIMMER, __VA_ARGS__ }
#define STABS(...) { .kind = PART_STABS, __VA_ARGS__ }
#define PAD(...) { .kind = PART_PAD, __VA_ARGS__ }
#define REST { .kind = PART_NONE }
#define PARTS(...) (const Part[4]){ __VA_ARGS__ }

/* Thickens the tune: the same, a little out of tune. */
#define DOUBLED TUNE(.loud = 6, .detune = 2, TONE(1))

/* Three times through: the tune over a harp; a second melody; then quiet, building up to everybody. */
static void three_times(Song *s, const char *drums1, const char *bass1, const char *drums2, const char *bass2, int up, int center, int step) {
    song_section(s, 0, 0, 2, PARTS(TUNE(.loud = 12, TONE(1)), HARP(.loud = 7, .center = center, .step = step), ECHO(0), PAD(0)), LOW_BASS, drums1, bass1, false);
    song_section(s, 0, 2, 4, PARTS(TUNE(.loud = 12, TONE(1)), HARP(.loud = 7, .center = center, .step = step), ECHO(0), PAD(0)), LOW_BASS, drums2, bass1, true);
    song_section(s, 1, 0, 4, PARTS(TUNE(0), SECOND(0), ECHO(.loud = 5), HARP(.loud = 6, .center = center, .step = step)), LOW_BASS, drums2, bass2, true);
    char quiet[32];
    size_t n = 0;
    for (; drums1[n]; n++) quiet[n] = drums1[n] == 'k' ? '.' : drums1[n];
    quiet[n] = 0;
    song_section(s, 2, 0, 1, PARTS(SHIMMER(.loud = 6), ECHO(.loud = 6, TONE(1)), PAD(.loud = 5, .voice = 1), PAD(.loud = 5, .voice = 3)), LOW_TUNE, quiet, bass1, false);
    song_section(s, 2, 1, 2, PARTS(TUNE(.loud = 14), HARMONY(.loud = 10), ECHO(.loud = 5), HARP(.loud = 7, .center = center, .step = step)), LOW_BASS, drums2, bass2, false);
    song_section(s, 2, 2, 4, PARTS(TUNE(.loud = 14, .up = up), HARMONY(.loud = 10, .up = up), DOUBLED, HARP(.loud = 7, .center = center, .step = step)), LOW_BASS, drums2, bass2, true);
}

/* The original has only a pulsing bass there, so the slow line is ours. */
static void courtyard(Song *s, Score *score, const Rom *rom) {
    static const char high[] = "Ab4:4 G4:4 Gb4:4 F4:4", *beat = "B.......";
    song_open(s, score, rom, 0x03, 256, 8, "Dbm Em Ebdim Dm", 64, 16, 8);
    s->tune = OWN;
    song_line(&s->line[OWN], high, 16);
    song_section(s, 0, 0, 4, PARTS(REST, SHIMMER(.loud = 3, .center = 68), REST, PAD(.loud = 4, .center = 61)), LOW_BASS, "", "", false);
    song_section(s, 1, 0, 4, PARTS(REST, SHIMMER(.loud = 4, .center = 68), REST, PAD(.loud = 4, .center = 61)), LOW_BASS, "k.......", beat, false);
    for (int p = 2; p < 4; p++)
        song_section(s, p, 0, 4, PARTS(TUNE(.loud = 9, .vibrato = 20, TONE(1)), PAD(.loud = 5, .center = 56, .voice = 1, TONE(1)), ECHO(.loud = 3, .wait = 24), SHIMMER(.loud = 3)), LOW_BASS, "k..h..h.", beat, false);
    song_line(&s->line[OWN], "Ab4:2 B4:2 G4:2 E4:2 Gb4:2 A4:2 F4:4", 16);
    for (int p = 4; p < 6; p++)
        song_section(s, p, 0, 4, PARTS(TUNE(.loud = 10, .vibrato = 20), HARMONY(.loud = 6), ECHO(.loud = 3, .wait = 24), HARP(.loud = 5)), LOW_BASS, "k..hs.h.", "B.....B.", p == 5);
    song_line(&s->line[OWN], high, 16);
    song_section(s, 6, 0, 4, PARTS(SHIMMER(.loud = 5, .center = 78), REST, PAD(.loud = 5, .center = 66, .voice = 3), PAD(.loud = 4, .center = 58, .voice = 1)), LOW_BASS, "k.......", beat, false);
    song_section(s, 7, 0, 4, PARTS(TUNE(.loud = 8, .vibrato = 20, TONE(1)), SHIMMER(.loud = 3, .center = 68), ECHO(.loud = 3, .wait = 24), REST), LOW_BASS, "", beat, false);
}

/* In the original the bass of these pieces is shorter than the tune and drifts away from it. */
static void steady_bass(Song *s) {
    static const uint8_t bass[24] = { 51, 51, 51, 51, 49, 49, 51, 51, 51, 51, 51, 51, 49, 49, 51, 51, 49, 51, 49, 51, 49, 51, 49, 51 };
    Line *line = &s->line[2];
    line->count = 0;
    for (int i = 0; i < 24; i++) {
        line->note[line->count++] = (Note){ (int16_t)(i * 24), 16, bass[i] };
        line->note[line->count++] = (Note){ (int16_t)(i * 24 + 16), 8, bass[i] };
    }
}

static void castle_hall(Song *s, Score *score, const Rom *rom) {
    enum { ALONE = 192, TUNE_STEPS = 576 }; /* the bass plays alone at first, once only; we start after that */
    static Line line[2];
    song_open(s, score, rom, 0x11, ALONE + TUNE_STEPS, 1, "", 24, 24, 8);
    memcpy(line, s->line, sizeof line);
    song_open(s, score, rom, 0x11, TUNE_STEPS, 4, "Eb Eb Eb7 Eb7 Db Db Eb Eb Eb Eb Eb7 Eb7 Db Db Eb Eb Db Eb Bbm Cm Db Eb Db Eb", 24, 24, 8);
    for (int v = 0; v < 2; v++) {
        s->line[v].count = 0;
        for (int i = 0; i < line[v].count; i++) {
            Note n = line[v].note[i];
            if (n.at < ALONE) continue;
            n.at -= ALONE;
            s->line[v].note[s->line[v].count++] = n;
        }
    }
    steady_bass(s);
    three_times(s, "k.hh.h", "B....B", "k.hs.h", "B.f..B", 12, 61, 0);
    song_section(s, 3, 0, 4, PARTS(TUNE(.loud = 13), SECOND(.loud = 9), ECHO(.loud = 5), HARP(.loud = 7)), LOW_BASS, "k.hs.h", "B.f..B", true);
}

static void tower_1(Song *s, Score *score, const Rom *rom) {
    static const char drums1[] = "k...h.h.h...", drums2[] = "k..hh.s..hh.";
    song_open(s, score, rom, 0x19, 1536, 2, "Eb Eb Eb Eb Eb Eb Eb Eb Db Db Db Db Db Db Db Db Cm Cm Cm Cm Cm Cm Cm Cm Bbm Bbm Bbm Bbm Bbm Bbm Bbm Bb7", 48, 16, 8);
    song_section(s, 0, 0, 2, PARTS(TUNE(.loud = 12, TONE(1)), HARP(.loud = 6), ECHO(0), PAD(0)), LOW_BASS, drums1, "B.....B.....", false);
    song_section(s, 0, 2, 4, PARTS(TUNE(.loud = 13), SECOND(0), ECHO(0), HARP(.loud = 6)), LOW_BASS, drums2, "B........B..", true);
    song_section(s, 1, 0, 1, PARTS(SHIMMER(.loud = 5), ECHO(.loud = 6, TONE(1)), PAD(.loud = 5, .voice = 1), PAD(.loud = 5, .voice = 3)), LOW_TUNE, "....h.......", "B.....B.....", false);
    song_section(s, 1, 1, 2, PARTS(TUNE(.loud = 13), TUNE(.line = 2, .loud = 8, TONE(1)), ECHO(.loud = 5), HARP(.loud = 6)), LOW_BASS, drums2, "B........B..", false);
    song_section(s, 1, 2, 4, PARTS(TUNE(.loud = 14, .up = 12), HARMONY(.loud = 10, .up = 12), DOUBLED, HARP(.loud = 7)), LOW_BASS, drums2, "B..f.....B..", true);
}

static void tower_2(Song *s, Score *score, const Rom *rom) {
    song_open(s, score, rom, 0x18, 768, 3,
              "Eb Eb F/Eb Eb Eb Eb Eb Eb Eb/Db Eb/Db Db Eb/Db Db Eb/Db Eb/Db Db Ab/C Ab/C Ab/C Ab/C Cm Ab/C Bb Bb Ab/C Ab/Bb Bb Ab/Bb Bb Ab/Bb Bb Bb7", 24, 24, 8);
    three_times(s, "k.hh.hk.hh.h", "B....B.....B", "k.hs.hk.hs.h", "B.f..BB.f..B", 0, 61, 0);
}

static void tower_3(Song *s, Score *score, const Rom *rom) {
    song_open(s, score, rom, 0x16, 768, 3, "Fm Fm Fm7 Fm7 Fm Eb Eb/Db Ab/C Eb/Bb Bbm Ebm/Bb Bbm Fm Cm Eb/Bb Ebm/Gb", 48, 24, 6);
    three_times(s, "k...h...", "B.....B.", "k.h.s.hh", "B..B..B.", 0, 60, 0);
}

static void tower_4(Song *s, Score *score, const Rom *rom) {
    song_open(s, score, rom, 0x15, 768, 3, "Fm Fm Fm Bbm/F Fm Cm/Eb Db Cm Bbm Gb/Bb Bbm Gb/Bb Fm Gb/Bb Fm Gb/Bb", 48, 24, 6);
    three_times(s, "k...h...", "B.....B.", "k.h.s.hh", "B..B..B.", 12, 60, 0);
}

static void tower_5(Song *s, Score *score, const Rom *rom) {
    song_open(s, score, rom, 0x1A, 768, 3, "Eb Eb Eb Eb Eb Eb Eb Eb Db Db Db Db Db Db Db Db Cm Cm Cm Cm Fm/C Fm/C Bb Bb Bb Bb Bb Bb Bbm Bbm Eb/Bb Bb7", 24, 24, 8);
    three_times(s, "k.hh.hk.hh.h", "B....B.....B", "k.hs.hk.hs.h", "B.f..BB.f..B", 0, 61, 0);
}

static void tower_6(Song *s, Score *score, const Rom *rom) {
    song_open(s, score, rom, 0x13, 576, 4, "Fm/Eb Fm/Eb Ab/Eb Ab/Eb Dbm Dbm Eb Eb Fm/Eb Fm/Eb Ab/Eb Ab/Eb Dbm Dbm Ebm Ebm Dbm Ebm Dbm Eb Dbm Ebm Dbm Eb", 24, 24, 8);
    steady_bass(s);
    three_times(s, "k.hh.h", "B....B", "k.hs.h", "B.f..B", 12, 61, 0);
    song_section(s, 3, 0, 4, PARTS(TUNE(.loud = 13), TUNE(.line = 2, .loud = 9, TONE(1)), ECHO(.loud = 5), HARP(.loud = 7)), LOW_BASS, "k.hs.h", "B.B..B", true);
}

static void tower_7(Song *s, Score *score, const Rom *rom) {
    song_open(s, score, rom, 0x12, 768, 3, "Fm Fm Fm Bbm/F Eb Eb Ab Cm Db Bbdim/Db Ab Dbm Eb Eb Eb Eb", 48, 24, 12);
    three_times(s, "k.h.h.h.", "B...B...", "k.h.s.hh", "B..B..B.", 12, 61, 6);
}

static void high_on_the_towers(Song *s, Score *score, const Rom *rom) {
#define FOUR(c) c " " c " " c " " c " "
#define CLIMB "Abm/B Abm/B Am/C Am/C Dbm D Eb E "
    static const char drums1[] = "k...h...", drums2[] = "k..hs.h.";
    song_open(s, score, rom, 0x02, 3072, 1,
              FOUR("Abm") FOUR("A") "Am/C Bm Bbdim F/A Fm/C Bdim Bbdim A " FOUR("Abm") FOUR("A") CLIMB FOUR("Abm") FOUR("Abdim") FOUR("Abm") FOUR("Abdim")
              FOUR("Abm") FOUR("D/A") "Bbdim/C Gdim/B Bbdim Bbdim/A Ab5/C Abm/B Eb/Bb A5 " FOUR("Eb/Ab") FOUR("A") CLIMB
              FOUR("Abm") "Bb7/Ab Bb7/Ab Abdim Abdim " FOUR("Abm") FOUR("Abdim"), 32, 16, 8);
#undef FOUR
#undef CLIMB
    song_section(s, 0, 0, .667, PARTS(TUNE(.loud = 12, .vibrato = 20, TONE(1)), ECHO(.loud = 6, .wait = 8, TONE(1)), PAD(.loud = 4, .voice = 1), PAD(.loud = 5, .voice = 3)), LOW_BASS, "k.......", "B.......", false);
    song_section(s, 0, .667, 1.333, PARTS(TUNE(.loud = 13, .vibrato = 20), SECOND(.loud = 8), ECHO(.loud = 5, .wait = 8), PAD(.loud = 5, .voice = 3)), LOW_BASS, drums1, "B.....B.", false);
    song_section(s, 0, 1.333, 2, PARTS(TUNE(.loud = 13), HARMONY(.loud = 9), ECHO(.loud = 5, .wait = 8), SHIMMER(.loud = 4)), LOW_BASS, drums2, "B..B....", true);
    song_section(s, 0, 2, 2.667, PARTS(TUNE(.loud = 13, TONE(1)), ECHO(.loud = 6, .wait = 8), HARMONY(.loud = 6), PAD(.loud = 5, .voice = 3)), LOW_BASS, drums1, "B.......", false);
    song_section(s, 0, 2.667, 3.333, PARTS(TUNE(.loud = 14), SECOND(.loud = 9), ECHO(.loud = 5, .wait = 8), HARP(.loud = 6)), LOW_BASS, drums2, "B..B....", false);
    song_section(s, 0, 3.333, 4, PARTS(TUNE(.loud = 14, .up = 12), HARMONY(.loud = 10, .up = 12), DOUBLED, SHIMMER(.loud = 5)), LOW_BASS, drums2, "B..B....", true);
}

static void bosses(Song *s, Score *score, const Rom *rom) {
#define RUMBLE TUNE(.line = 1, .loud = 8, TONE(1))
#define CHOPS STABS(.pattern = "x..x..x.", .loud = 8)
    static const char drums1[] = "k.h.k.h.", drums2[] = "k.hks.hh", drums3[] = "k.kks.ks", slow[] = "B...B...", quick[] = "B.B...B.";
    song_open(s, score, rom, SOUND_BOSS, 224, 10, "Abdim Abdim Dm/Ab Dm/Ab Gdim/Db Gdim/Db A7/Db A7", 28, 14, 7);
    s->tune = 1;
    song_section(s, 0, 0, 4, PARTS(REST, RUMBLE, REST, SHIMMER(.loud = 4)), LOW_BASS, drums1, slow, false);
    song_section(s, 1, 0, 4, PARTS(TUNE(.loud = 11, TONE(1)), RUMBLE, ECHO(.loud = 4), REST), LOW_BASS, drums1, slow, false);
    song_section(s, 2, 0, 4, PARTS(TUNE(.loud = 13), RUMBLE, ECHO(.loud = 5), SHIMMER(.loud = 4)), LOW_BASS, drums2, quick, false);
    song_section(s, 3, 0, 4, PARTS(TUNE(.loud = 13), HARMONY(.loud = 9), ECHO(.loud = 5), HARP(.loud = 6)), LOW_BASS, drums2, quick, true);
    song_section(s, 4, 0, 4, PARTS(TUNE(.loud = 14, .up = 12), HARMONY(.loud = 10, .up = 12), TUNE(.loud = 6, .detune = 2), HARP(.loud = 7)), LOW_BASS, drums3, quick, false);
    song_section(s, 5, 0, 4, PARTS(TUNE(.loud = 14, .up = 12), RUMBLE, TUNE(.loud = 6, .detune = 2), SHIMMER(.loud = 6)), LOW_BASS, drums3, quick, true);
    song_section(s, 6, 0, 4, PARTS(SHIMMER(.loud = 7, .center = 70), CHOPS, PAD(.loud = 5, .voice = 1), PAD(.loud = 5, .voice = 3)), LOW_BASS, "k.....k.", quick, false);
    song_section(s, 7, 0, 4, PARTS(TUNE(.loud = 12, TONE(0)), CHOPS, ECHO(.loud = 5), RUMBLE), LOW_BASS, drums1, quick, true);
    song_section(s, 8, 0, 4, PARTS(TUNE(.loud = 14), HARMONY(.loud = 10), ECHO(.loud = 5), HARP(.loud = 7)), LOW_BASS, drums2, quick, false);
    song_section(s, 9, 0, 4, PARTS(TUNE(.loud = 14, .up = 12), HARMONY(.loud = 10, .up = 12), TUNE(.loud = 6, .detune = 2), SHIMMER(.loud = 6)), LOW_BASS, drums3, quick, true);
#undef RUMBLE
#undef CHOPS
}

/* Eight pieces on the same bass, one for each part of a dungeon. */
static void dungeon(Song *s, Score *score, const Rom *rom, int part) {
#define VOICE .duty = { color[part].duty[0], color[part].duty[1], color[part].duty[2], color[part].duty[3] }, .duties = color[part].duties
#define RUMBLE TUNE(.line = 2, .loud = 6, .flat = true, TONE(0))
    static const struct { uint8_t duty[4], duties; } color[7] = {
        { { 0 }, 0 }, { { 2, 1, 1 }, 3 }, { { 1 }, 1 }, { { 2, 2, 1 }, 3 }, { { 0 }, 1 }, { { 2, 1, 0, 0 }, 4 }, { { 2, 1, 0, 0 }, 4 },
    };
    static const uint8_t which[8] = { 0, 1, 2, 0, 1, 2, 0, 1 };
    static const char *const grooves[3] = { "k..rrrs..rrr", "k..h.hs..hkh", "k.h..hs.h..h" };
    static const char soft[] = "r..rrrr..rrr", hush[] = "......r..r..", bass1[] = "B.....B.....", bass2[] = "B..B.....B..";
    const char *drums = grooves[which[part]];
    song_open(s, score, rom, SOUND_DUNGEON + part, 384, 6, "Ab5 Ab5 Ab5 Ab5 A5 A5 A5 A5", 48, 24, 8);
    if (part == 7) { /* no tune in the original either */
        song_section(s, 0, 0, 4, PARTS(REST, RUMBLE, REST, PAD(.loud = 5)), LOW_BASS, soft, bass1, false);
        song_section(s, 1, 0, 4, PARTS(SHIMMER(.loud = 4, .center = 68), RUMBLE, PAD(.loud = 4, .voice = 1), REST), LOW_BASS, soft, bass1, false);
        song_section(s, 2, 0, 4, PARTS(SHIMMER(.loud = 6), RUMBLE, PAD(.loud = 5, .voice = 1), PAD(.loud = 5, .voice = 3)), LOW_BASS, drums, bass2, true);
        song_section(s, 3, 0, 4, PARTS(REST, HARP(.loud = 6, .center = 56), SHIMMER(.loud = 4), REST), LOW_BASS, hush, bass2, false);
        song_section(s, 4, 0, 4, PARTS(SHIMMER(.loud = 6), HARP(.loud = 6), PAD(.loud = 5, .voice = 1), PAD(.loud = 5, .voice = 3)), LOW_BASS, drums, bass2, false);
        song_section(s, 5, 0, 4, PARTS(REST, RUMBLE, SHIMMER(.loud = 5), REST), LOW_BASS, drums, bass2, true);
        return;
    }
    int up = 12;
    for (int i = 0; i < s->line[0].count; i++) if (s->line[0].note[i].pitch >= 78) up = 0;
    song_section(s, 0, 0, 4, PARTS(TUNE(.loud = 12, VOICE), RUMBLE, ECHO(0), PAD(.loud = 4, .center = 58)), LOW_BASS, soft, bass1, false);
    song_section(s, 1, 0, 4, PARTS(TUNE(.loud = 13, VOICE), HARP(.loud = 7, .center = 57), ECHO(.loud = 5), PAD(.loud = 5, .voice = 3)), LOW_BASS, soft, bass1, false);
    song_section(s, 2, 0, 4, PARTS(TUNE(.loud = 13, VOICE), SECOND(.loud = 9), ECHO(.loud = 5), HARP(.loud = 6)), LOW_BASS, drums, bass2, true);
    song_section(s, 3, 0, 4, PARTS(SHIMMER(.loud = 6, .center = 70), ECHO(.loud = 6, TONE(1)), PAD(.loud = 5, .voice = 1), PAD(.loud = 5, .voice = 3)), LOW_TUNE, hush, bass2, false);
    song_section(s, 4, 0, 4, PARTS(TUNE(.loud = 14, VOICE), HARMONY(.loud = 10), ECHO(.loud = 5), HARP(.loud = 6)), LOW_BASS, drums, bass2, false);
    song_section(s, 5, 0, 4, PARTS(TUNE(.loud = 14, .up = up, VOICE), HARMONY(.loud = 10, .up = up), DOUBLED, HARP(.loud = 7)), LOW_BASS, drums, bass2, true);
#undef VOICE
#undef RUMBLE
}

static void homecoming(Song *s, Score *score, const Rom *rom) {
    song_open(s, score, rom, SOUND_HOMECOMING, 1536, 2,
              "Eb Eb Eb Eb Eb Eb Eb Eb Eb/Db Eb/Db Db Eb/Db Db Db Db Db Cm Ab/C Cm Ab/C Cm Cm Ab/C Ab/C Bb7 Ab/Bb Bb Bb Ab/Bb Ab/Bb Bb Bb7", 48, 16, 16);
    song_section(s, 0, 0, 2, PARTS(TUNE(.loud = 11, .vibrato = 20, TONE(1)), HARP(.loud = 6), ECHO(.loud = 4, .wait = 32), PAD(.loud = 4)), LOW_BASS, "", "B..", false);
    song_section(s, 0, 2, 4, PARTS(TUNE(.loud = 12, .vibrato = 20), SECOND(.loud = 8), ECHO(.loud = 4, .wait = 32), HARP(.loud = 6)), LOW_BASS, ".hh", "B..", false);
    song_section(s, 1, 0, 1, PARTS(TUNE(.loud = 12, .vibrato = 20), HARMONY(.loud = 9), ECHO(.loud = 5, .wait = 32), HARP(.loud = 6)), LOW_BASS, "khh", "B..", false);
    song_section(s, 1, 1, 3, PARTS(TUNE(.loud = 13, .vibrato = 20), HARMONY(.loud = 9), ECHO(.loud = 5, .wait = 32), HARP(.loud = 7)), LOW_BASS, "khr", "B..", false);
    song_section(s, 1, 3, 4, PARTS(TUNE(.loud = 13, .vibrato = 20), HARMONY(.loud = 10), DOUBLED, HARP(.loud = 7)), LOW_BASS, "khr", "B..", false);
}

/* Its two voices take turns with the tune. */
static void credits(Song *s, Score *score, const Rom *rom) {
#define VERSE(c) c " " c " " c " " c " Eb/G Eb/G Eb/G Eb/G C/E C/E Fm Fm Eb7 Eb7 Eb7 Eb7 "
    static const char drums1[] = "k.h.h.h.", drums2[] = "k.h.s.hh";
    song_open(s, score, rom, SOUND_THRONE, 4096, 1, VERSE("Ab") VERSE("Ab") VERSE("Ab") VERSE("Ab") VERSE("Cm/Ab") VERSE("Cm/Ab") VERSE("Ab") VERSE("Ab"), 32, 16, 8);
#undef VERSE
    song_section(s, 0, 0, .5, PARTS(TUNE(.loud = 12, TONE(1)), TUNE(.line = 2, .loud = 7, TONE(1)), ECHO(0), HARP(.loud = 5)), LOW_BASS, "k...h...", "B.......", false);
    song_section(s, 0, .5, 1, PARTS(TUNE(.loud = 13), HARMONY(.loud = 9), ECHO(.loud = 5), HARP(.loud = 6)), LOW_BASS, drums2, "B.....B.", true);
    song_section(s, 0, 1, 1.5, PARTS(TUNE(.line = 2, .loud = 13), STABS(.pattern = "x.x.x.xx", .loud = 7), ECHO(.line = 2, .loud = 5), PAD(.loud = 5)), LOW_BASS, drums2, "B.....B.", false);
    song_section(s, 0, 1.5, 2, PARTS(TUNE(.line = 2, .loud = 14), HARMONY(.line = 2, .loud = 9), ECHO(.line = 2, .loud = 5), HARP(.loud = 6)), LOW_BASS, drums2, "B..B..B.", true);
    song_section(s, 0, 2, 2.5, PARTS(TUNE(.loud = 12, TONE(1)), TUNE(.line = 2, .loud = 7, TONE(1)), ECHO(.loud = 4), PAD(.loud = 5)), LOW_BASS, "h.h.h.h.", "B.......", false);
    song_section(s, 0, 2.5, 3, PARTS(TUNE(.loud = 13), SECOND(.loud = 8), ECHO(.loud = 5), HARP(.loud = 6)), LOW_BASS, drums1, "B.....B.", true);
    song_section(s, 0, 3, 3.5, PARTS(TUNE(.line = 2, .loud = 13, .vibrato = 18), HARP(.loud = 7), ECHO(.line = 2, .loud = 5), TUNE(.loud = 5, TONE(0))), LOW_BASS, drums2, "B.....B.", false);
    song_section(s, 0, 3.5, 4, PARTS(TUNE(.line = 2, .loud = 14, .vibrato = 18), HARMONY(.line = 2, .loud = 10), TUNE(.line = 2, .loud = 6, .detune = 2, TONE(1)), HARP(.loud = 7)), LOW_BASS, drums2, "B..B..B.", true);
}

static void title(Song *s, Score *score, const Rom *rom) {
    static const char drums[] = "k.h.s.hh";
    song_open(s, score, rom, SOUND_TITLE, 768, 3, "F F Fm Fm Eb Eb Fm/Ab Cm Db Db Ab Db Eb Eb Eb Eb", 48, 24, 12);
    song_section(s, 0, 0, 4, PARTS(TUNE(.loud = 12, TONE(1)), TUNE(.line = 2, .loud = 8, TONE(1)), ECHO(0), PAD(.center = 60)), LOW_BASS, "k.h.h.h.", "B...B...", true);
    song_section(s, 1, 0, 4, PARTS(TUNE(.loud = 13), HARMONY(.loud = 9), ECHO(.loud = 5), HARP(.loud = 6, .step = 6)), LOW_BASS, drums, "B..B..B.", true);
    song_section(s, 2, 0, 1, PARTS(SHIMMER(.loud = 6), TUNE(.line = 2, .loud = 9, TONE(1)), PAD(.loud = 5, .voice = 1), ECHO(.loud = 5)), LOW_BASS, "h.h.h.h.", "B.......", false);
    song_section(s, 2, 1, 4, PARTS(TUNE(.loud = 14), SECOND(.loud = 9), ECHO(.loud = 5), HARP(.loud = 7, .step = 6)), LOW_BASS, drums, "B..B..B.", true);
}

/* The castle came first and is written out: its second melody, harmony and chords are notes. */
enum { TICK = 6, BAR = 12 * TICK, HALF = BAR / 2, BARS = 12 };

typedef struct { uint8_t note[4], bass, low, fifth, low_fifth; } CastleChord;

static const CastleChord *castle_chord(int half) {
    static const CastleChord chords[] = {
        { { 51, 58, 63, 67 }, 3, 51, 10, 58 }, /* E flat */
        { { 51, 58, 61, 67 }, 3, 51, 10, 58 }, /* and with its seventh */
        { { 49, 56, 61, 65 }, 1, 49, 8, 56 },  /* D flat */
        { { 56, 60, 63, 68 }, 8, 44, 3, 51 },  /* A flat */
        { { 58, 61, 65, 70 }, 10, 46, 5, 53 }, /* B flat minor */
        { { 60, 63, 67, 72 }, 0, 48, 0, 48 },  /* C minor */
    };
    static const char first[] = "001122000033220020402420", later[] = "004422050033220020452420";
    return &chords[(half < BARS * 2 ? first : later)[half % (BARS * 2)] - '0'];
}

/* Bars from one to another of a line, from a step on. */
static void castle_line(Song *s, int channel, int at, const Line *line, int from, int to, Envelope e, Manner m) {
    for (int i = 0; i < line->count; i++) {
        const Note *n = &line->note[i];
        if (n->at >= from * BAR && n->at < to * BAR) song_note(s, channel, at + n->at - from * BAR, n->pitch, n->length, e, m);
    }
}

static void castle_echo(Song *s, int channel, int at, const Line *line, int from, int to, double loud, uint8_t tone, int detune) {
    castle_line(s, channel, at, line, from, to, (Envelope){ ENV_PLUCK, loud, .035 }, (Manner){ TONE(tone), .detune = detune, .gap = 2 });
}

static void castle_harp(Song *s, int channel, int from, int to, double loud) {
    static const uint8_t turn[6] = { 0, 1, 2, 3, 2, 1 };
    for (int h = from * 2; h < to * 2; h++)
        for (int i = 0; i < 6; i++)
            song_note(s, channel, h * HALF + i * TICK, castle_chord(h)->note[turn[i]], TICK,
                      (Envelope){ ENV_PLUCK, loud * (i % 2 ? .8 : 1), .14 }, (Manner){ TONE(0, 0, 1) });
}

static void castle_hat(Song *s, int at, int loud, int steps, int hiss) {
    for (int i = 0; i < steps; i++)
        if (!s->score->noise[at + i]) song_noise(s, at + i, (int)fmax(1, rint(loud * (1 - (double)i / steps))), hiss);
}

static void castle_drums(Song *s) {
    for (int h = 0; h < BARS * 6; h++) {
        const CastleChord *c = castle_chord(h);
        const int f = h * HALF, bar = h / 2, pass = bar / BARS;
        const bool second = h % 2 != 0;
        if (bar >= 24 && bar < 28) { /* the sampled bass alone below, as the triangle has the tune */
            song_bass(s, f, c->bass);
            if (second) song_bass(s, f + 4 * TICK, c->bass);
            else castle_hat(s, f, 3, 5, 0);
            castle_hat(s, f + 4 * TICK, 2, 2, 1);
            continue;
        }
        if (pass == 0) {
            song_triangle(s, f, c->low, 22);
            song_triangle(s, f + 24, c->low, 10);
        } else {
            song_triangle(s, f, c->low, 16);
            song_triangle(s, f + 18, c->low, 5);
            song_triangle(s, f + 24, c->low_fifth, 10);
        }
        if (!second) {
            song_kick(s, f);
            song_bass(s, f, c->bass);
            song_bass(s, f + 24, pass == 0 ? c->bass : c->fifth);
            castle_hat(s, f + 12, 4, 2, 1);
            castle_hat(s, f + 24, 4, 2, 1);
            if (pass) castle_hat(s, f + 18, 2, 2, 1);
            continue;
        }
        if (bar >= 4) {
            song_drum(s, f, DRUM_SNARE, 15);
            for (int i = 0; i < 7; i++) song_noise(s, f + i, (int)fmax(1, rint(9 * exp(-i * .35))), i < 2 ? 5 : 4);
        } else {
            song_bass(s, f, c->bass);
            castle_hat(s, f, 5, 3, 1);
        }
        song_bass(s, f + 24, c->bass);
        castle_hat(s, f + 12, 4, 2, 1);
        if (pass == 2 || bar % 4 == 3) castle_hat(s, f + 24, 5, 8, 2);
        else castle_hat(s, f + 24, 4, 2, 1);
        if (pass && bar % 2) song_kick(s, f + 18);
    }
    for (int bar = 11; bar < BARS * 3; bar += bar == 11 ? 16 : 8) /* fills */
        for (int i = 0; i < 4; i++) {
            static const uint8_t place[4] = { 12, 18, 24, 30 }, rate[4] = { 15, 14, 13, 12 };
            const int f = bar * BAR + HALF + place[i];
            memset(&s->score->sample[f], 0, 6);
            song_drum(s, f, DRUM_TOM, rate[i]);
            for (int k = 0; k < 3; k++) song_noise(s, f + k, 7 - 2 * k, 8);
        }
}

static void castle(Song *s, Score *score, const Rom *rom) {
    static Line high, second, harmony; /* high: the tune with its last four bars an octave up */
    song_open(s, score, rom, 0x14, BARS * BAR, 3, "", HALF, 12, TICK);
    const Line *tune = &s->line[0];
    high = *tune;
    for (int i = 0; i < high.count; i++) if (high.note[i].at >= 8 * BAR) high.note[i].pitch += 12;
    song_line(&second, "Eb4:2 F4:2 G4:2 G4:4 Eb4:2 F4:4 Db4:2 F4:2 Eb4:2 Db4:2 Db4:3 C4:1 Db4:2 Ab3:3 F4:1 Ab3:2 Bb3:2 C4:2 Eb4:2 G4:2 F4:1 Eb4:1 "
              "Bb3:2 G4:4 F4:2 G4:4 Eb4:2 C5:3 Bb4:1 Ab4:2 C5:2 Ab4:2 C5:2 Ab4:4 F4:2 F4:4 Ab4:2 G4:2 F4:2 G4:2 Bb4:1 C5:1 Bb4:1 Ab4:1 G4:2 "
              "F4:3 F4:1 Ab4:2 G4:2 Bb4:2 G4:2 Db5:3 F4:1 Db5:2 C5:2 G4:2 C5:2 F4:3 F4:1 Ab4:2 Bb4:2 Db5:2 Bb4:2 Ab4:3 Ab4:1 F4:2 G4:2 Ab4:2 "
              "G4:2", TICK);
    song_line(&harmony, "G4:3 Ab4:1 G4:2 G4:3 Ab4:1 G4:2 C5:8 Ab4:2 C5:2 Ab4:4 Ab4:2 F4:4 Ab4:2 G4:6 Bb3:2 Eb4:2 G4:2 Ab4:3 F4:1 Ab4:2 Bb4:6 Db5:3 "
              "F4:1 Db5:2 C5:6 Ab4:3 F4:1 Ab4:2 Db5:6 Ab4:3 Ab4:1 F4:2 G4:6", TICK);

    /* The tune as it was, over a harp. */
    castle_line(s, 0, 0, tune, 0, 12, (Envelope){ ENV_LEAD, 12, .7 }, (Manner){ TONE(1, 1, 2), .vibrato = 14, .delay = 16, .gap = 1 });
    castle_harp(s, 1, 0, 12, 7);
    /* A second melody. */
    castle_line(s, 0, 12 * BAR, &high, 0, 12, (Envelope){ ENV_LEAD, 13, .7 }, (Manner){ TONE(2, 2, 1), .vibrato = 16, .delay = 16, .gap = 1, .scoop = 30, .scoop_short = true });
    castle_line(s, 1, 12 * BAR, &second, 0, 12, (Envelope){ ENV_LEAD, 8, .6 }, (Manner){ TONE(1), .vibrato = 10, .delay = 20, .gap = 1 });
    /* The triangle sings, then everybody. */
    for (int f = 24 * BAR; f < 28 * BAR; f++) {
        const int i = f % HALF, pitch = castle_chord(f / HALF)->note[1 + i / 2 % 3] + 12;
        song_note(s, 0, f, pitch, 1, (Envelope){ ENV_PLUCK, 6 * (.55 + .45 * sin(3.14159265358979 * i / HALF)), 0 }, (Manner){ TONE(0) });
    }
    castle_echo(s, 1, 24 * BAR + 2 * TICK, tune, 0, 4, 6, 1, 0);
    castle_line(s, 0, 28 * BAR, &high, 4, 12, (Envelope){ ENV_LEAD, 14, .75 }, (Manner){ TONE(2, 1, 2), .vibrato = 18, .delay = 16, .gap = 1, .scoop = 30, .scoop_short = true });
    castle_line(s, 1, 28 * BAR, &harmony, 0, 8, (Envelope){ ENV_LEAD, 10, .65 }, (Manner){ TONE(1), .vibrato = 12, .delay = 16, .gap = 1 });
    /* The MMC5's. */
    castle_echo(s, 2, 3 * TICK, tune, 0, 12, 4, 0, 1);
    castle_echo(s, 2, 12 * BAR + 3 * TICK, &high, 0, 12, 5, 0, 1);
    const Manner pad = { TONE(2), .vibrato = 8, .delay = 8, .gap = 1 };
    for (int h = 0; h < 24; h++) {
        const int pitch = castle_chord(h)->note[2];
        song_note(s, 3, h * HALF, pitch < 60 ? pitch + 12 : pitch, HALF, (Envelope){ ENV_SWELL, 4, 0 }, pad);
    }
    castle_harp(s, 3, 12, 24, 6);
    for (int h = 48; h < 56; h++) {
        Manner lower = pad;
        lower.detune = 1;
        song_note(s, 3, h * HALF, castle_chord(h)->note[3], HALF, (Envelope){ ENV_SWELL, 5, 0 }, pad);
        song_note(s, 2, h * HALF, castle_chord(h)->note[1], HALF, (Envelope){ ENV_SWELL, 5, 0 }, lower);
    }
    castle_line(s, 2, 28 * BAR, tune, 4, 12, (Envelope){ ENV_LEAD, 7, .7 }, (Manner){ TONE(1), .vibrato = 14, .delay = 16, .gap = 1, .detune = 2 });
    castle_harp(s, 3, 28, 36, 7);

    castle_drums(s);
    for (int i = 0; i < tune->count; i++)
        if (tune->note[i].at < 4 * BAR) song_triangle(s, 24 * BAR + tune->note[i].at, tune->note[i].pitch, tune->note[i].length - 1);
}

/* The two short ones: the original's single voice, in chords, and a last note that rings. */
static void jingle(Song *s, Score *score, const Rom *rom, int id) {
    enum { SLOT = 12, RING = 64, TAIL = 96 };
    const bool down = id == SOUND_DEATH;
    const int length = down ? 72 : 120;
#define LAST "Ab Ab Ab Ab Ab Ab Ab Ab"
    song_open(s, score, rom, id, length + TAIL, 1, down ? "Ab Eb Db Fm Bbm Ab " LAST : "Ab Ab Db Eb Ab Bbm Fm Db Eb Ab " LAST, SLOT, 12, 4);
#undef LAST
    const Line *line = &s->line[2];
    int end = 0;
    for (int i = 0; i < line->count; i++) {
        const Note n = line->note[i];
        const bool last = i == line->count - 1, passes = n.at + 4 < length && n.length < 20;
        const int hold = !passes ? RING : n.length < 4 ? n.length : 4, up = n.pitch < 56 ? 24 : n.pitch < 72 ? 12 : 0, high = n.pitch + up;
        song_triangle(s, n.at, !last ? n.pitch : n.pitch > 72 ? n.pitch - 24 : n.pitch > 64 ? n.pitch - 12 : n.pitch, hold);
        song_note(s, 0, n.at, high, hold, last ? (Envelope){ ENV_PLUCK, 13, .05 } : (Envelope){ ENV_PLUCK, 11, .12 }, (Manner){ .duty = { 2, 1, 1 }, .duties = 3, .vibrato = 14, .delay = 16 });
        int notes[4], under = 0;
        const int count = song_voicing(s, n.at, high - 7, notes);
        for (int k = 0; k < count; k++) if (notes[k] < high - 2) under = notes[k];
        song_note(s, 1, n.at, under ? under : high - 12, hold, last ? (Envelope){ ENV_PLUCK, 10, .05 } : (Envelope){ ENV_PLUCK, 8, .12 }, (Manner){ .duty = { 1 }, .duties = 1, .vibrato = 10, .delay = 16 });
        song_note(s, 2, n.at + 6, high, hold, (Envelope){ ENV_PLUCK, 5, .06 }, (Manner){ .duty = { 0 }, .duties = 1, .detune = 1 });
        if (!last) continue;
        end = n.at;
        song_voicing(s, end, 62, notes);
        song_note(s, 3, end, notes[1], hold, (Envelope){ ENV_PLUCK, 7, .04 }, (Manner){ .duty = { 2 }, .duties = 1, .vibrato = 8, .delay = 16, .gap = 1 });
    }
    if (down) {
        for (int f = 0; f < end; f += SLOT) song_bass(s, f, s->chord[f / SLOT].bass);
        song_bass(s, end, 8);
    } else {
        for (int f = 48; f < end; f += 4) song_noise(s, f, 2 + f / 24, 5), song_noise(s, f + 1, 1 + f / 30, 5);
        song_bass(s, end, s->chord[end / SLOT].bass);
        for (int i = 0; i < 20; i++) song_noise(s, end + i, (int)fmax(1, rint(10 * exp(-i * .15))), 3);
    }
    score->steps = (uint16_t)(end + 6 + RING + 1);
    score->loops = false;
}

bool arrangement_of(Song *s, Score *score, const Rom *rom, int id) {
    switch (id) {
    case 0x02: high_on_the_towers(s, score, rom); return true;
    case 0x03: courtyard(s, score, rom); return true;
    case SOUND_START: case SOUND_DEATH: jingle(s, score, rom, id); return true;
    case SOUND_BOSS: bosses(s, score, rom); return true;
    case SOUND_TITLE: title(s, score, rom); return true;
    case 0x11: castle_hall(s, score, rom); return true;
    case 0x12: tower_7(s, score, rom); return true;
    case 0x13: tower_6(s, score, rom); return true;
    case 0x14: castle(s, score, rom); return true;
    case 0x15: tower_4(s, score, rom); return true;
    case 0x16: tower_3(s, score, rom); return true;
    case SOUND_HOMECOMING: homecoming(s, score, rom); return true;
    case 0x18: tower_2(s, score, rom); return true;
    case 0x19: tower_1(s, score, rom); return true;
    case 0x1A: tower_5(s, score, rom); return true;
    case SOUND_THRONE: credits(s, score, rom); return true;
    default: break;
    }
    if (id < SOUND_DUNGEON || id >= SOUND_DUNGEON + 8) return false;
    dungeon(s, score, rom, id - SOUND_DUNGEON);
    return true;
}
