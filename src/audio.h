#ifndef     AUDIO_H
#define     AUDIO_H

typedef enum {

    AUDIO_WAVE_SINE = 0,
    AUDIO_WAVE_SQUARE,
    AUDIO_WAVE_SAW,
    AUDIO_WAVE_NOISE

} AudioWave;

int     audio_init(void);
void    audio_shutdown(void);
void    audio_play_beep(float freq_hz, int ms);
void    audio_play_sfx(AudioWave wave,
                       float freq_start,
                       float freq_end,
                       int ms,
                       float volume);

#endif
