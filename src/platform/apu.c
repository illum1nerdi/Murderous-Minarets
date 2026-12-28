#include "apu.h"

#include <math.h>
#include <string.h>

enum { CLOCK = 1789773, FINER = 4, FINE_RATE = APU_RATE * FINER, TRIANGLE = 2, NOISE = 3 };
static const uint16_t SAMPLE_PERIODS[16] = { 428, 380, 340, 320, 286, 254, 226, 214, 190, 160, 142, 128, 106, 84, 72, 54 };
enum { QUARTER = 7457, ROUND = 5 }; /* envelopes move in four of every five quarters */

static const uint8_t LENGTHS[32] = {
    10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14, 12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30,
};
static const uint16_t NOISE_PERIODS[16] = { 4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068 };
static const uint8_t DUTY[4] = { 0x02, 0x06, 0x1E, 0xF9 }; /* one bit for each eighth */

void apu_init(Apu *a) {
    memset(a, 0, sizeof *a);
    a->voice[NOISE].shift = 1;
    a->voice[NOISE].period = NOISE_PERIODS[0];
    for (int i = 1; i < 31; i++) a->square_mix[i] = 95.52f / (8128.0f / (float)i + 100);
    for (int i = 1; i < 203; i++) a->other_mix[i] = 163.67f / (24329.0f / (float)i + 100);
    /* Takes off what lies above 14 kHz before three of four samples are dropped. */
    const double pi = 3.14159265358979, cut = 14000.0 / FINE_RATE;
    double sum = 0;
    for (int i = 0; i < APU_TAPS; i++) {
        const double x = i - (APU_TAPS - 1) / 2.0;
        const double window = 0.42 - 0.5 * cos(2 * pi * (i + 0.5) / APU_TAPS) + 0.08 * cos(4 * pi * (i + 0.5) / APU_TAPS);
        a->taps[i] = (float)(sin(2 * pi * cut * x) / (pi * x) * window);
        sum += a->taps[i];
    }
    for (int i = 0; i < APU_TAPS; i++) a->taps[i] /= (float)sum;
}

void apu_sample(Apu *a, const uint8_t *data, size_t size, int rate) {
    a->sample = data;
    a->sample_left = size;
    a->sample_period = SAMPLE_PERIODS[rate & 15];
    a->sample_bits = 0;
    a->sample_timer = 0;
}

static void write_extra(ApuVoice *v, int reg, uint8_t value) {
    v->reg[reg] = value;
    if (reg == 2) v->period = (uint16_t)((v->period & 0x700) | value);
    if (reg == 3) v->period = (uint16_t)((v->period & 0xFF) | (value & 7) << 8), v->phase = 0;
}

void apu_write(Apu *a, int reg, uint8_t value) {
    if (reg >= 16) {
        write_extra(&a->extra[reg >> 2 & 1], reg & 3, value);
        return;
    }
    const int which = reg >> 2 & 3;
    ApuVoice *v = &a->voice[which];
    v->reg[reg & 3] = value;
    switch (reg & 3) {
    case 1: v->sweep_reloads = true; break;
    case 2: v->period = which == NOISE ? NOISE_PERIODS[value & 15] : (uint16_t)((v->period & 0x700) | value); break;
    case 3:
        if (which != NOISE) v->period = (uint16_t)((v->period & 0xFF) | (value & 7) << 8);
        if (which < TRIANGLE) v->phase = 0;
        v->length = LENGTHS[value >> 3];
        v->envelope_starts = true;
        break;
    default: break;
    }
}

static int swept(const ApuVoice *v, int which) {
    const int change = v->period >> (v->reg[1] & 7);
    return v->reg[1] & 8 ? v->period - change - (which == 0) : v->period + change;
}

static void quarter(Apu *a) {
    for (int i = 0; i < 4; i++) {
        ApuVoice *v = &a->voice[i];
        if (i == TRIANGLE) {
            if (v->envelope_starts) v->linear = v->reg[0] & 0x7F;
            else if (v->linear) v->linear--;
            if (!(v->reg[0] & 0x80)) v->envelope_starts = false;
        } else if (v->envelope_starts) {
            v->envelope_starts = false;
            v->decay = 15;
            v->divider = v->reg[0] & 15;
        } else if (v->divider) {
            v->divider--;
        } else {
            v->divider = v->reg[0] & 15;
            if (v->decay) v->decay--;
            else if (v->reg[0] & 0x20) v->decay = 15;
        }
    }
}

