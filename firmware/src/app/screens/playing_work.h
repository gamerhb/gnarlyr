#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/audio_visual.h"
#include "gfx/canvas.h"
#include "lyrics_panel.h"
#include "settings/settings.h"

enum {
    PLAYING_SHUFFLE_SIZE = 48,
    PLAYING_NEON_PIXELS = 1024
};

typedef enum PlayingWorkOwner {
    PLAYING_WORK_NONE,
    PLAYING_WORK_SHUFFLE,
    PLAYING_WORK_STYLES,
    PLAYING_WORK_LYRICS
} PlayingWorkOwner;

typedef struct MeterState {
    AudioVisualNeedle needles[2];
    uint8_t shown[2];
    uint8_t pulse;
    uint32_t peak_until[2];
    uint8_t bars[AUDIO_VISUAL_BANDS];
    uint8_t caps[AUDIO_VISUAL_BANDS];
    uint32_t cap_until[AUDIO_VISUAL_BANDS];
    uint32_t frame;
    uint32_t updated_ms;
    uint32_t text_changed_ms;
    uint32_t look;
    uint16_t track;
    NowPlayingStyle style;
    bool active;
    bool repaint;
} MeterState;

typedef struct PlayingStyleWork {
    MeterState meter;
    union {
        AudioVisualWork audio;
        Color pixels[PLAYING_NEON_PIXELS];
    } neon;
} PlayingStyleWork;

typedef struct LyricVisualWork {
    LyricsPanel lyrics;
    AudioVisualWork fft;
    uint8_t bands[AUDIO_VISUAL_BANDS];
    int16_t wave[AUDIO_VISUAL_WAVE_POINTS];
    int16_t stereo[2][AUDIO_VISUAL_WAVE_POINTS];
    uint32_t token;
    uint32_t updated_ms;
    uint32_t motion_token;
    uint32_t motion_start;
    int motion_center;
    uint8_t motion_phase;
    uint8_t energy;
    uint8_t mode;
    bool active;
} LyricVisualWork;

typedef struct PlayingModuleWork {
    uint8_t owner;
    union {
        Color shuffle[PLAYING_SHUFFLE_SIZE * PLAYING_SHUFFLE_SIZE];
        PlayingStyleWork styles;
#if !defined(ECHO_DEVICE_MODULE) || defined(ECHO_LYRIC_MODULE)
        LyricVisualWork lyric_visual;
#endif
    } as;
} PlayingModuleWork;

extern PlayingModuleWork playing_module_work;

bool playing_work_claim_shuffle(void);
PlayingStyleWork *playing_work_styles(void);
LyricsPanel *playing_work_lyrics(void);
const LyricsPanel *playing_work_current_lyrics(void);
LyricVisualWork *playing_work_lyric_visual(void);
const LyricVisualWork *playing_work_current_visual(void);
