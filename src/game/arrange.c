#include "arranger.h"

#include "sound.h"

#include <math.h>
#include <string.h>

#define PI 3.14159265358979323846
#define CPU 1789773.0

static int mod(int a, int b) { return (a % b + b) % b; }
static int smaller(int a, int b) { return a < b ? a : b; }
static int larger(int a, int b) { return a > b ? a : b; }
static double hertz(double pitch) { return 440 * pow(2, (pitch - 69) / 12); }

/* ---- notes and chords by name ---- */

/* The C of octave 0 is 12; without an octave, 0 to 11. */
static const char *read_pitch(const char *s, int *pitch) {
    static const char letters[] = "C D EF G A B";
    *pitch = (int)(strchr(letters, *s) - letters);
    s++;
    if (*s == 'b') (*pitch)--, s++;
    return s;
}

Chord song_chord(const char *name, int length) {
    static const struct { const char *name; uint8_t step[3]; } kinds[] = {
        { "", { 0, 4, 7 } }, { "m", { 0, 3, 7 } }, { "dim", { 0, 3, 6 } }, { "5", { 0, 7, 12 } }, { "7", { 0, 4, 10 } }, { "m7", { 0, 3, 10 } },
    };
    int root, bass;
    const char *kind = read_pitch(name, &root), *end = name + length;
    const char *slash = memchr(kind, '/', (size_t)(end - kind));
    bass = root;
    if (slash) read_pitch(slash + 1, &bass);
    const size_t size = (size_t)((slash ? slash : end) - kind);
    Chord c = { .bass = (uint8_t)bass, .root = (uint8_t)root };
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        if (strlen(kinds[i].name) != size || memcmp(kinds[i].name, kind, size)) continue;
        for (int k = 0; k < 3; k++) c.notes |= (uint16_t)(1u << (root + kinds[i].step[k]) % 12);
    }
    return c;
}

static bool has(uint16_t notes, int pitch) { return notes >> pitch % 12 & 1; }

void song_line(Line *line, const char *s, int tick) {
    int at = 0;
    line->count = 0;
    while (*s) {
        if (*s == ' ') { s++; continue; }
        int pitch = 0;
        const bool rest = *s == '-';
        if (rest) s++;
        else {
            s = read_pitch(s, &pitch);
            pitch += 12 * (*s++ - '0' + 1);
        }
        const int length = (s[1] - '0') * tick;
        s += 2;
        if (!rest) line->note[line->count++] = (Note){ (int16_t)at, (int16_t)length, (uint8_t)pitch };
        at += length;
    }
}

static const Chord *chord_at(const Song *s, int at) { return &s->chord[at % s->pass / s->slot]; }

/* Its notes as near as can be to the center, lowest first. */
int song_voicing(const Song *s, int at, int center, int notes[4]) {
    const Chord *c = chord_at(s, at);
    int count = 0;
    for (int p = center - 9; p <= center + 9; p++) {
        if (!has(c->notes, p)) continue;
        const int other = p < center ? p + 12 : p - 12, far = p > center ? p - center : center - p;
        const int others = other > center ? other - center : center - other;
        if (others > 9 || far < others || (far == others && p < other)) notes[count++] = p;
    }
    return count;
}

/* ---- the squares ---- */

static double envelope_at(Envelope e, int i, int length) {
    double x;
    switch (e.kind) {
    case ENV_PLUCK: return e.loud * exp(-i * e.slope);
    case ENV_SWELL: return e.loud * (.45 + .55 * sin(PI * fmin(1, (double)(i + 4) / length)));
    default: /* a quick swell, settling, and fading at the end */
        x = e.loud * (i == 0 ? .75 : i < 4 ? 1 : fmax(e.slope, 1 - (i - 4) * .03));
        if (length > 30) x *= 1 - .35 * fmax(0, (i - length * .55) / (length * .45));
        return x * fmin(1, (double)(length - i) / 6 + .35);
    }
}

static void put_square(Song *s, int channel, int f, int duty, double loud, int period, bool on) {
    s->score->square[channel].volume[f] = (uint8_t)(duty << 6 | 0x30 | (int)fmax(0, fmin(15, rint(loud))));
    s->score->square[channel].period[f] = (uint16_t)larger(8, smaller(2047, period));
    s->on[channel][f] = on;
}

static int square_period(double pitch) { return (int)rint(CPU / (16 * hertz(pitch))) - 1; }