static void half(Apu *a) {
    for (int i = 0; i < 4; i++) {
        ApuVoice *v = &a->voice[i];
        if (v->length && !(v->reg[0] & (i == TRIANGLE ? 0x80 : 0x20))) v->length--;
        if (i >= TRIANGLE) continue;
        const int target = swept(v, i);
        if (!v->sweep && v->reg[1] & 0x80 && v->reg[1] & 7 && v->period >= 8 && target < 0x800) v->period = (uint16_t)target;
        if (!v->sweep || v->sweep_reloads) {
            v->sweep = v->reg[1] >> 4 & 7;
            v->sweep_reloads = false;
        } else {
            v->sweep--;
        }
    }
}

static int volume(const ApuVoice *v) {
    return !v->length ? 0 : v->reg[0] & 0x10 ? v->reg[0] & 15 : v->decay;
}

/* Each bit moves the level up or down. */
static void sample_cycle(Apu *a) {
    if (a->sample_timer) {
        a->sample_timer--;
        return;
    }
    if (!a->sample_bits) {
        if (!a->sample_left) return;
        a->sample_shift = *a->sample++;
        a->sample_left--;
        a->sample_bits = 8;
    }
    a->sample_timer = a->sample_period - 1;
    if (a->sample_shift & 1) a->level += a->level <= 125 ? 2 : 0;
    else a->level -= a->level >= 2 ? 2 : 0;
    a->sample_shift >>= 1;
    a->sample_bits--;
}

/* Of the MMC5's squares only what the music uses: a set volume, no envelope. */
static int extra_cycle(Apu *a) {
    int sum = 0;
    for (int i = 0; i < 2; i++) {
        ApuVoice *v = &a->extra[i];
        if (a->cycle & 1) {
            if (v->timer) v->timer--;
            else v->timer = v->period, v->phase = (v->phase + 1) & 7;
        }
        if (DUTY[v->reg[0] >> 6] >> v->phase & 1) sum += v->reg[0] & 15;
    }
    return sum;
}

static float cycle(Apu *a) {
    sample_cycle(a);
    if (++a->quarter_cycle == QUARTER) {
        a->quarter_cycle = 0;
        a->quarter = (a->quarter + 1) % ROUND;
        if (a->quarter != 4) quarter(a);
        if (a->quarter == 2 || a->quarter == 0) half(a);
    }
    a->cycle++;
    int squares = 0;
    for (int i = 0; i < 2; i++) {
        ApuVoice *v = &a->voice[i];
        if (a->cycle & 1) {
            if (v->timer) v->timer--;
            else v->timer = v->period, v->phase = (v->phase + 1) & 7;
        }
        if (v->period >= 8 && (v->reg[1] & 8 || swept(v, i) < 0x800) && DUTY[v->reg[0] >> 6] >> v->phase & 1) squares += volume(v);
    }
    ApuVoice *t = &a->voice[TRIANGLE], *n = &a->voice[NOISE];
    if (t->timer) t->timer--;
    else {
        t->timer = t->period;
        if (t->length && t->linear && t->period >= 2) t->phase = (t->phase + 1) & 31; /* higher than can be heard */
    }
    if (n->timer) n->timer--;
    else {
        n->timer = n->period - 1;
        const int bit = (n->shift ^ n->shift >> (n->reg[2] & 0x80 ? 6 : 1)) & 1;
        n->shift = (uint16_t)(n->shift >> 1 | bit << 14);
    }
    const int triangle = t->phase < 16 ? 15 - t->phase : t->phase - 16, noise = n->shift & 1 ? 0 : volume(n);
    return a->square_mix[squares] - a->square_mix[extra_cycle(a)] /* its wave is upside down */ + a->other_mix[3 * triangle + 2 * noise + a->level];
}

/* Takes off the slow part of the wave, as the console's output does. */
static float high_pass(Apu *a, int which, float in, float keep) {
    a->high_out[which] = keep * (a->high_out[which] + in - a->high_in[which]);
    a->high_in[which] = in;
    return a->high_out[which];
}

void apu_run(Apu *a, float out[APU_STEP_SAMPLES]) {
    for (int made = 0; made < APU_STEP_SAMPLES;) {
        a->slot += cycle(a);
        a->slot_cycles++;
        a->fraction += FINE_RATE;
        if (a->fraction < CLOCK) continue;
        a->fraction -= CLOCK;
        a->history[a->at] = a->slot / (float)a->slot_cycles;
        a->at = (a->at + 1) % APU_TAPS;
        a->slot = 0;
        a->slot_cycles = 0;
        if (++a->slots % FINER) continue;
        float sum = 0;
        for (unsigned i = 0; i < APU_TAPS; i++) sum += a->taps[i] * a->history[(a->at + i) % APU_TAPS];
        /* The console's own filters, at 90, 440 and 14000 Hz. */
        a->low += 0.76f * (high_pass(a, 1, high_pass(a, 0, sum, 0.98836f), 0.94555f) - a->low);
        out[made++] = a->low;
    }
}
