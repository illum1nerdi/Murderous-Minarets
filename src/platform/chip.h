/* Brings what the sound player says in a step to the imitated chips. */
#pragma once
#include "apu.h"
#include "game/sound.h"

static inline void chip_write(Apu *apu, const Sound *sound) {
    for (int i = 0; i < SOUND_REGISTERS; i++)
        if (sound->written >> i & 1) apu_write(apu, i, sound->reg[i]);
    if (sound->level_written) apu->level = sound->level & 0x7F;
    if (sound->sample.data) apu_sample(apu, sound->sample.data, sound->sample.size, sound->sample.rate);
}
