#include "artist_album.h"
#include "browse_sections.h"
#include "modules/modules.h"

static void bind(AppScreens *screens)
{
    (void)screens;
}

const PlayingModuleEntry LYRIC_MODULE_ENTRY = {
    .module = SCREEN_MODULE_ENTRY(SCREEN_MODULE_LYRIC, bind),
    .section = browse_sections_at,
    .sections = browse_sections_range,
    .now_playing_attach = now_playing_screen_attach_lyrics,
    .wire_boot = wire_boot_fade,
    .only_album = artist_album_only,
    .song_actions = browse_pool_song_actions};
