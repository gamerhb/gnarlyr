#include "lyrics_panel.h"

#include "hal/storage.h"
#include "hal/system.h"

static bool read_lyrics(void *context, uint32_t offset, void *bytes, uint32_t length)
{
    const HalFile *file = context;
    bool read = hal_file_read(*file, offset, bytes, length);
    hal_audio_service();
    hal_system_keep_alive();
    return read;
}

static bool sidecar_path(LyricsPanel *panel, const Library *library, uint16_t track)
{
    LibraryTrack record;
    panel->path[0] = '/';
    if (!library_read_track(library, track, &record) ||
        !library_read_string(library, record.path, panel->path + 1,
                             sizeof panel->path - 1)) {
        return false;
    }
    size_t end = 0;
    size_t dot = 0;
    while (panel->path[end] != '\0') {
        dot = panel->path[end] == '/' ? 0 : panel->path[end] == '.' ? end : dot;
        end++;
    }
    end = dot != 0 ? dot : end;
    if (end + 5 > sizeof panel->path) {
        return false;
    }
    static const char EXTENSION[] = ".lrc";
    for (size_t index = 0; index < sizeof EXTENSION; index++) {
        panel->path[end + index] = EXTENSION[index];
    }
    panel->cue_start_ms = record.start_ms;
    return true;
}

static bool open_sidecar(LyricsPanel *panel, HalFile *file)
{
    if (hal_file_open(file, panel->path)) {
        return true;
    }
    size_t length = 0;
    while (panel->path[length] != '\0') {
        length++;
    }
    if (length < 4) {
        return false;
    }
    panel->path[length - 3] = 'L';
    panel->path[length - 2] = 'R';
    panel->path[length - 1] = 'C';
    return hal_file_open(file, panel->path);
}

static void load(LyricsPanel *panel, const Library *library, uint32_t token, PlayerStatus status)
{
    lyrics_panel_reset(panel);
    panel->known = true;
    panel->track = status.track;
    panel->token = token;
    panel->scroll = 0;
    HalFile file;
    if (!status.has_track || library == NULL || !sidecar_path(panel, library, status.track) ||
        !open_sidecar(panel, &file)) {
        return;
    }
    panel->ready = lyrics_parse(&panel->index, (ByteSource){read_lyrics, &file}, file.size);
    hal_file_close(&file);
}

static void cache_lines(LyricsPanel *panel, int center, bool timed)
{
    for (int index = 0; index < LYRICS_VISIBLE_LINES; index++) {
        panel->lines[index][0] = '\0';
    }
    panel->center = center;
    panel->timed = timed;
    HalFile file;
    if (!open_sidecar(panel, &file)) {
        panel->ready = false;
        return;
    }
    for (int index = 0; index < LYRICS_VISIBLE_LINES; index++) {
        int line = center + index - 1;
        if (line >= 0 && line < panel->index.count) {
            if (!lyrics_text((ByteSource){read_lyrics, &file}, &panel->index.lines[line],
                             panel->lines[index], LYRICS_LINE_BYTES)) {
                panel->ready = false;
                break;
            }
        }
    }
    hal_file_close(&file);
}

void lyrics_panel_reset(LyricsPanel *panel)
{
    *panel = (LyricsPanel){.center = -2};
}

void lyrics_panel_follow(LyricsPanel *panel, const Library *library, uint32_t token,
                         PlayerStatus status)
{
    if (!panel->known || panel->track != status.track || panel->token != token ||
        panel->has_track != status.has_track) {
        load(panel, library, token, status);
        panel->has_track = status.has_track;
    }
    if (!panel->ready || panel->index.count == 0) {
        return;
    }
    uint32_t position = status.position_ms;
    position = UINT32_MAX - position < panel->cue_start_ms ? UINT32_MAX
                                                           : position + panel->cue_start_ms;
    int current = lyrics_current(&panel->index, position);
    int center = (current < 0 ? 0 : current) + panel->scroll;
    center = center < 0 ? 0 : center >= panel->index.count ? panel->index.count - 1 : center;
    if (center != panel->center || panel->timed != (current == center)) {
        cache_lines(panel, center, current == center);
    }
}
