/* Imitates the NES sound chip: two square waves, a triangle and noise, mixed the
 * way the console mixes them, and samples; and the two square waves of the MMC5, a chip in
 * some cartridges. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { APU_RATE = 48000, APU_STEP_SAMPLES = APU_RATE / 60, APU_TAPS = 64 };

typedef struct {
    uint8_t reg[4];
    uint16_t timer, period;
    uint8_t phase, length, decay, divider, sweep;
    bool envelope_starts, sweep_reloads;
    uint8_t linear; /* the triangle's own counter */
    uint16_t shift; /* the noise's */
} ApuVoice;

typedef struct {
    ApuVoice voice[4];
    ApuVoice extra[2]; /* the MMC5's */
    uint8_t level; /* of the sample channel */
    const uint8_t *sample; /* what is left of the one it plays */
    size_t sample_left;
    uint16_t sample_timer, sample_period;
    uint8_t sample_shift, sample_bits;
    unsigned cycle, quarter, quarter_cycle, slot_cycles, fraction;
    float slot;
    float square_mix[31], other_mix[203];
    float taps[APU_TAPS], history[APU_TAPS];
    unsigned at, slots;
    float high_in[2], high_out[2], low;
} Apu;

void apu_init(Apu *apu);
void apu_write(Apu *apu, int reg, uint8_t value); /* registers 0-15, from $4000; 16-23 are $5000-$5007 */
void apu_sample(Apu *apu, const uint8_t *data, size_t size, int rate); /* plays it once, at one of 16 speeds */

/* The sound of one game step, a sixtieth of a second. */
void apu_run(Apu *apu, float out[APU_STEP_SAMPLES]);
