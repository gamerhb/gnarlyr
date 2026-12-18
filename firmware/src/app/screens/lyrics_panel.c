#include "lyrics_panel.h"

#include <string.h>

#include "core/drive_path.h"
#include "core/utf8.h"
#include "devanagari_clusters.h"
#include "hal/storage.h"
#include "hal/system.h"

static bool devanagari_installed(void)
{
    static const char path[] =
        DRIVE_PATH_INTERNAL_ROOT "/" FIRMWARE_DATA_DIRECTORY "/fonts/extra.font";
    HalFile file;
    if (!hal_file_open(&file, path)) {
        return false;
    }
    static const char signature[] = {'D', 'V', 'G', '1'};
    char marker[4];
    bool ready = file.size >= 512 && hal_file_read(file, 400, marker, sizeof marker) &&
                 memcmp(marker, signature, sizeof marker) == 0;
    hal_file_close(&file);
    hal_audio_service();
    return ready;
}

static int dev_base(uint32_t codepoint)
{
    if (codepoint >= 0x0905 && codepoint <= 0x0939) {
        return (int)codepoint - 0x0905;
    }
    return codepoint >= 0x0958 && codepoint <= 0x095f ? (int)codepoint - 0x0958 + 53 : -1;
}

static uint32_t dev_nukta(uint32_t base)
{
    static const uint16_t bases[] = {0x0915, 0x0916, 0x0917, 0x091c,
                                     0x0921, 0x0922, 0x092b, 0x092f};
    for (unsigned i = 0; i < sizeof bases / sizeof bases[0]; ++i) {
        if (base == bases[i]) {
            return 0x0958 + i;
        }
    }
    if (base == 0x0930 || base == 0x0933) {
        return base + 1;
    }
    return base;
}

static uint32_t dev_slot(unsigned slot)
{
    if (slot < 2816) {
        return 0xe300 + slot;
    }
    slot -= 2816;
    return slot < 1984 ? 0xef00 + slot : 0xf700 + slot - 1984;
}

static char *dev_encode(char *out, uint32_t cp)
{
    *out++ = (char)(0xe0 | (cp >> 12));
    *out++ = (char)(0x80 | ((cp >> 6) & 63));
    *out++ = (char)(0x80 | (cp & 63));
    return out;
}

void lyrics_shape_devanagari(char *text)
{
    const char *cursor = text;
    char *out = text;
    while (*cursor) {
        const char *start = cursor;
        uint32_t cp = utf8_next(&cursor);
        int base = dev_base(cp);
        if (base < 0) {
            size_t bytes = (size_t)(cursor - start);
            memmove(out, start, bytes);
            out += bytes;
            continue;
        }
        const char *peek = cursor;
        uint32_t mark = utf8_next(&peek);
        if (mark == 0x093c && dev_nukta(cp) != cp) {
            cp = dev_nukta(cp);
            base = dev_base(cp);
            cursor = peek;
            mark = utf8_next(&peek);
        }
        int pair = -1;
        if (mark == 0x094d) {
            const char *next = peek;
            uint32_t second = utf8_next(&next);
            for (int i = 0; i < DEV_PAIR_COUNT; ++i) {
                if (cp == 0x900u + DEV_PAIRS[i][0] &&
                    second == 0x900u + DEV_PAIRS[i][1]) {
                    pair = i;
                    cursor = next;
                    peek = cursor;
                    mark = utf8_next(&peek);
                    break;
                }
            }
        }
        unsigned matra = 0;
        for (unsigned i = 1; i < DEV_MATRA_COUNT; ++i) {
            if (mark == DEV_MATRAS[i]) {
                matra = i;
                cursor = peek;
                mark = utf8_next(&peek);
                break;
            }
        }
        unsigned suffix = mark == 0x0902 ? 1 : mark == 0x0901 ? 2 : mark == 0x0903 ? 3 : 0;
        if (pair >= 0 && suffix > 1) {
            suffix = 0;
        }
        if (suffix != 0) {
            cursor = peek;
        }
        if (pair >= 0) {
            unsigned slot = DEV_BASE_COUNT * DEV_MATRA_COUNT * 4 +
                            ((unsigned)pair * DEV_MATRA_COUNT + matra) * 2 + suffix;
            cp = dev_slot(slot);
        } else if (matra != 0 || suffix != 0) {
            cp = dev_slot(((unsigned)base * DEV_MATRA_COUNT + matra) * 4 + suffix);
        }
        out = dev_encode(out, cp);
    }
    *out = '\0';
}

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
        !library_read_string(library, record.path, panel->path + 1, sizeof panel->path - 1)) {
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
    panel->devanagari = panel->ready && devanagari_installed();
}

static void cache_lines(LyricsPanel *panel, int center, bool timed)
{
    for (int index = 0; index < LYRICS_VISIBLE_LINES; index++) {
        panel->lines[index][0] = '\0';
    }
    panel->outer[0][0] = panel->outer[1][0] = '\0';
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
    for (int index = 0; index < 2 && panel->ready; ++index) {
        int line = center + (index == 0 ? -2 : 2);
        if (line >= 0 && line < panel->index.count) {
            panel->ready = lyrics_text((ByteSource){read_lyrics, &file},
                                       &panel->index.lines[line], panel->outer[index],
                                       LYRICS_LINE_BYTES);
        }
    }
    hal_file_close(&file);
    if (panel->ready && panel->devanagari) {
        for (int index = 0; index < LYRICS_VISIBLE_LINES; ++index) {
            lyrics_shape_devanagari(panel->lines[index]);
        }
        lyrics_shape_devanagari(panel->outer[0]);
        lyrics_shape_devanagari(panel->outer[1]);
    }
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
    position =
        UINT32_MAX - position < panel->cue_start_ms ? UINT32_MAX : position + panel->cue_start_ms;
    int current = lyrics_current(&panel->index, position);
    int center = (current < 0 ? 0 : current) + panel->scroll;
    center = center < 0 ? 0 : center >= panel->index.count ? panel->index.count - 1 : center;
    if (center != panel->center || panel->timed != (current == center)) {
        cache_lines(panel, center, current == center);
    }
}
