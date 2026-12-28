/* What arrange.c offers to arrangements.c: a Song under way, and parts to give its channels.
 * Times are in steps, notes are numbered as in MIDI (60 is middle C). */
#pragma once
#include "arrange.h"

enum { LINE_NOTES = 1024, CHORDS = 128, PASS_STEPS = 4096 };

typedef struct { int16_t at, length; uint8_t pitch; } Note;
typedef struct { Note note[LINE_NOTES]; int count; } Line;

typedef struct { uint8_t bass, root; uint16_t notes; /* one bit for each of the twelve */ } Chord;

typedef struct {
    Score *score;
    int piece, pass, passes; /* one time through the original's tune, and how often */
    int beat, unit;          /* the second melody's steps; one letter of a drum pattern */
    int tune;                /* which line is the tune: 0-2 the original's voices, OWN ours */
    int slot;
    Chord chord[CHORDS]; /* one for each slot of a pass */
    Line line[4];
    uint8_t pitch[SCORE_STEPS]; /* the triangle's, 0 for silence */
    bool on[4][SCORE_STEPS];    /* a square's note starts here */
} Song;
enum { OWN = 3 };

typedef enum { ENV_LEAD, ENV_PLUCK, ENV_SWELL } EnvelopeKind;
typedef struct { EnvelopeKind kind; double loud, slope; } Envelope;

/* How to play a note. Zero is the usual for everything. */
typedef struct {
    uint8_t duty[4], duties; /* tone colors, one a step, the last one held */
    double vibrato, scoop;   /* in hundredths of a half tone */
    int delay;               /* before the vibrato */
    int detune, gap;         /* gap: silent steps at its end */
    bool scoop_short;
} Manner;

/* The parts a channel can be given. */
typedef enum { PART_NONE, PART_TUNE, PART_HARMONY, PART_SECOND, PART_ECHO, PART_HARP, PART_SHIMMER, PART_STABS, PART_PAD } PartKind;
typedef struct {
    PartKind kind;
    double loud;
    uint8_t duty[4], duties;
    int line;      /* the line it follows, plus one; 0 for the tune */
    int up;        /* half tones */
    double vibrato;
    bool flat;     /* no vibrato */
    int detune, wait, step, center;
    int voice;     /* of the chord, from 1; 0 for the second */
    const char *pattern;
} Part;
typedef enum { LOW_BASS, LOW_TUNE } Low;

void song_open(Song *song, Score *score, const Rom *rom, int piece, int pass, int passes, const char *chords, int slot, int beat, int unit);
Chord song_chord(const char *name, int length);
void song_line(Line *line, const char *notes, int tick); /* "Ab4:2 -:1 F4:3" */
void song_note(Song *song, int channel, int at, int pitch, int length, Envelope envelope, Manner manner);
int song_voicing(const Song *song, int at, int center, int notes[4]);

/* Gives everybody a part from one quarter of a pass to another. drums and bass are patterns, a letter
 * for each unit: k kick, s snare, r brush, h and H hats; B the bass's note, f its fifth. */
void song_section(Song *song, int pass, double from, double to, const Part part[4], Low low, const char *drums, const char *bass, bool fill);

/* One by one, for what sections can't do. */
void song_triangle(Song *song, int at, int pitch, int length);
void song_kick(Song *song, int at);
void song_noise(Song *song, int at, int loud, int hiss);
void song_bass(Song *song, int at, int pitch); /* 0-11 */
typedef enum { DRUM_SNARE = 8, DRUM_TOM = 9 } Drum;
void song_drum(Song *song, int at, Drum drum, int rate);

/* arrangements.c: fills in the song. False if there is no plan for the piece. */
bool arrangement_of(Song *song, Score *score, const Rom *rom, int id);
