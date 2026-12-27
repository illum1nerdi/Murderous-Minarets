#include "audio.h"

/* How much sound waits to be played: enough to ride out an uneven step. */
enum { WAITING = APU_STEP_SAMPLES * 3, TOO_MUCH = APU_STEP_SAMPLES * 10 };

/* The console's own level is low; its loudest moments stay within bounds at this. */
#define LOUDNESS 2.0f

bool audio_open(Audio *a) {
    apu_init(&a->apu);
    const SDL_AudioSpec spec = { SDL_AUDIO_F32, 1, APU_RATE };
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    a->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (!a->stream) return false;
    static const float silence[WAITING];
    SDL_PutAudioStreamData(a->stream, silence, sizeof silence);
    SDL_SetAudioStreamGain(a->stream, LOUDNESS);
    SDL_ResumeAudioStreamDevice(a->stream);
    return true;
}

void audio_close(Audio *a) {
    SDL_DestroyAudioStream(a->stream);
    a->stream = NULL;
}

void audio_step(Audio *a, const Sound *s) {
    float samples[APU_STEP_SAMPLES];
    for (int i = 0; i < SOUND_REGISTERS; i++)
        if (s->written >> i & 1) apu_write(&a->apu, i, s->reg[i]);
    if (s->level_written) a->apu.level = s->level & 0x7F;
    apu_run(&a->apu, samples);
    if (!a->stream) return;
    /* The sound card's clock and the game's differ a little, so the speed gives way a little. */
    const int waiting = SDL_GetAudioStreamQueued(a->stream) / (int)sizeof(float);
    if (waiting > TOO_MUCH) return;
    const float off = (float)(waiting - WAITING) / WAITING;
    SDL_SetAudioStreamFrequencyRatio(a->stream, 1 + 0.004f * SDL_clamp(off, -1.0f, 1.0f));
    SDL_PutAudioStreamData(a->stream, samples, sizeof samples);
}