void song_note(Song *s, int channel, int at, int pitch, int length, Envelope e, Manner m) {
    for (int i = 0; i < length; i++) {
        double cents = 0;
        if (m.vibrato != 0 && i > m.delay) cents = m.vibrato * fmin(1, (double)(i - m.delay) / 12) * sin(2 * PI * (i - m.delay) / 10);
        if (m.scoop != 0 && i < 3 && (length > 12 || m.scoop_short)) cents -= m.scoop * (3 - i) / 3;
        put_square(s, channel, (at + i) % s->score->steps, m.duty[smaller(i, m.duties - 1)], i >= length - m.gap ? 0 : envelope_at(e, i, length),
                   square_period(pitch + cents / 100) + m.detune, i == 0);
    }
}

/* ---- a line of our own under the tune ---- */

typedef struct { int from, to; } Span;
enum { LOWEST = 40, HIGHEST = 100 };

static uint8_t tune_at[PASS_STEPS];     /* its pitch at each step of a pass, 0 for none */
static uint16_t heard_near[PASS_STEPS]; /* the notes the original plays around then */

static void lay_out(const Song *s, const Line *line, uint8_t *pitch) {
    memset(pitch, 0, PASS_STEPS);
    for (int i = 0; i < line->count; i++)
        for (int f = line->note[i].at; f < smaller(s->pass, line->note[i].at + line->note[i].length); f++) pitch[f] = line->note[i].pitch;
}

static void find_notes_near(const Song *s) {
    static uint8_t voice[PASS_STEPS];
    memset(heard_near, 0, sizeof heard_near);
    for (int v = 0; v < 3; v++) {
        lay_out(s, &s->line[v], voice);
        for (int f = 0; f < s->pass; f++)
            for (int k = larger(0, f - s->beat * 2); k < smaller(s->pass, f + s->beat * 2); k += 4)
                if (voice[k]) heard_near[f] |= (uint16_t)(1u << voice[k] % 12);
    }
}

/* Chord notes where it counts, small steps, no clashes: of all lines, the one that costs least. */
static void compose(const Song *s, const Span *span, int spans, int low, int high, bool harmony, uint8_t *line) {
    static struct { double cost; uint8_t from; bool there; } best[LINE_NOTES][HIGHEST + 1];
    memset(best, 0, sizeof best);
    for (int i = 0; i < spans; i++) {
        const int a = span[i].from, b = span[i].to, first = tune_at[a];
        const uint16_t chord = chord_at(s, a)->notes;
        int heard[128] = { 0 }, before = 0;
        for (int f = a; f < b; f++) heard[tune_at[f]]++;
        if (i) for (int f = span[i - 1].from; f < span[i - 1].to; f++) if (tune_at[f]) before = tune_at[f];
        for (int p = low; p <= high; p++) {
            if (!has(chord, p) && !has(heard_near[a], p)) continue;
            double c = has(chord, p) ? 0 : i % 2 == 0 || harmony ? 3.5 : 1.2;
            c += fabs(p - (low + high) / 2.0) * .06;
            for (int m = 1; m < 128; m++) {
                if (!heard[m]) continue;
                static const double clash[12] = { 2, 6, 2.5, 0, 0, 0, 2.5, 0, 0, 0, 1.6, 5 };
                const int d = m - p;
                const double w = (double)heard[m] / (b - a) * (m == first ? 1.6 : 1);
                if (d < 0) c += 3 * w;
                if (d >= 0 && d < 3) c += 4 * w;
                c += w * clash[(d < 0 ? -d : d) % 12];
                if (harmony && d > 0) c += w * (d == 3 || d == 4 || d == 8 || d == 9 ? 0 : 1.2 + (d > 12) * 2);
            }
            best[i][p].there = true;
            best[i][p].cost = c;
            if (!i) continue;
            double least = INFINITY;
            for (int q = low; q <= high; q++) {
                if (!best[i - 1][q].there) continue;
                const int step = p > q ? p - q : q - p;
                double t = best[i - 1][q].cost + c + (step == 0 ? harmony ? .2 : 1.1 : step < 3 ? 0 : step < 5 ? .7 : step < 8 ? 1.6 : 5);
                if (first && before) {
                    const int moves = first - before, apart = mod(first - p, 12);
                    if (step && moves && (moves > 0) == (p > q) && (apart == 0 || apart == 7) && mod(before - q, 12) == apart) t += 3;
                    if (!harmony && step && moves * (p - q) < 0) t -= .6;
                }
                if (t < least) least = t, best[i][p].from = (uint8_t)q;
            }
            best[i][p].cost = least;
        }
    }
    int end = -1;
    for (int p = low; p <= high; p++)
        if (best[spans - 1][p].there && (end < 0 || best[spans - 1][p].cost < best[spans - 1][end].cost)) end = p;
    for (int i = spans - 1; i >= 0; i--) line[i] = (uint8_t)end, end = best[i][end].from;
}

