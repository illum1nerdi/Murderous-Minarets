/* Plays the game's sound on the computer's speakers. */
#pragma once
#include "apu.h"
#include "game/sound.h"

#include <SDL3/SDL.h>

typedef struct {
    SDL_AudioStream *stream; /* NULL without a sound card; the game goes on silently */
    Apu apu;
} Audio;

bool audio_open(Audio *audio);
void audio_close(Audio *audio);

/* Sends what the sound player wrote this step, and the sound of the step. Muted it does the
 * same work, but nothing is heard. */
void audio_step(Audio *audio, const Sound *sound, bool mute);
