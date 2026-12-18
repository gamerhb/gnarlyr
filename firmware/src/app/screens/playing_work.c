#include "playing_work.h"

PlayingModuleWork playing_module_work;

bool playing_work_claim_shuffle(void)
{
    bool fresh = playing_module_work.owner != PLAYING_WORK_SHUFFLE;
    playing_module_work.owner = PLAYING_WORK_SHUFFLE;
    return fresh;
}

PlayingStyleWork *playing_work_styles(void)
{
    PlayingStyleWork *styles = &playing_module_work.as.styles;
    if (playing_module_work.owner != PLAYING_WORK_STYLES) {
        playing_module_work.owner = PLAYING_WORK_STYLES;
        styles->meter = (MeterState){.frame = UINT32_MAX};
    }
    return styles;
}

#if !defined(ECHO_DEVICE_MODULE) || defined(ECHO_LYRIC_MODULE)
_Static_assert(sizeof(LyricVisualWork) <= 6144, "Bound combined lyric/visual scratch");

LyricsPanel *playing_work_lyrics(void)
{
    return &playing_work_lyric_visual()->lyrics;
}

const LyricsPanel *playing_work_current_lyrics(void)
{
    const LyricVisualWork *work = playing_work_current_visual();
    return work != NULL ? &work->lyrics : NULL;
}

LyricVisualWork *playing_work_lyric_visual(void)
{
    LyricVisualWork *work = &playing_module_work.as.lyric_visual;
    if (playing_module_work.owner != PLAYING_WORK_LYRICS) {
        playing_module_work.owner = PLAYING_WORK_LYRICS;
        lyrics_panel_reset(&work->lyrics);
        work->active = false;
        work->motion_center = -2;
        work->motion_token = 0;
        work->motion_phase = 3;
        work->energy = 0;
        for (unsigned i = 0; i < AUDIO_VISUAL_BANDS; ++i) {
            work->bands[i] = 0;
        }
        for (unsigned i = 0; i < AUDIO_VISUAL_WAVE_POINTS; ++i) {
            work->wave[i] = 0;
            work->stereo[0][i] = work->stereo[1][i] = 0;
        }
    }
    return work;
}

const LyricVisualWork *playing_work_current_visual(void)
{
    return playing_module_work.owner == PLAYING_WORK_LYRICS ? &playing_module_work.as.lyric_visual
                                                            : NULL;
}
#else
_Static_assert(sizeof(PlayingModuleWork) <= 4612, "Preserve legacy playing scratch budget");
#endif