static void line_under(const Song *s, const Line *tune, bool harmony, int a, int b, Line *out) {
    static Span span[LINE_NOTES];
    static uint8_t pitch[LINE_NOTES];
    int spans = 0, top = 0;
    out->count = 0;
    for (int i = 0; i < tune->count; i++) {
        const Note *n = &tune->note[i];
        if (n->at < a || n->at >= b) continue;
        top = larger(top, n->pitch);
        if (harmony) span[spans++] = (Span){ n->at, smaller(n->at + n->length, b) };
    }
    if (!harmony) for (int f = a; f < b; f += s->beat) span[spans++] = (Span){ f, smaller(f + s->beat, b) };
    if (!spans) return;
    const int high = top ? larger(smaller(76, top - 3), 58) : 70, low = larger(50, high - 16);
    lay_out(s, tune, tune_at);
    find_notes_near(s);
    compose(s, span, spans, low, high, harmony, pitch);
    for (int i = 0; i < spans; i++) {
        Note *last = out->count ? &out->note[out->count - 1] : NULL;
        if (!harmony && last && last->pitch == pitch[i] && last->at + last->length == span[i].from && (span[i].from - a) % (s->beat * 4))
            last->length = (int16_t)(span[i].to - last->at);
        else out->note[out->count++] = (Note){ (int16_t)span[i].from, (int16_t)(span[i].to - span[i].from), pitch[i] };
    }
}

/* ---- the parts ---- */

static void play_line(Song *s, int channel, const Line *line, int up, int at, int a, int b, Envelope e, Manner m) {
    for (int i = 0; i < line->count; i++) {
        const Note *n = &line->note[i];
        if (n->at >= a && n->at < b) song_note(s, channel, at + n->at, n->pitch + up, smaller(n->length, b - n->at), e, m);
    }
}

static void play_part(Song *s, int channel, const Part *part, int at, int a, int b) {
    static Line tune, under;
    const Line *line = &s->line[part->line ? part->line - 1 : s->tune];
    const double loud = part->loud;
    Manner m = { .duties = part->duties, .detune = part->detune, .gap = 1, .delay = 16 };
    memcpy(m.duty, part->duty, sizeof m.duty);
#define DUTY(n, ...) if (!m.duties) m.duties = n, memcpy(m.duty, (const uint8_t[4]){ __VA_ARGS__ }, 4)
#define OR(value, usual) ((value) != 0 ? (value) : (usual))
    int n[6];
    switch (part->kind) {
    case PART_NONE: return;
    case PART_TUNE:
        DUTY(3, 2, 2, 1);
        m.vibrato = part->flat ? 0 : OR(part->vibrato, 15);
        m.scoop = 20;
        play_line(s, channel, line, part->up, at, a, b, (Envelope){ ENV_LEAD, OR(loud, 13), .72 }, m);
        return;
    case PART_HARMONY:
    case PART_SECOND: {
        const bool harmony = part->kind == PART_HARMONY;
        DUTY(1, 1);
        m.vibrato = 10, m.delay = 20;
        tune = *line;
        for (int i = 0; i < tune.count; i++) tune.note[i].pitch = (uint8_t)(tune.note[i].pitch + part->up);
        line_under(s, &tune, harmony, a, b, &under);
        play_line(s, channel, &under, 0, at, a, b, (Envelope){ ENV_LEAD, OR(loud, harmony ? 9 : 8), .62 }, m);
        return;
    }
    case PART_ECHO:
        DUTY(1, 0);
        m.detune = 1, m.gap = 2;
        for (int i = 0; i < line->count; i++) {
            const Note *note = &line->note[i];
            if (note->at >= a && note->at < b)
                song_note(s, channel, at + note->at + OR(part->wait, s->beat), note->pitch + part->up, note->length, (Envelope){ ENV_PLUCK, OR(loud, 4), .035 }, m);
        }
        return;
    case PART_HARP: {
        const int step = OR(part->step, s->unit);
        DUTY(3, 0, 0, 1);
        m.gap = 0;
        for (int i = 0, f = a; f < b; i++, f += step) {
            const int count = song_voicing(s, f, OR(part->center, 61), n + 1) + 2;
            n[0] = n[1] - 12 >= 48 ? n[1] - 12 : n[1];
            n[count - 1] = n[1] + 12;
            const int turn = i % (2 * count - 2);
            song_note(s, channel, at + f, n[turn < count ? turn : 2 * count - 2 - turn], smaller(step, b - f),
                      (Envelope){ ENV_PLUCK, OR(loud, 7) * (i % 2 ? .8 : 1), .13 }, m);
        }
        return;
    }
    case PART_SHIMMER: /* the chord's notes in turn, two steps each */
        DUTY(1, 0);
        for (int f = a; f < b; f++) {
            const int count = song_voicing(s, f, OR(part->center, 74), n);
            const double x = (double)((f - a) % (s->beat * 4)) / (s->beat * 4);
            put_square(s, channel, (at + f) % s->score->steps, m.duty[0], OR(loud, 5) * (.5 + .5 * sin(PI * x)), square_period(n[f / 2 % count]), f % 2 == 0 || f == a);
        }
        return;
    case PART_STABS: /* short chords on the pattern's hits */
        DUTY(1, 1);
        for (int i = 0, f = a; f < b; i++, f += s->unit) {
            if (part->pattern[(size_t)i % strlen(part->pattern)] != 'x') continue;
            const int count = song_voicing(s, f, OR(part->center, 64), n);
            for (int j = 0; j < smaller(s->unit * 2 - 1, b - f); j++)
                put_square(s, channel, (at + f + j) % s->score->steps, m.duty[0], OR(loud, 7) * exp(-j * .16), square_period(n[j % count]), true);
        }
        return;
    case PART_PAD:
        DUTY(1, 2);
        m.vibrato = 8, m.delay = 10;
        for (int f = a, e; f < b; f = e) {
            const Chord *c = chord_at(s, f);
            for (e = f + 1; e < b && !memcmp(chord_at(s, e), c, sizeof *c) && e - f < s->beat * 8;) e++;
            const int count = song_voicing(s, f, OR(part->center, 64), n);
            song_note(s, channel, at + f, n[smaller(OR(part->voice, 2), count) - 1], e - f, (Envelope){ ENV_SWELL, OR(loud, 5), 0 }, m);
        }
        return;
    }
#undef DUTY
#undef OR
}

