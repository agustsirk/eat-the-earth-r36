#include "game.h"
#include <math.h>
#include <string.h>

#define AUDIO_RATE 22050
#define MAX_VOICES 8

typedef struct {
    bool active;
    int type;       /* 0=chomp, 1=tone, 2=chord */
    float phase;
    float freq;
    float freq_end;
    float time;
    float dur;
    float amp;
    uint32_t rng;
} Voice;

static SDL_AudioDeviceID g_audio_dev = 0;
static Voice g_voices[MAX_VOICES];

static void audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    int16_t *out = (int16_t *)stream;
    int samples = len / (int)sizeof(int16_t);
    const float inv_rate = 1.0f / (float)AUDIO_RATE;

    for (int i = 0; i < samples; i++) {
        float mix = 0.0f;
        for (int v = 0; v < MAX_VOICES; v++) {
            Voice *vc = &g_voices[v];
            if (!vc->active) continue;

            float t = vc->time / vc->dur;
            if (t >= 1.0f) {
                vc->active = false;
                continue;
            }
            float env = (1.0f - t) * (1.0f - t);
            float f = vc->freq + (vc->freq_end - vc->freq) * t;
            vc->phase += f * inv_rate;
            if (vc->phase >= 1.0f) vc->phase -= 1.0f;

            float s = 0.0f;
            if (vc->type == 0) {
                /* Juicy cake crunch + soft squishy pop */
                vc->rng = vc->rng * 1664525u + 1013904223u;
                float noise = ((int32_t)(vc->rng >> 16) / 32768.0f) - 1.0f;
                float pop = sinf(vc->phase * 6.2831853f);
                s = (noise * 0.45f + pop * 0.55f) * env * vc->amp;
            } else if (vc->type == 1) {
                /* Crisp retro square/triangle blip */
                float sq = (vc->phase < 0.5f) ? 1.0f : -1.0f;
                float tri = 4.0f * fabsf(vc->phase - 0.5f) - 1.0f;
                s = (sq * 0.35f + tri * 0.65f) * env * vc->amp;
            } else {
                /* Harmonic bell / fanfare tone */
                float p1 = sinf(vc->phase * 6.2831853f);
                float p2 = sinf(vc->phase * 12.5663706f) * 0.4f;
                s = (p1 + p2) * env * vc->amp;
            }
            mix += s;
            vc->time += inv_rate;
        }
        if (mix > 0.9f) mix = 0.9f;
        if (mix < -0.9f) mix = -0.9f;
        out[i] = (int16_t)(mix * 28000.0f);
    }
}

static void spawn_voice(int type, float freq, float freq_end, float dur, float amp) {
    if (!g_audio_dev) return;
    SDL_LockAudioDevice(g_audio_dev);
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!g_voices[i].active) {
            g_voices[i].active = true;
            g_voices[i].type = type;
            g_voices[i].phase = 0.0f;
            g_voices[i].freq = freq;
            g_voices[i].freq_end = freq_end;
            g_voices[i].time = 0.0f;
            g_voices[i].dur = dur;
            g_voices[i].amp = amp;
            g_voices[i].rng = (uint32_t)(SDL_GetTicks() * 2654435761u + (uint32_t)i * 7919u);
            break;
        }
    }
    SDL_UnlockAudioDevice(g_audio_dev);
}

void audio_init(void) {
    memset(g_voices, 0, sizeof(g_voices));
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq = AUDIO_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = audio_callback;
    g_audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_audio_dev) {
        SDL_PauseAudioDevice(g_audio_dev, 0);
    }
}

void audio_shutdown(void) {
    if (g_audio_dev) {
        SDL_CloseAudioDevice(g_audio_dev);
        g_audio_dev = 0;
    }
}

void audio_play_chomp(int flavor_idx) {
    float pitch = 190.0f + (flavor_idx % 7) * 28.0f;
    spawn_voice(0, pitch, pitch * 0.45f, 0.13f, 0.35f);
}

void audio_play_unlock(void) {
    spawn_voice(2, 523.25f, 659.25f, 0.18f, 0.30f);
    spawn_voice(2, 783.99f, 1046.5f, 0.32f, 0.28f);
}

void audio_play_flavor(void) {
    spawn_voice(2, 587.33f, 880.0f, 0.24f, 0.28f);
}

void audio_play_ui(bool confirm) {
    if (confirm) spawn_voice(1, 440.0f, 660.0f, 0.08f, 0.20f);
    else         spawn_voice(1, 330.0f, 260.0f, 0.07f, 0.18f);
}

void audio_play_alien(void) {
    spawn_voice(1, 240.0f, 620.0f, 0.16f, 0.22f);
    spawn_voice(1, 520.0f, 290.0f, 0.22f, 0.18f);
}

void audio_play_victory(void) {
    spawn_voice(2, 523.25f, 523.25f, 0.45f, 0.25f);
    spawn_voice(2, 659.25f, 659.25f, 0.55f, 0.25f);
    spawn_voice(2, 783.99f, 1046.5f, 0.75f, 0.30f);
}
