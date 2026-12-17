#include "favorite_playlist_state.h"

#include "hal/storage.h"

static bool named_favorites(const char *name)
{
    uint32_t index = 0;
    while (name[index] == FAVORITE_PLAYLIST_NAME[index] && FAVORITE_PLAYLIST_NAME[index] != '\0') {
        index++;
    }
    return name[index] == FAVORITE_PLAYLIST_NAME[index];
}

static bool is_favorites(const Library *library, uint32_t playlist, LibraryGroup *group)
{
    char name[sizeof FAVORITE_PLAYLIST_NAME + 1];
    return library_read_group(library, LIBRARY_PLAYLISTS, playlist, group) &&
           library_read_string(library, group->name, name, sizeof name) && named_favorites(name);
}

static bool copy_indexed(const Library *library)
{
    uint32_t count = library_count(library, LIBRARY_PLAYLISTS);
    LibraryGroup group;
    favorite_playlist_state.extra.playlist = (uint16_t)count;
    for (uint32_t playlist = 0; playlist < count; playlist++) {
        if (is_favorites(library, playlist, &group)) {
            favorite_playlist_state.extra.playlist = (uint16_t)playlist;
            for (uint16_t link = 0; link < group.link_count; link++) {
                uint16_t track = 0;
                library_read_index(library, LIBRARY_LINKS, group.first_link + link, &track);
                favorite_playlist_add_track(track);
            }
            return group.link_count <= LIBRARY_EXTRA_CAPACITY;
        }
    }
    return true;
}

void favorite_playlist_attach(Library *library)
{
    FavoritePlaylistAdded added;
    favorite_playlist_state.extra.name = FAVORITE_PLAYLIST_NAME;
    favorite_playlist_state.extra.count = 0;
    library->extra = NULL;
    if (!copy_indexed(library)) {
        return;
    }
    favorite_playlist_state.indexed = favorite_playlist_state.extra.count;
    HalFile file;
    bool read = hal_file_open(&file, FAVORITE_ADDED_PATH);
    if (read) {
        read = file.size >= sizeof added && hal_file_read(file, 0, &added, sizeof added);
        hal_file_close(&file);
    }
    if (read && added.fingerprint == library_fingerprint(library) &&
        added.count <= LIBRARY_EXTRA_CAPACITY) {
        for (uint16_t index = 0; index < added.count; index++) {
            if (added.tracks[index] < library_count(library, LIBRARY_TRACKS)) {
                favorite_playlist_add_track(added.tracks[index]);
            }
        }
    }
    library->extra = &favorite_playlist_state.extra;
}