/* ---- the triangle, the noise and the samples ---- */

void song_triangle(Song *s, int at, int pitch, int length) {
    for (int i = 0; i < length; i++) s->pitch[(at + i) % s->score->steps] = (uint8_t)pitch;
}

void song_noise(Song *s, int at, int loud, int hiss) {
    s->score->noise[at] = (uint8_t)loud;
    s->score->hiss[at] = (uint8_t)hiss;
}

void song_kick(Song *s, int at) {
    static const uint8_t falls[3] = { 67, 57, 47 };
    for (int i = 0; i < larger(2, smaller(3, s->unit / 2)); i++) s->pitch[at + i] = falls[i];
    song_noise(s, at, 11, 9);
    song_noise(s, at + 1, 5, 12);
}


Sample score_sample(uint8_t code) {
    const int which = (code >> 4) - 1;
    return (Sample){ sample_data + sample_place[which].at, sample_place[which].size, code & 15 };
}

void song_bass(Song *s, int at, int pitch) {
    /* One step slower plays a sample a fourth lower, so seven do for all twelve notes. */
    static const uint8_t code[12] = { 0x3E, 0x2F, 0x5F, 0x1F, 0x4F, 0x3F, 0x7F, 0x6F, 0x2E, 0x5E, 0x1E, 0x4E };
    s->score->sample[at] = code[pitch];
}

void song_drum(Song *s, int at, Drum drum, int rate) {
    s->score->sample[at] = (uint8_t)(drum << 4 | rate);
}

static void play_low(Song *s, int at, int a, int b, Low low) {
    const Line *line = &s->line[low == LOW_TUNE ? s->tune : 2];
    for (int i = 0; i < line->count; i++) {
        const Note *n = &line->note[i];
        if (n->at < a || n->at >= b) continue;
        int pitch = n->pitch;
        while (pitch > 60 && low == LOW_BASS && s->piece != 0x02) pitch -= 12; /* there the bass has a solo */
        song_triangle(s, at + n->at, pitch, larger(1, smaller(n->length, b - n->at) - (n->length > 6)));
    }
}

