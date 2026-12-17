#include "favorite_playlist_state.h"

#include "core/i18n.h"

const char FAVORITE_PLAYLIST_PATH[] = "/Favorite Tracks.m3u";
const char FAVORITE_ADDED_PATH[] = "/" FIRMWARE_DATA_DIRECTORY "/favorite_added.bin";

const char FAVORITE_PLAYLIST_NAME[] = "Favorite Tracks";

FavoritePlaylistState favorite_playlist_state;

static bool listed(uint16_t track)
{
    for (uint16_t index = 0; index < favorite_playlist_state.extra.count; index++) {
        if (favorite_playlist_state.extra.tracks[index] == track) {
            return true;
        }
    }
    return false;
}

void favorite_playlist_add_track(uint16_t track)
{
    if (!listed(track) && favorite_playlist_state.extra.count < LIBRARY_EXTRA_CAPACITY) {
        favorite_playlist_state.extra.tracks[favorite_playlist_state.extra.count++] = track;
    }
}

bool favorite_playlist_list(const Library *library, uint16_t track, uint16_t *first_added)
{
    if (library->extra != &favorite_playlist_state.extra || listed(track)) {
        return false;
    }
    favorite_playlist_add_track(track);
    *first_added = favorite_playlist_state.indexed;
    return true;
}

const char *favorite_playlist_message(FavoritePlaylistResult result)
{
    static const StringId MESSAGES[] = {STR_FAVORITE_ADDED, STR_FAVORITE_ALREADY,
                                        STR_FAVORITE_FAILED};
    return i18n_text(MESSAGES[result]);
}
