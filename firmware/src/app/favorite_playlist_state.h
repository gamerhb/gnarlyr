#pragma once

#include "favorite_playlist.h"

typedef struct FavoritePlaylistState {
    LibraryExtraPlaylist extra;
    uint16_t indexed;
} FavoritePlaylistState;

enum {
    FAVORITE_PLAYLIST_NAME_BYTES = 16
};

extern const char FAVORITE_PLAYLIST_NAME[FAVORITE_PLAYLIST_NAME_BYTES];
extern FavoritePlaylistState favorite_playlist_state;

void favorite_playlist_add_track(uint16_t track);