static void play_drums(Song *s, int at, int a, int b, const char *drums, const char *bass, bool fill) {
    const int u = s->unit;
    for (int i = 0, f = a; f < b; i++, f += u) {
        const int g = (at + f) % s->score->steps;
        const char c = fill && f >= b - 4 * u ? 't' : *drums ? drums[(size_t)i % strlen(drums)] : '.';
        const char low = *bass ? bass[(size_t)i % strlen(bass)] : '.';
        switch (c) {
        case 'k': song_kick(s, g); break;
        case 's':
            song_drum(s, g, DRUM_SNARE, 15);
            for (int j = 0; j < smaller(7, u); j++) song_noise(s, g + j, larger(1, (int)rint(9 * exp(-j * .35))), j < 2 ? 5 : 4);
            break;
        case 'r':
            for (int j = 0; j < smaller(4, u - 1); j++) song_noise(s, g + j, larger(1, (int)rint((i % 2 ? 5 : 6) * exp(-j * .4))), 5);
            break;
        case 'h': case 'H':
            for (int j = 0; j < (c == 'h' ? 2 : smaller(8, u)); j++)
                song_noise(s, g + j, larger(1, (int)rint(4 * (1 - j / (c == 'h' ? 3.0 : 9.0)))), c == 'h' ? 1 : 2);
            break;
        case 't':
            song_drum(s, g, DRUM_TOM, 15 - larger(0, 4 - (b - f) / u));
            for (int j = 0; j < 3; j++) song_noise(s, g + j, 7 - 2 * j, 8);
            break;
        default: break;
        }
        if ((low == 'B' || low == 'f') && c != 's' && c != 't') {
            const Chord *now = chord_at(s, f);
            const int fifth = (now->root + 7) % 12;
            song_bass(s, g, low == 'f' && has(now->notes, fifth) ? fifth : now->bass);
        }
    }
}

void song_section(Song *s, int pass, double from, double to, const Part part[4], Low low, const char *drums, const char *bass, bool fill) {
    const int a = (int)rint(from * s->pass / 4), b = (int)rint(to * s->pass / 4), at = pass * s->pass;
    for (int i = 0; i < 4; i++) play_part(s, i, &part[i], at, a, b);
    play_low(s, at, a, b, low);
    play_drums(s, at, a, b, drums, bass, fill);
}

/* ---- from the first note to the finished score ---- */

void song_open(Song *s, Score *score, const Rom *rom, int piece, int pass, int passes, const char *chords, int slot, int beat, int unit) {
    memset(score, 0, sizeof *score);
    memset(s, 0, sizeof *s);
    s->score = score;
    s->piece = piece, s->pass = pass, s->passes = passes, s->slot = slot, s->beat = beat, s->unit = unit;
    score->steps = (uint16_t)(pass * passes);
    score->loops = true;
    for (int i = 0; i < 4; i++)
        for (int f = 0; f < score->steps; f++) put_square(s, i, f, 2, 0, 200, false);
    for (int i = 0; *chords && i < CHORDS; i++) {
        const int length = (int)strcspn(chords, " ");
        s->chord[i] = song_chord(chords, length);
        chords += length;
        chords += strspn(chords, " ");
    }
    static SoundNote notes[LINE_NOTES];
    for (int v = 0; v < 3; v++) {
        const int count = sound_read(rom, piece, v, pass, notes, LINE_NOTES);
        for (int i = 0; i < count; i++) {
            if (notes[i].period < 8) continue;
            const double hz = CPU / ((v == 2 ? 32 : 16) * (notes[i].period + 1.0));
            s->line[v].note[s->line[v].count++] = (Note){ (int16_t)notes[i].at, (int16_t)notes[i].length, (uint8_t)rint(69 + 12 * log2(hz / 440)) };
        }
    }
}

/* Vibrato must not reach the period's upper bits, as writing those starts the wave over with a click. */
static void keep_waves_whole(const Song *s, int channel) {
    uint16_t *period = s->score->square[channel].period;
    const uint8_t *volume = s->score->square[channel].volume;
    for (int f = 1, high = period[0] >> 8; f < s->score->steps; f++) {
        if (period[f] >> 8 != high && volume[f] & 15 && !s->on[channel][f] && volume[f - 1] & 15)
            period[f] = (uint16_t)(high << 8 | (period[f] >> 8 > high ? 255 : 0));
        high = period[f] >> 8;
    }
}

bool score_arrange(Score *score, const Rom *rom, int id) {
    static Song song;
    if (!arrangement_of(&song, score, rom, id)) return false;
    for (int i = 0; i < 4; i++) keep_waves_whole(&song, i);
    for (int f = 0, held = 0; f < score->steps; f++) {
        held = f && song.pitch[f] == song.pitch[f - 1] ? held + 1 : 0;
        const double sway = held > 14 ? .10 * sin(held * .63) : 0;
        score->triangle[f] = song.pitch[f] ? (uint16_t)(rint(CPU / (32 * hertz(song.pitch[f] + sway))) - 1) : 0;
    }
    return true;
}
