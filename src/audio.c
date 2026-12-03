#include    "audio.h"
#include    "SDL.h"
#include    <math.h>
#include    <string.h>

#define     SAMPLE_RATE     22050
#define     TWO_PI          6.28318530717958647692f
#define     MAX_VOICES      8

typedef struct {

    int         active;
    AudioWave   wave;
    float       phase;
    float       freq_start;
    float       freq_end;
    float       volume;
    int         total_samples;
    int         rem_samples;
    unsigned int noise_state;

} AudioVoice;

static AudioVoice   g_voices[MAX_VOICES];
static int          g_ready = 0;

static float sample_voice(AudioVoice *v) {

    float   t;
    float   freq;
    float   env;
    float   s;

    t    = 1.0f - ((float)v -> rem_samples / (float)v -> total_samples);
    freq = v -> freq_start + ((v -> freq_end - v -> freq_start) * t);
    env  = (float)v -> rem_samples / (float)v -> total_samples;
    s    = 0.0f;

    if (v -> wave == AUDIO_WAVE_SINE) {

        s = (float)sin((double)v -> phase);

    } else if (v -> wave == AUDIO_WAVE_SQUARE) {

        s = (v -> phase < (TWO_PI * 0.5f)) ? 0.8f : -0.8f;

    } else if (v -> wave == AUDIO_WAVE_SAW) {

        s = ((v -> phase / TWO_PI) * 2.0f) - 1.0f;

    } else {

        v -> noise_state = (v -> noise_state * 1664525u) + 1013904223u;
        s = ((float)((v -> noise_state >> 16) & 0xFFFFu) / 32768.0f) - 1.0f;

    }

    v -> phase += (TWO_PI * freq) / (float)SAMPLE_RATE;

    while (v -> phase >= TWO_PI) { v -> phase -= TWO_PI; }

    --v -> rem_samples;

    if (v -> rem_samples <= 0) { v -> active = 0; }

    return s * env * v -> volume;

}

static void audio_cb(void *userdata, Uint8 *stream, int len) {

    Sint16     *out;
    int         count;
    int         i;
    int         v;

    (void)userdata;

    out   = (Sint16 *)stream;
    count = len / 2;

    for (i = 0; i < count; ++i) {

        float   mix = 0.0f;
        int     val;

        for (v = 0; v < MAX_VOICES; ++v) {

            if (g_voices[v].active) { mix += sample_voice(&g_voices[v]); }

        }

        if (mix >  1.0f) { mix =  1.0f; }
        if (mix < -1.0f) { mix = -1.0f; }

        val    = (int)(mix * 7000.0f);
        out[i] = (Sint16)val;

    }

}

int audio_init(void) {

    SDL_AudioSpec   want;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) { return 0; }

    memset(g_voices, 0, sizeof(g_voices));
    memset(&want, 0, sizeof(want));

    want.freq     = SAMPLE_RATE;
    want.format   = AUDIO_S16SYS;
    want.channels = 1;
    want.samples  = 512;
    want.callback = audio_cb;

    if (SDL_OpenAudio(&want, NULL) < 0) { return 0; }

    g_ready = 1;
    SDL_PauseAudio(0);

    return 1;

}

void audio_shutdown(void) {

    if (!g_ready) { return; }

    SDL_CloseAudio();
    g_ready = 0;

}

void audio_play_sfx(AudioWave wave,
                    float freq_start,
                    float freq_end,
                    int ms,
                    float volume) {

    int     i;
    int     slot;
    int     samples;

    if (!g_ready || ms <= 0) { return; }

    samples = (SAMPLE_RATE * ms) / 1000;

    if (samples < 1) { samples = 1; }

    if (volume < 0.0f) { volume = 0.0f; }
    if (volume > 1.0f) { volume = 1.0f; }

    SDL_LockAudio();

    slot = 0;

    for (i = 0; i < MAX_VOICES; ++i) {

        if (!g_voices[i].active) {

            slot = i;
            break;

        }

        if (g_voices[i].rem_samples < g_voices[slot].rem_samples) { slot = i; }

    }

    g_voices[slot].active        = 1;
    g_voices[slot].wave          = wave;
    g_voices[slot].phase         = 0.0f;
    g_voices[slot].freq_start    = freq_start;
    g_voices[slot].freq_end      = freq_end;
    g_voices[slot].volume        = volume;
    g_voices[slot].total_samples = samples;
    g_voices[slot].rem_samples   = samples;
    g_voices[slot].noise_state   = 0x12345678u ^ (unsigned int)(samples * 131);

    SDL_UnlockAudio();

}

void audio_play_beep(float freq_hz, int ms) {

    audio_play_sfx(AUDIO_WAVE_SINE, freq_hz, freq_hz, ms, 0.7f);

}
