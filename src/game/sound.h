/* Plays the original's music and effects from the player's ROM, or the new arrangements of its
 * music: once a step it says what to write to the sound chips, which src/platform/apu.c imitates. */
#pragma once
#include "arrange.h"

/* The pieces, by their numbers in the ROM. Many rooms have their own; see sound_of_room. */
typedef enum {
    SOUND_NONE = 0x00,
    SOUND_HURT = 0x04, /* a blow, to him or by him */
    SOUND_COIN = 0x05,
    SOUND_MOVE = 0x07, /* in a menu */
    SOUND_FOUND = 0x08, /* or bought */
    SOUND_HEART = 0x09,
    SOUND_THROW = 0x0A,
    SOUND_START = 0x0B,
    SOUND_USE = 0x0C,
    SOUND_DEATH = 0x0D,
    SOUND_BURNING = 0x0E,
    SOUND_BOSS = 0x0F,
    SOUND_TITLE = 0x10, /* in the original the password screen's; its title is silent */
    SOUND_HOMECOMING = 0x17,
    SOUND_THRONE = 0x1B,
    SOUND_FIRE = 0x1E,
    SOUND_BELL = 0x1F,
    SOUND_DUNGEON = 0x20, /* and the next seven */
    SOUND_COUNT = 0x28,
    SOUND_STOP = 0xFF
} SoundId;

/* The console's own, then two square waves of the MMC5. */
enum { VOICES = 4, SOUND_REGISTERS = 24 };

/* One voice of a piece: the two square waves, the triangle and the noise. */
typedef struct {
    uint16_t at, back; /* where it is in the ROM, and where to go on after a phrase */
    bool in_phrase, changed;
    uint8_t transpose, length, count, detune, high;
    uint8_t reg[4];
} Voice;

typedef struct {
    bool playing, starts;
    uint8_t id;
    Voice voice[VOICES];
} Tune;

typedef struct {
    Tune music, effect, coin; /* the coin's sound has a place of its own, so that no other cuts it off */
    uint8_t coins; /* still to be heard after it */
    uint8_t next; /* the music after a jingle */
    bool silences; /* stop what still sounds */
    bool muted;    /* the music goes on unheard */
    bool waits;    /* and while it is muted, it does not go on either */
    /* Two changes from the original, off at first: */
    bool flows;    /* music that already plays goes on, and jingles are played to their end */
    bool clean;    /* a piece takes over nothing from the one before */
    bool arranged; /* the new arrangements, for the pieces that have one */
    /* What this step writes: one bit for each register, and the level of the sample channel if set. */
    uint32_t written;
    uint8_t reg[SOUND_REGISTERS];
    bool level_written;
    uint8_t level;
    Sample sample; /* starts now, if it has data */
    /* The new music under way. */
    Score score;
    uint8_t score_id; /* the piece it was made from */
    bool scored, was_arranged;
    bool came_down; /* the level is the original's again */
    int score_at;
    bool stale[SOUND_REGISTERS / 4];    /* the channel has to be told everything again */
    uint8_t held[VOICES];               /* for how long an effect keeps the channel */
    uint8_t told[SOUND_REGISTERS];
} Sound;

void sound_init(Sound *sound);

/* Starts a piece, or stops with SOUND_STOP; SOUND_NONE changes nothing. */
void sound_music(Sound *sound, const Rom *rom, int id);
void sound_effect(Sound *sound, const Rom *rom, int id);

/* Plays the coin's sound so many times, one after the other, along with any effect. SOUND_STOP as
 * the effect ends these too. */
void sound_coins(Sound *sound, int count);

/* Silences the music, as in the shops and menus, or lets it be heard again. */
void sound_mute(Sound *sound, bool muted);

void sound_step(Sound *sound, const Rom *rom);

/* The music of a room, or of a dungeon's cell, in the original. game_music has ours for the dungeons. */
int sound_of_room(const Rom *rom, int room, int cell);

/* The notes of one voice of a piece in its first steps, for the arrangements; a period below
 * 8 can't be heard. Returns how many. */
typedef struct { uint16_t at, length, period; } SoundNote;
int sound_read(const Rom *rom, int id, int voice, int steps, SoundNote *notes, int most);
