#include "sound.h"

#include "world.h"

#include <string.h>

enum { BANK_CODE = 0, BANK = 2, PIECES = 0xCB73, PIECE_BYTES = SOUND_COUNT * 2, PERIODS = 0xC896, ROOM_MUSIC = 0x806F };
enum { NOISE = 3, NOTES_END = 0x80, LENGTHS = 0x90 };

/* What a piece can say besides notes and their lengths. */
enum {
    SAY_VOLUME = 0x80, SAY_SWEEP, SAY_DETUNE, SAY_HIGH, SAY_NOTHING, SAY_PHRASE, SAY_BACK, SAY_HOLD, SAY_LEVEL, SAY_SKIP, SAY_TRANSPOSE, SAY_GO_ON
};

void sound_init(Sound *s) {
    memset(s, 0, sizeof *s);
}

static void start(Sound *s, Tune *t, const Rom *rom, int id) {
    if (id == SOUND_NONE) return;
    t->starts = false;
    t->playing = false;
    t->id = SOUND_NONE;
    if (id >= SOUND_COUNT) return;
    t->id = (uint8_t)id;
    t->playing = t->starts = true;
    for (int i = 0; i < VOICES; i++) {
        Voice *v = &t->voice[i];
        v->at = rom_word(rom, BANK, PIECES + (unsigned)(i * PIECE_BYTES + id * 2));
        v->length = 0;
        v->count = 0xFF;
        v->detune = 0;
        v->high = 8;
        v->reg[0] = i == 1 ? 0x08 : 0x0F;
        v->reg[1] = 0x7F;
        /* The original forgets these two, so a piece cut short can upset the next. */
        if (s->clean) v->in_phrase = false, v->transpose = 0;
    }
}

static bool is_jingle(int id) {
    return id == SOUND_START || id == SOUND_DEATH || id == SOUND_BELL;
}

void sound_music(Sound *s, const Rom *rom, int id) {
    if (id == SOUND_NONE) return;
    if (s->flows && s->music.playing && !is_jingle(id) && id < SOUND_COUNT) {
        if (is_jingle(s->music.id)) s->next = (uint8_t)id;
        if (is_jingle(s->music.id) || s->music.id == id) return;
    }
    s->next = SOUND_NONE;
    s->silences |= id >= SOUND_COUNT;
    start(s, &s->music, rom, id);
}

void sound_effect(Sound *s, const Rom *rom, int id) {
    start(s, &s->effect, rom, id);
}

static uint8_t next(Voice *v, const Rom *rom) {
    return rom_byte(rom, BANK, ++v->at);
}

static uint16_t next_word(Voice *v, const Rom *rom) {
    const uint8_t low = next(v, rom);
    return (uint16_t)(low | next(v, rom) << 8);
}

static void note(Voice *v, const Rom *rom, int which, uint8_t value) {
    if (which == NOISE) {
        v->reg[2] = value & 15;
    } else {
        /* Twelve periods of the lowest octave; each octave up halves them. */
        const uint16_t period = rom_word(rom, BANK, PERIODS + (uint8_t)(((value & 15) + v->transpose) * 2)) >> (value >> 4);
        v->reg[2] = (uint8_t)(period + v->detune);
        v->reg[3] = (uint8_t)(period >> 8);
    }
    v->reg[3] |= v->high;
    v->changed = true;
}

/* Reads on until something takes time. */
static void step_voice(Sound *s, Tune *t, const Rom *rom, int which) {
    Voice *v = &t->voice[which];
    if (++v->count != v->length) return;
    v->count = 0;
    for (int guard = 0; guard < 256; guard++) { /* no piece says this much at once */
        const uint8_t said = rom_byte(rom, BANK, v->at);
        if (said < NOTES_END) {
            note(v, rom, which, said);
            v->at++;
            return;
        }
        if (said >= LENGTHS) {
            v->length = said - LENGTHS;
            v->at++;
            continue;
        }
        switch (said) {
        case SAY_VOLUME: v->reg[0] = next(v, rom); break;
        case SAY_SWEEP: v->reg[1] = next(v, rom); break;
        case SAY_DETUNE: v->detune = next(v, rom); break;
        case SAY_HIGH: v->high = next(v, rom); break;
        case SAY_TRANSPOSE: v->transpose = next(v, rom); break;
        case SAY_LEVEL:
            s->level = next(v, rom);
            s->level_written = true;
            break;
        case SAY_PHRASE: {
            const uint16_t phrase = next_word(v, rom);
            v->back = v->at;
            v->in_phrase = true;
            v->at = phrase;
            continue;
        }
        case SAY_GO_ON: v->at = next_word(v, rom); continue;
        case SAY_BACK:
            if (v->in_phrase) {
                v->in_phrase = false;
                v->at = v->back;
                break;
            }
            t->playing = false; /* the whole piece ends with its first voice */
            v->at++;
            return;
        case SAY_SKIP: v->at++; return;
        case SAY_HOLD: return;
        default: break;
        }
        v->at++;
    }
}

static void step_tune(Sound *s, Tune *t, const Rom *rom) {
    for (int i = 0; i < VOICES; i++) t->voice[i].changed = false;
    if (t->starts) {
        t->starts = false;
        return;
    }
    if (!t->playing) return;
    for (int i = 0; i < VOICES; i++) step_voice(s, t, rom, i);
}

static void write_tune(Sound *s, const Tune *t) {
    for (int i = 0; i < VOICES; i++) {
        if (!t->voice[i].changed) continue;
        memcpy(&s->reg[i * 4], t->voice[i].reg, 4);
        s->written |= (uint16_t)(15u << i * 4);
    }
}

/* Notes last until the next, so these have to be stopped. */
static void silence(Sound *s) {
    static const uint8_t quiet[VOICES] = { 0x10, 0x10, 0x00, 0x10 };
    for (int i = 0; i < VOICES; i++) {
        s->reg[i * 4] = quiet[i];
        s->written |= (uint16_t)(1u << i * 4);
    }
}

void sound_mute(Sound *s, bool muted) {
    s->silences |= muted && !s->muted;
    s->muted = muted;
}

void sound_step(Sound *s, const Rom *rom) {
    s->written = 0;
    s->level_written = false;
    if (s->next && !s->music.playing) sound_music(s, rom, s->next);
    if (s->silences) silence(s);
    s->silences = false;
    step_tune(s, &s->music, rom);
    step_tune(s, &s->effect, rom);
    if (!s->muted) write_tune(s, &s->music);
    write_tune(s, &s->effect); /* over the music's notes of this step */
}

int sound_of_room(const Rom *rom, int room, int cell) {
    enum { CELLS_ALIKE = 32 };
    return room == ROOM_MAZE ? SOUND_DUNGEON + cell / CELLS_ALIKE : rom_byte(rom, BANK_CODE, ROOM_MUSIC + (unsigned)room);
}
