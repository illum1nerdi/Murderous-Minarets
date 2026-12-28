#include "sound.h"

#include "world.h"

#include <string.h>

enum { BANK_CODE = 0, BANK = 2, PIECES = 0xCB73, PIECE_BYTES = SOUND_COUNT * 2, PERIODS = 0xC896, ROOM_MUSIC = 0x806F };
enum { TRIANGLE = 2, NOISE = 3, NOTES_END = 0x80, LENGTHS = 0x90 };

/* Every piece leaves this behind, and one, the first tower's, counts on it. */
enum { USUAL_TRANSPOSE = 8 };

enum { MMC5 = VOICES * 4 }; /* its first register */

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
        if (s->clean) v->in_phrase = false, v->transpose = USUAL_TRANSPOSE;
    }
}

static void all_stale(Sound *s) {
    memset(s->stale, true, sizeof s->stale);
}

/* Starts music in the arrangement that is wanted. */
static void start_music(Sound *s, const Rom *rom, int id) {
    const bool was_scored = s->scored;
    start(s, &s->music, rom, id);
    s->was_arranged = s->arranged;
    s->scored = false;
    if (s->arranged && s->music.playing) {
        if (s->score_id != id) s->score_id = score_arrange(&s->score, rom, id) ? (uint8_t)id : SOUND_NONE;
        s->scored = s->score_id == id;
    }
    s->score_at = 0;
    if (s->scored) all_stale(s);
    else if (was_scored) s->silences = true;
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
    start_music(s, rom, id);
}

void sound_effect(Sound *s, const Rom *rom, int id) {
    start(s, &s->effect, rom, id);
    if (id >= SOUND_COUNT) s->coin.playing = false, s->coins = 0;
}

void sound_coins(Sound *s, int count) {
    enum { MOST = 15 }; /* a whole chest at once */
    s->coins = (uint8_t)(s->coins + count < MOST ? s->coins + count : MOST);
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
        case SAY_LEVEL: {
            const uint8_t level = next(v, rom);
            if (!s->arranged) s->level = level, s->level_written = true;
            break;
        }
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
        s->written |= 15u << i * 4;
    }
}

/* Notes last until the next, so these have to be stopped. */
static void silence(Sound *s) {
    static const uint8_t quiet[VOICES] = { 0x10, 0x10, 0x00, 0x10 };
    for (int i = 0; i < VOICES; i++) {
        s->reg[i * 4] = quiet[i];
        s->written |= 1u << i * 4;
    }
    for (int i = MMC5; i < SOUND_REGISTERS; i += 4)
        if (s->reg[i] & 15) s->reg[i] = 0x30, s->written |= 1u << i;
    all_stale(s);
}

/* ---- the new music ---- */

static void tell(Sound *s, int reg, uint8_t value) {
    if (!s->stale[reg / 4] && s->told[reg] == value) return;
    s->told[reg] = s->reg[reg] = value;
    s->written |= 1u << reg;
}

static void tell_square(Sound *s, int reg, int which, int at) {
    const uint16_t period = s->score.square[which].period[at];
    tell(s, reg, s->score.square[which].volume[at]);
    if (which < 2) tell(s, reg + 1, 0x08); /* the period stays as it is */
    tell(s, reg + 2, (uint8_t)period);
    tell(s, reg + 3, (uint8_t)(period >> 8 | 8));
}

static void tell_triangle(Sound *s, int at) {
    const uint16_t period = s->score.triangle[at];
    const uint8_t on = period ? 0xFF : 0x80;
    if (s->told[TRIANGLE * 4] != on) s->stale[TRIANGLE] = true;
    tell(s, TRIANGLE * 4, on);
    if (period) tell(s, TRIANGLE * 4 + 2, (uint8_t)period);
    if (period || s->stale[TRIANGLE]) tell(s, TRIANGLE * 4 + 3, (uint8_t)(period >> 8 | 8));
}

static void tell_noise(Sound *s, int at) {
    tell(s, NOISE * 4, 0x30 | s->score.noise[at]);
    tell(s, NOISE * 4 + 2, s->score.hiss[at]);
    tell(s, NOISE * 4 + 3, 0x08);
}

static void step_score(Sound *s) {
    Tune *t = &s->music;
    if (t->starts) {
        t->starts = false;
        return;
    }
    if (!t->playing) return;
    if (s->score_at == s->score.steps) {
        s->score_at = 0;
        t->playing = s->score.loops;
        if (!t->playing) return;
    }
    const int at = s->score_at++;
    if (at == 0) all_stale(s);
    if (s->muted) return;
    for (int i = 0; i < SOUND_REGISTERS / 4; i++) {
        if (i < VOICES && s->held[i]) {
            s->stale[i] = true;
            continue;
        }
        if (i < 2) tell_square(s, i * 4, i, at);
        else if (i == TRIANGLE) tell_triangle(s, at);
        else if (i == NOISE) tell_noise(s, at);
        else tell_square(s, i * 4, i - 2, at);
        s->stale[i] = false;
    }
    if (s->score.sample[at] && s->level == SCORE_LEVEL) {
        s->sample = score_sample(s->score.sample[at]);
        s->level_written = true;
    }
}

/* An effect keeps its channels until its last note has died away. */
static void hold_channels(Sound *s) {
    enum { RINGS = 8 };
    for (int i = 0; i < VOICES; i++) {
        if (s->effect.voice[i].changed || s->coin.voice[i].changed) s->held[i] = RINGS;
        else if (s->held[i] && !s->effect.playing && !s->coin.playing) s->held[i]--;
    }
}

/* The samples start from the middle; getting there at once would click. */
static void step_level(Sound *s) {
    enum { STEP = 2 };
    const int level = s->level;
    if (s->arranged) s->level = (uint8_t)(level > SCORE_LEVEL ? SCORE_LEVEL : level + STEP > SCORE_LEVEL ? SCORE_LEVEL : level + STEP);
    else if (s->came_down) return;
    else s->level = (uint8_t)(level > STEP ? level - STEP : 0);
    s->came_down = !s->arranged && !s->level;
    s->level_written = s->level != level;
}

void sound_mute(Sound *s, bool muted) {
    s->silences |= muted && !s->muted;
    s->muted = muted;
}

void sound_step(Sound *s, const Rom *rom) {
    s->written = 0;
    s->level_written = false;
    s->sample.data = NULL;
    step_level(s);
    const bool waits = s->muted && s->waits;
    if (!waits && s->next && !s->music.playing) sound_music(s, rom, s->next);
    if (s->arranged != s->was_arranged && s->music.playing) start_music(s, rom, s->music.id); /* the switch was flipped */
    if (s->silences) silence(s);
    s->silences = false;
    if (!s->scored && !waits) step_tune(s, &s->music, rom);
    if (s->coins && !s->coin.playing) start(s, &s->coin, rom, SOUND_COIN), s->coins--;
    step_tune(s, &s->coin, rom);
    step_tune(s, &s->effect, rom);
    hold_channels(s);
    if (s->scored && !waits) step_score(s);
    else if (!s->muted) write_tune(s, &s->music);
    write_tune(s, &s->coin); /* over the music's notes of this step */
    write_tune(s, &s->effect);
}

int sound_of_room(const Rom *rom, int room, int cell) {
    enum { CELLS_ALIKE = 32 };
    return room == ROOM_MAZE ? SOUND_DUNGEON + cell / CELLS_ALIKE : rom_byte(rom, BANK_CODE, ROOM_MUSIC + (unsigned)room);
}

int sound_read(const Rom *rom, int id, int voice, int steps, SoundNote *notes, int most) {
    static Sound s;
    int count = 0, at = 0;
    sound_init(&s);
    s.clean = true;
    sound_music(&s, rom, id);
    sound_step(&s, rom);
    for (; at < steps; at++) {
        sound_step(&s, rom);
        const Voice *v = &s.music.voice[voice];
        if (!(s.written >> voice * 4 & 15)) continue;
        if (count) notes[count - 1].length = (uint16_t)(at - notes[count - 1].at);
        if (count == most) return count;
        notes[count++] = (SoundNote){ (uint16_t)at, 0, (uint16_t)(v->reg[2] | (v->reg[3] & 7) << 8) };
    }
    if (count) notes[count - 1].length = (uint16_t)(at - notes[count - 1].at);
    return count;
}
