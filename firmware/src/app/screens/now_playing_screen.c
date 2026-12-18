#include "now_playing_screen.h"

#include <stddef.h>
#include <string.h>

#include "app/debug_loop.h"
#include "app_screens.h"
#include "board_layout.h"
#include "cassette_art.h"
#include "cassette_now_playing.h"
#include "core/deadline.h"
#include "core/format.h"
#include "core/i18n.h"
#include "core/string_builder.h"
#include "fonts/fonts.h"
#include "gfx/image.h"
#include "gfx/wireframe.h"
#include "hal/audio.h"
#include "hal/power.h"
#include "home_art.h"
#include "neon_art.h"
#include "playback/spoken.h"
#include "playing_work.h"
#include "settings/settings.h"
#include "ui/footer_hints.h"
#include "ui/header.h"
#include "ui/icons.h"
#include "ui/label.h"
#include "ui/marquee.h"
#include "ui/message_screen.h"

enum {
    MS_PER_SECOND = 1000,
    ART_SPINE = 3,
    ART_SHADOW = 5,
    LINE_GAP = 3,
    TRANSPORT_ICON = 12,
    TRANSPORT_GAP = 6,
    TRANSPORT_RULE = 8,
    TIME_CAPACITY = 16,
    BADGE_SIZE = 40,
    BADGE_ICON_SIZE = 18,
    STATUS_CAPACITY = 64,
    BITRATE_CAPACITY = 24,
    RATE_CAPACITY = 16
};

enum {
    SKIP_TOAST_CAPACITY = 32
};

static const char SEPARATOR[] = " \xC2\xB7 ";

const char *now_playing_codec_name(HalAudioCodec codec)
{
    switch (codec) {
    case HAL_AUDIO_CODEC_FLAC:
        return "FLAC";
    case HAL_AUDIO_CODEC_MP3:
        return "MP3";
    case HAL_AUDIO_CODEC_WAV:
        return "WAV";
    case HAL_AUDIO_CODEC_AAC:
        return "AAC";
    case HAL_AUDIO_CODEC_ALAC:
        return "ALAC";
    case HAL_AUDIO_CODEC_VORBIS:
        return i18n_text(STR_CODEC_VORBIS);
    case HAL_AUDIO_CODEC_AIFF:
        return i18n_text(STR_CODEC_AIFF);
    case HAL_AUDIO_CODEC_DSD:
        return i18n_text(STR_CODEC_DSD);
    case HAL_AUDIO_CODEC_WMA:
        return i18n_text(STR_CODEC_WMA);
    case HAL_AUDIO_CODEC_APE:
        return i18n_text(STR_CODEC_APE);
    case HAL_AUDIO_CODEC_OPUS:
        return i18n_text(STR_CODEC_OPUS);
    case HAL_AUDIO_CODEC_UNKNOWN:
        return "";
    }
    return "";
}

void now_playing_stream_text(HalAudioFormat format, char *buffer, size_t capacity)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    if (format.codec == HAL_AUDIO_CODEC_UNKNOWN || format.sample_rate == 0) {
        return;
    }
    if (format.bits_per_sample > 0) {
        i18n_format_counts(&builder, STR_BIT_DEPTH, format.bits_per_sample, 0);
        string_builder_append(&builder, SEPARATOR);
    }
    char rate[RATE_CAPACITY];
    format_sample_rate(format.sample_rate, rate, sizeof rate);
    string_builder_append(&builder, rate);
}

static void join(StringBuilder *builder, const char *part)
{
    if (part[0] == '\0') {
        return;
    }
    if (builder->length > 0) {
        string_builder_append(builder, SEPARATOR);
    }
    string_builder_append(builder, part);
}

void now_playing_format_text(const PlayerStatus *status, char *buffer, size_t capacity,
                             unsigned parts)
{
    HalAudioFormat format = status->format;
    StringBuilder builder = string_builder_make(buffer, capacity);
    char part[BITRATE_CAPACITY + RATE_CAPACITY];
    if ((parts & NOW_PLAYING_FORMAT_STREAM) != 0) {
        join(&builder, now_playing_codec_name(format.codec));
        now_playing_stream_text(format, part, sizeof part);
        join(&builder, part);
    }
    part[0] = '\0';
    if ((parts & NOW_PLAYING_FORMAT_BITRATE) != 0 && format.codec != HAL_AUDIO_CODEC_UNKNOWN &&
        format.bitrate_kbps > 0) {
        format_bitrate(format.bitrate_kbps, part, sizeof part);
    }
    join(&builder, part);
}

int now_playing_progress_width(uint32_t position_ms, uint32_t duration_ms, int width)
{
    if (duration_ms == 0) {
        return 0;
    }
    if (position_ms >= duration_ms) {
        return width;
    }
    return (int)((uint64_t)position_ms * (uint64_t)width / duration_ms);
}

NowPlayingFeedback now_playing_feedback_for(NowPlayingCommand command, PlayerState after)
{
    switch (command) {
    case NOW_PLAYING_VOLUME_UP:
    case NOW_PLAYING_VOLUME_DOWN:
        return NOW_PLAYING_FEEDBACK_VOLUME;
    case NOW_PLAYING_NEXT:
        return NOW_PLAYING_FEEDBACK_NEXT;
    case NOW_PLAYING_PREVIOUS:
        return NOW_PLAYING_FEEDBACK_PREVIOUS;
    case NOW_PLAYING_TOGGLE_PAUSE:
        return after == PLAYER_PAUSED ? NOW_PLAYING_FEEDBACK_PAUSE : NOW_PLAYING_FEEDBACK_PLAY;
    default:
        return NOW_PLAYING_FEEDBACK_NONE;
    }
}

bool now_playing_feedback_visible(NowPlayingFeedback feedback, uint32_t started_ms, uint32_t now_ms)
{
    if (feedback == NOW_PLAYING_FEEDBACK_NONE) {
        return false;
    }
    uint32_t duration = feedback == NOW_PLAYING_FEEDBACK_VOLUME ? NOW_PLAYING_VOLUME_FEEDBACK_MS
                                                                : NOW_PLAYING_BADGE_MS;
    return !deadline_elapsed(now_ms, started_ms, duration);
}

int now_playing_volume_width(uint8_t volume, int width)
{
    uint8_t level = volume < SETTINGS_VOLUME_MAX ? volume : SETTINGS_VOLUME_MAX;
    return level * width / SETTINGS_VOLUME_MAX;
}

static uint32_t clamp_ms(uint32_t value, uint32_t high)
{
    return value > high ? high : value;
}

uint32_t now_playing_scrub_rate(uint32_t duration_ms, uint32_t held_ms)
{
    if (held_ms >= NOW_PLAYING_SCRUB_FAST_AFTER_MS) {
        return clamp_ms(duration_ms / NOW_PLAYING_SCRUB_FAST_DIVISOR,
                        NOW_PLAYING_SCRUB_FAST_MAX_MS_PER_S);
    }
    return clamp_ms(duration_ms / NOW_PLAYING_SCRUB_DIVISOR, NOW_PLAYING_SCRUB_MAX_MS_PER_S);
}

uint32_t now_playing_scrub_distance(uint32_t duration_ms, uint32_t held_ms)
{
    uint32_t slow_ms = clamp_ms(held_ms, NOW_PLAYING_SCRUB_FAST_AFTER_MS);
    uint64_t moved =
        ((uint64_t)now_playing_scrub_rate(duration_ms, 0) * slow_ms +
         (uint64_t)now_playing_scrub_rate(duration_ms, NOW_PLAYING_SCRUB_FAST_AFTER_MS) *
             (held_ms - slow_ms)) /
        MS_PER_SECOND;
    return moved < duration_ms ? (uint32_t)moved : duration_ms;
}

uint32_t now_playing_scrub_preview(const NowPlayingScrub *scrub, uint32_t now_ms)
{
    uint32_t held_ms = now_ms - scrub->started_ms;
    uint32_t distance =
        clamp_ms(now_playing_scrub_distance(scrub->duration_ms, held_ms > INT32_MAX ? 0 : held_ms),
                 INT32_MAX);
    return now_playing_scrub_target(scrub->base_ms, scrub->duration_ms,
                                    scrub->back ? -(int32_t)distance : (int32_t)distance);
}

static void scrub_begin(NowPlayingScreen *now_playing, bool back)
{
    PlayerStatus status;
    if (!now_playing_scrub_status(now_playing, &status, now_playing->now_ms)) {
        return;
    }
    uint32_t base = now_playing_scrub_target(status.position_ms, status.duration_ms, 0);
    now_playing->scrub = (NowPlayingScrub){.started_ms = now_playing->now_ms,
                                           .base_ms = base,
                                           .target_ms = base,
                                           .shown_ms = base,
                                           .duration_ms = status.duration_ms,
                                           .token = player_token(now_playing->config.player),
                                           .active = true,
                                           .back = back,
                                           .cable = hal_power_cable()};
}

static ScreenAction run_command(NowPlayingScreen *now_playing, NowPlayingCommand command)
{
    switch (command) {
    case NOW_PLAYING_SEEK_FORWARD_START:
    case NOW_PLAYING_SEEK_BACK_START:
        scrub_begin(now_playing, command == NOW_PLAYING_SEEK_BACK_START);
        break;
    case NOW_PLAYING_LEAVE:
        return screen_action_pop();
    case NOW_PLAYING_QUICK_SETTINGS:
        return now_playing->config.quick_settings != NULL
                   ? screen_action_push(now_playing->config.quick_settings)
                   : screen_action_none();
    case NOW_PLAYING_LYRICS:
        return now_playing->config.lyrics != NULL ? screen_action_push(now_playing->config.lyrics)
                                                  : screen_action_none();
    case NOW_PLAYING_HOME:
        return screen_action_pop_to_root();
    default:
        now_playing_player_command(now_playing, command, now_playing->now_ms);
        break;
    }
    return screen_action_none();
}

static void load_texts(NowPlayingScreen *now_playing, uint16_t track_index)
{
    const Library *library = now_playing->config.library;
    LibraryTrack track;
    LibraryAlbum album;
    LibraryGroup artist;
    now_playing->title[0] = '\0';
    now_playing->artist[0] = '\0';
    now_playing->album[0] = '\0';
    if (!library_read_track(library, track_index, &track)) {
        return;
    }
    library_read_string(library, track.title, now_playing->title, NOW_PLAYING_TEXT_CAPACITY);
    if (library_read_group(library, LIBRARY_ARTISTS, track.artist, &artist)) {
        library_read_string(library, artist.name, now_playing->artist, NOW_PLAYING_TEXT_CAPACITY);
    }
    now_playing->album_index = track.album;
    if (library_read_album(library, track.album, &album)) {
        library_read_string(library, album.title, now_playing->album, NOW_PLAYING_TEXT_CAPACITY);
        if (covers_tracks_separate(now_playing->album, album.track_count)) {
            now_playing->album_index = LIBRARY_NONE;
        }
    }
}

static void refresh(NowPlayingScreen *now_playing, uint32_t now_ms)
{
    now_playing->now_ms = now_ms;
    now_playing->status = player_status(now_playing->config.player);
    bool changed = !now_playing->has_text || now_playing->text_track != now_playing->status.track;
    if (now_playing->status.has_track && changed) {
        load_texts(now_playing, now_playing->status.track);
        now_playing->has_text = true;
        now_playing->text_track = now_playing->status.track;
        now_playing->text_changed_ms = now_ms;
    }
}

StringId now_playing_skip_outcome(bool next, PlayerStatus before, PlayerStatus after)
{
    if (before.spoken) {
        return next ? STR_JUMPED_FORWARD : STR_JUMPED_BACK;
    }
    bool moved = after.track != before.track || after.place.number != before.place.number;
    bool restarted = !moved && after.position_ms < before.position_ms;
    if (next) {
        return moved || restarted ? STR_SKIPPED_TO_NEXT : STR_SKIPPED_NOTHING;
    }
    if (moved) {
        return STR_SKIPPED_TO_PREVIOUS;
    }
    return restarted ? STR_SKIPPED_TO_START : STRING_COUNT;
}

static void announce_skip(NowPlayingScreen *now_playing, bool next, PlayerStatus before,
                          uint32_t now_ms)
{
    StringId outcome = now_playing_skip_outcome(next, before, now_playing->status);
    if (outcome == STRING_COUNT) {
        return;
    }
    char text[SKIP_TOAST_CAPACITY];
    StringBuilder builder = string_builder_make(text, sizeof text);
    uint32_t jump_ms = next ? SPOKEN_JUMP_FORWARD_MS : SPOKEN_JUMP_BACK_MS;
    i18n_format_counts(&builder, outcome, jump_ms / MS_PER_SECOND, 0);
    toast_show(now_playing->config.toast, text, now_ms);
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    NowPlayingScreen *now_playing = context;
    now_playing->now_ms = now_ms;
    NowPlayingCommand command = now_playing_command_for(event);
    PlayerStatus before = player_status(now_playing->config.player);
    ScreenAction action = run_command(now_playing, command);
    refresh(now_playing, now_ms);
    NowPlayingFeedback feedback = now_playing_feedback_for(command, now_playing->status.state);
    if (feedback != NOW_PLAYING_FEEDBACK_NONE) {
        now_playing->feedback = feedback;
        now_playing->feedback_started_ms = now_ms;
    }
    bool skip = command == NOW_PLAYING_NEXT || command == NOW_PLAYING_PREVIOUS;
    if (event.chord && skip && now_playing->config.toast != NULL) {
        announce_skip(now_playing, command == NOW_PLAYING_NEXT, before, now_ms);
    }
    return action;
}

static ScreenAction handle_app_key(void *context, KeyEvent event, uint32_t now_ms)
{
    if (event.key != KEY_PLAY || event.gesture != KEY_GESTURE_LONG_PRESS ||
        event.chord != KEY_CHORD_NONE) {
        return handle_key(context, event, now_ms);
    }
    NowPlayingScreen *now_playing = context;
    refresh(now_playing, now_ms);
    if (!now_playing->status.has_track) {
        return screen_action_none();
    }
    AppScreens *screens = (AppScreens *)((char *)now_playing - offsetof(AppScreens, now_playing));
    Screen *actions = browse_pool_song_actions(&screens->browse, now_playing->status.track,
                                               now_playing->title, now_ms);
    return screen_action_push(actions);
}

static NowPlayingStyle style_of(const NowPlayingScreen *now_playing);

static void enter(void *context, uint32_t now_ms)
{
    NowPlayingScreen *now_playing = context;
    now_playing->has_text = false;
    now_playing->destination = NULL;
    now_playing->feedback = NOW_PLAYING_FEEDBACK_NONE;
#if !defined(ECHO_DEVICE_MODULE) || defined(ECHO_LYRIC_MODULE)
    if (settings_now_playing_uses_lyrics(style_of(now_playing))) {
        LyricVisualWork *work = playing_work_lyric_visual();
        lyrics_panel_reset(&work->lyrics);
        work->active = false;
    }
#endif
    refresh(now_playing, now_ms);
}

static bool showing(const NowPlayingScreen *now_playing, NowPlayingFeedback feedback)
{
    return now_playing->feedback == feedback &&
           now_playing_feedback_visible(feedback, now_playing->feedback_started_ms,
                                        now_playing->now_ms);
}

static void load_track_cover(CoverCache *cache, uint16_t track)
{
    if (cache->full_state != COVER_EMPTY && cache->full_album == LIBRARY_NONE &&
        cache->full_track == track) {
        return;
    }
    char path[PLAYER_PATH_CAPACITY];
    LibraryTrack row;
    uint32_t record;
    cache->full_album = LIBRARY_NONE;
    cache->full_track = track;
    cache->full_generation++;
    cache->full_record = 0;
    cache->full_state = COVER_MISSING;
    if (cache->available && library_read_track(cache->library, track, &row) &&
        library_read_string(cache->library, row.path, path, sizeof path) &&
        covers_find(&cache->covers, covers_track_key(path), &record) &&
        covers_read(&cache->covers, record, COVER_FULL, cache->full)) {
        cache->full_record = record;
        cache->full_state = COVER_LOADED;
    }
    debug_loop_event(DEBUG_EVENT_COVER,
                     DEBUG_COVER_FULL |
                         (cache->full_state == COVER_LOADED ? DEBUG_COVER_FOUND : 0u));
}

static void update(void *context, uint32_t now_ms)
{
    NowPlayingScreen *now_playing = context;
    refresh(now_playing, now_ms);
    if (now_playing->scrub.active) {
        now_playing->scrub.target_ms = now_playing_scrub_preview(&now_playing->scrub, now_ms);
    }
    if (!now_playing->config.player->cassette.flip) {
        now_playing->flip_prompted = false;
    } else if (!now_playing->flip_prompted && now_playing->config.flip != NULL) {
        now_playing->flip_prompted = true;
        now_playing->destination = now_playing->config.flip;
    }
#if !defined(ECHO_DEVICE_MODULE) || defined(ECHO_LYRIC_MODULE)
    if (settings_now_playing_uses_lyrics(style_of(now_playing))) {
        LyricsPanel *panel = playing_work_lyrics();
        lyrics_panel_follow(panel, now_playing->config.library,
                            player_token(now_playing->config.player), now_playing->status);
    }
#endif
    if (now_playing->config.covers != NULL && now_playing->status.has_track) {
        if (now_playing->album_index == LIBRARY_NONE) {
            load_track_cover(now_playing->config.covers, now_playing->text_track);
        } else {
            cover_cache_load_full(now_playing->config.covers, now_playing->album_index);
        }
    }
}

static bool current_cover(const NowPlayingScreen *now_playing, Image *image)
{
    const CoverCache *covers = now_playing->config.covers;
    return covers != NULL && now_playing->has_text &&
           (now_playing->album_index != LIBRARY_NONE ||
            covers->full_track == now_playing->text_track) &&
           cover_cache_full(covers, now_playing->album_index, image) == COVER_LOADED;
}

static NowPlayingStyle style_of(const NowPlayingScreen *now_playing)
{
    NowPlayingStyle style = now_playing->config.settings != NULL
                                ? settings_now_playing_style(now_playing->config.settings)
                                : NOW_PLAYING_COVER;
    return settings_now_playing_uses_lyrics(style) && !now_playing->lyric_layout ? NOW_PLAYING_COVER
                                                                                 : style;
}

static bool edge_to_edge(const NowPlayingScreen *now_playing)
{
    NowPlayingStyle style = style_of(now_playing);
    return style == NOW_PLAYING_EDGE_TO_EDGE || style == NOW_PLAYING_IMMERSIVE;
}

static bool styled(const NowPlayingScreen *now_playing)
{
    return settings_now_playing_uses_stage(style_of(now_playing)) &&
           now_playing->config.cassette_draw != NULL;
}

static bool staged(const NowPlayingScreen *now_playing)
{
    NowPlayingStyle style = style_of(now_playing);
    return styled(now_playing) && (style == NOW_PLAYING_VU || style == NOW_PLAYING_SPECTRUM);
}

int now_playing_title_lift(const Theme *theme)
{
    if (!theme_is_portrait(theme)) {
        return 0;
    }
    const char *title = i18n_text(STR_NOW_PLAYING);
    const Font *font = theme->fonts.header;
    int width = theme->metrics.screen_width - 2 * theme->metrics.padding;
    if (text_width(font, title) <= header_title_bounds(theme).width) {
        return 0;
    }
    return label_wrap_count(font, title, width) * font_line_height(font);
}

NowPlayingFrame now_playing_frame(const Theme *theme, bool stage)
{
    return board_now_playing_frame(theme, stage, now_playing_title_lift(theme));
}

static bool previewing(const NowPlayingScreen *now_playing)
{
    const NowPlayingScrub *scrub = &now_playing->scrub;
    return scrub->active && now_playing->config.player != NULL &&
           scrub->token == player_token(now_playing->config.player);
}

static void watch_position(const NowPlayingScreen *now_playing, MarqueeBand band, Rect area)
{
    marquee_watch_area(previewing(now_playing) ? MARQUEE_BAND_TEXT : band, area);
}

static uint32_t shown_position(const NowPlayingScreen *now_playing)
{
    const PlayerStatus *status = &now_playing->status;
    if (previewing(now_playing)) {
        return now_playing_scrub_preview(&now_playing->scrub, now_playing->now_ms);
    }
    return status->state == PLAYER_PLAYING && status->position_ms < status->duration_ms
               ? status->position_ms / MS_PER_SECOND * MS_PER_SECOND
               : status->position_ms;
}

static Rect stage_of(const Theme *theme, Rect art)
{
    int width = theme_is_portrait(theme) ? theme->metrics.screen_width
                                         : art.x + art.width + theme->metrics.padding - ART_SPINE;
    return (Rect){0, art.y - theme->metrics.padding, width,
                  art.height + theme->metrics.padding + ART_SHADOW + 2};
}

static bool touches(const Canvas *canvas, Rect area)
{
    return !rect_is_empty(rect_intersection(canvas->clip, area));
}

static void draw_stage(const NowPlayingScreen *now_playing, Canvas *canvas, bool artwork, Rect art)
{
    const Theme *theme = now_playing->config.theme;
    if (!artwork) {
        home_art_draw_backdrop(canvas, stage_of(theme, art), theme);
    }
    neon_art_frame(canvas, (Rect){art.x - 4, art.y - 4, art.width + 8, art.height + 8},
                   neon_art_ink(theme, theme->colors.accent));
}

enum {
    LARGE_ROW_CHUNK = 4
};

static bool draw_large_cover(const CoverCache *covers, Canvas *canvas, Rect art)
{
    Rect visible = rect_intersection(canvas->clip, art);
    if (rect_is_empty(visible)) {
        return true;
    }
    if (visible.x == art.x && visible.width == COVER_LARGE_SIZE && canvas->bounds.x == art.x &&
        canvas->bounds.width == COVER_LARGE_SIZE) {
        Color *target = canvas->pixels + (visible.y - canvas->bounds.y) * canvas->bounds.width;
        return covers_read_rows(&covers->covers, covers->full_record, (uint32_t)(visible.y - art.y),
                                (uint32_t)visible.height, target);
    }
    Color rows[LARGE_ROW_CHUNK * COVER_LARGE_SIZE];
    int end_y = visible.y + visible.height;
    int offset_x = visible.x - art.x;
    for (int y = visible.y; y < end_y; y += LARGE_ROW_CHUNK) {
        int take = end_y - y < LARGE_ROW_CHUNK ? end_y - y : LARGE_ROW_CHUNK;
        if (!covers_read_rows(&covers->covers, covers->full_record, (uint32_t)(y - art.y),
                              (uint32_t)take, rows)) {
            return false;
        }
        for (int row = 0; row < take; row++) {
            Color *target = canvas->pixels + (y + row - canvas->bounds.y) * canvas->bounds.width +
                            (visible.x - canvas->bounds.x);
            const Color *source = rows + row * COVER_LARGE_SIZE + offset_x;
            for (int col = 0; col < visible.width; col++) {
                target[col] = source[col];
            }
        }
    }
    return true;
}

__attribute__((noinline)) static void draw_cover(const NowPlayingScreen *now_playing,
                                                 Canvas *canvas, bool artwork, Rect art)
{
    Image cover;
    const Theme *theme = now_playing->config.theme;
    bool bleed = edge_to_edge(now_playing);
    if (!bleed) {
        if (theme->horizon) {
            draw_stage(now_playing, canvas, artwork, art);
        }
        canvas_fill_rect(canvas,
                         (Rect){art.x + ART_SHADOW, art.y + ART_SHADOW, art.width, art.height},
                         theme->colors.backdrop_bottom);
        canvas_fill_rect(canvas, (Rect){art.x - ART_SPINE, art.y, ART_SPINE, art.height},
                         theme->colors.accent_alt);
    }
    if (current_cover(now_playing, &cover)) {
        if (bleed) {
            const CoverCache *covers = now_playing->config.covers;
            if (covers != NULL && covers->available &&
                covers->covers.full_size == COVER_LARGE_SIZE && art.width == COVER_LARGE_SIZE &&
                art.height == COVER_LARGE_SIZE && draw_large_cover(covers, canvas, art)) {
                return;
            }
            image_draw_cover_bicubic(canvas, cover, art);
            return;
        }
        Quad square = {art.x, art.width, art.y, art.height, art.y, art.height};
        void (*draw_art)(Canvas *, Image, Quad, QuadLight) =
            art.width > COVER_FULL_SIZE ? image_draw_quad_smooth : image_draw_quad_lit;
        draw_art(canvas, cover, square, (QuadLight){COLOR_LIGHT_FULL, COLOR_LIGHT_FULL});
        return;
    }
    canvas_fill_rect(canvas, art, theme->colors.backdrop_top);
    Rect tape = {art.x + (art.width - CASSETTE_WIDTH) / 2,
                 art.y + (art.height - CASSETTE_HEIGHT) / 2, CASSETTE_WIDTH, CASSETTE_HEIGHT};
    watch_position(now_playing, MARQUEE_BAND_TAPE, tape);
    cassette_art_draw(canvas, tape, theme,
                      (CassetteTape){shown_position(now_playing), now_playing->status.duration_ms,
                                     FIRMWARE_SHORT_NAME});
}

typedef struct ColumnFlow {
    const NowPlayingScreen *screen;
    Canvas *canvas;
    Rect area;
} ColumnFlow;

static void draw_scrolling(const NowPlayingScreen *now_playing, Canvas *canvas, Label label,
                           TextStyle style)
{
    int width = text_width(style.font, label.text);
    if (width <= label.area.width) {
        label_draw(canvas, style, label);
        return;
    }
    MarqueeTiming timing = now_playing->config.theme->marquee;
    uint32_t elapsed = now_playing->now_ms - now_playing->text_changed_ms;
    int offset = marquee_offset_in(timing, width, label.area, elapsed);
    label_draw_scrolling(canvas, style, label, (Marquee){.offset = offset, .gap = timing.gap_px});
}

static void flow_skip(ColumnFlow *flow, int height)
{
    flow->area.y += height + LINE_GAP;
    flow->area.height -= height + LINE_GAP;
}

static void flow_text(ColumnFlow *flow, TextStyle style, const char *text, int lines)
{
    int line = font_line_height(style.font);
    if (text[0] == '\0') {
        return;
    }
    bool still = styled(flow->screen);
    int count = lines > 1 ? label_wrap_count(style.font, text, flow->area.width) : 1;
    int shown = count < lines ? count : lines;
    bool wrap = count > 1 && (count <= lines || still);
    Label label = {{flow->area.x, flow->area.y, flow->area.width, wrap ? line * shown : line},
                   text};
    if (label.area.height > flow->area.height) {
        flow->area.height = -1;
        return;
    }
    if (wrap) {
        label_draw_paragraph(flow->canvas, style, label);
    } else if (still) {
        label_draw(flow->canvas, style, label);
    } else {
        draw_scrolling(flow->screen, flow->canvas, label, style);
    }
    flow_skip(flow, label.area.height);
}

static void draw_names(ColumnFlow *flow)
{
    const NowPlayingScreen *now_playing = flow->screen;
    const Theme *theme = now_playing->config.theme;
    bool portrait = theme_is_portrait(theme);
    bool cassette_full = now_playing->screen.full_screen && !edge_to_edge(now_playing);
    bool large = board_text_size(theme) == TEXT_SIZE_LARGE && !portrait && !cassette_full;
    bool cassette = styled(now_playing) && style_of(now_playing) == NOW_PLAYING_CASSETTE;
    const Font *album = large ? &FONT_INTER_REGULAR_22 : theme->fonts.small;
    flow_text(flow, (TextStyle){theme->fonts.title, theme->colors.text, false}, now_playing->title,
              portrait || edge_to_edge(now_playing) ? 2 : 1);
    const Font *artist = cassette_full ? theme->fonts.small : theme->fonts.body;
    int reserve = flow->area.y + 2 * (font_line_height(artist) + LINE_GAP);
    flow_text(flow, (TextStyle){artist, theme->colors.accent, false}, now_playing->artist,
              cassette ? 1 : 2);
    int spare = reserve - flow->area.y;
    if (staged(now_playing) && !portrait && spare > 0 &&
        flow->area.height - spare >= font_line_height(album)) {
        flow_skip(flow, spare - LINE_GAP);
    }
    flow_text(flow, (TextStyle){album, theme->colors.text_secondary, false}, now_playing->album, 1);
}

static void draw_format(ColumnFlow *flow)
{
    const NowPlayingScreen *now_playing = flow->screen;
    const Theme *theme = now_playing->config.theme;
    TextStyle style = {theme->fonts.small, theme->colors.text_secondary, false};
    char text[STATUS_CAPACITY];
    now_playing_format_text(&now_playing->status, text, sizeof text, NOW_PLAYING_FORMAT_ALL);
    if (text_width(style.font, text) <= flow->area.width) {
        flow_text(flow, style, text, 1);
        return;
    }
    now_playing_format_text(&now_playing->status, text, sizeof text, NOW_PLAYING_FORMAT_STREAM);
    flow_text(flow, style, text, 1);
    now_playing_format_text(&now_playing->status, text, sizeof text, NOW_PLAYING_FORMAT_BITRATE);
    flow_text(flow, style, text, 1);
}

static void draw_column(const NowPlayingScreen *now_playing, Canvas *canvas, Rect column)
{
    ColumnFlow flow = {now_playing, canvas, column};
    draw_names(&flow);
    if (!now_playing->screen.full_screen || edge_to_edge(now_playing)) {
        draw_format(&flow);
    }
}

static void draw_progress(const NowPlayingScreen *now_playing, Canvas *canvas, Rect bar)
{
    const Theme *theme = now_playing->config.theme;
    bool preview = previewing(now_playing);
    bool volume = !preview && showing(now_playing, NOW_PLAYING_FEEDBACK_VOLUME);
    int filled = volume ? now_playing_volume_width(now_playing->status.volume, bar.width)
                        : now_playing_progress_width(shown_position(now_playing),
                                                     now_playing->status.duration_ms, bar.width);
    Color fill = volume ? theme->colors.accent_alt : theme->colors.accent;
    watch_position(now_playing, MARQUEE_BAND_TIME,
                   (Rect){bar.x, bar.y - 3, bar.width, bar.height + 6});
    canvas_fill_rect(canvas, bar, theme->colors.divider);
    canvas_fill_rect(canvas, (Rect){bar.x, bar.y, filled, bar.height}, fill);
    int reach = preview ? 3 : 2;
    int cursor = filled > 1 ? filled - 2 : 0;
    canvas_fill_rect(canvas, (Rect){bar.x + cursor, bar.y - reach, 2, bar.height + 2 * reach},
                     theme->colors.text);
}

static void draw_aligned(Canvas *canvas, TextStyle style, Rect area, const char *text, int share)
{
    int width = text_width(style.font, text);
    Rect place = {area.x + (area.width - width) * share / 2, area.y, width, area.height};
    label_draw(canvas, style, (Label){.area = place, .text = text});
}

static uint32_t whole_seconds_left(uint32_t position_ms, uint32_t duration_ms)
{
    uint32_t position_s = position_ms / MS_PER_SECOND;
    uint32_t duration_s = duration_ms / MS_PER_SECOND;
    return duration_s > position_s ? (duration_s - position_s) * MS_PER_SECOND : 0;
}

static void draw_place(const NowPlayingScreen *now_playing, Canvas *canvas, TextStyle style,
                       Rect area, const char *left, const char *right)
{
    if (now_playing->status.place.total == 0) {
        return;
    }
    char place[TIME_CAPACITY * 2];
    StringBuilder builder = string_builder_make(place, sizeof place);
    i18n_format_counts(&builder, STR_PLACE, now_playing->status.place.number,
                       now_playing->status.place.total);
    int center = text_width(style.font, place);
    int offset = (area.width - center) / 2;
    int pad = now_playing->config.theme->metrics.padding;
    int left_edge = TRANSPORT_ICON + TRANSPORT_GAP + pad + text_width(style.font, left);
    int right_edge = area.width - pad - text_width(style.font, right);
    if (left_edge <= offset && offset + center <= right_edge) {
        label_draw(canvas, style,
                   (Label){.area = {area.x + offset, area.y, center, area.height}, .text = place});
    }
}

static void draw_times(const NowPlayingScreen *now_playing, Canvas *canvas, Rect area)
{
    const Theme *theme = now_playing->config.theme;
    uint32_t position_ms = shown_position(now_playing);
    uint32_t remaining_ms = whole_seconds_left(position_ms, now_playing->status.duration_ms);
    char elapsed[TIME_CAPACITY];
    char remaining[TIME_CAPACITY] = "-";
    format_duration(position_ms, elapsed, sizeof elapsed);
    format_duration(remaining_ms, remaining + 1, sizeof remaining - 1);
    const char *left = elapsed;
    const char *right = remaining;
    bool preview = previewing(now_playing);
    bool volume = !preview && showing(now_playing, NOW_PLAYING_FEEDBACK_VOLUME);
    if (preview) {
        right = i18n_text(STR_SCRUB_PREVIEW);
        marquee_watch(MARQUEE_STEP_MS);
    } else if (volume) {
        left = i18n_text(STR_VOLUME);
        StringBuilder level = string_builder_make(remaining, sizeof remaining);
        string_builder_append_unsigned(&level, now_playing->status.volume);
    }
    TextStyle style = {.font = theme->fonts.small, .color = theme->colors.text_secondary};
    watch_position(now_playing, MARQUEE_BAND_TIME, area);
    if (!preview && !volume) {
        draw_place(now_playing, canvas, style, area, left, right);
    }
    Rect icon = {area.x, area.y + (area.height - TRANSPORT_ICON) / 2, TRANSPORT_ICON,
                 TRANSPORT_ICON};
    IconId state = now_playing->status.state == PLAYER_PAUSED ? ICON_PAUSE : ICON_PLAY;
    icon_draw(canvas, state, icon, (IconInk){theme->colors.accent, theme->colors.accent});
    Rect text = {area.x + TRANSPORT_ICON + TRANSPORT_GAP, area.y,
                 area.width - TRANSPORT_ICON - TRANSPORT_GAP, area.height};
    label_draw(canvas, style, (Label){.area = text, .text = left});
    style.color = preview ? theme->colors.accent : style.color;
    draw_aligned(canvas, style, area, right, 2);
}

static void modes_text(const NowPlayingScreen *now_playing, StringBuilder *builder)
{
    const PlayerStatus *status = &now_playing->status;
    const Settings *settings = now_playing->config.settings;
    if (status->repeat != REPEAT_OFF) {
        join(builder, i18n_text(status->repeat == REPEAT_ONE ? STR_REPEAT_ONE : STR_REPEAT_ALL));
    }
    if (settings != NULL && settings->playback_speed != SETTINGS_SPEED_NORMAL &&
        settings->playback_speed < SETTINGS_SPEED_COUNT) {
        join(builder, i18n_text(SETTINGS_SPEED_LABELS[settings->playback_speed]));
    }
}

static void tape_text(const NowPlayingScreen *now_playing, char *buffer, size_t capacity)
{
    const CassetteState *tape = &now_playing->config.player->cassette;
    StringBuilder side = string_builder_make(buffer, capacity);
    if (tape->flip) {
        string_builder_append(
            &side, i18n_text(tape->side == 0 ? STR_SIDE_A_FINISHED : STR_SIDE_B_FINISHED));
        return;
    }
    char entry[16];
    StringBuilder number = string_builder_make(entry, sizeof entry);
    uint32_t first = tape->side == 0 ? 0 : tape->split;
    string_builder_append_unsigned(&number, now_playing->status.place.number - first);
    i18n_format_text(&side, tape->side == 0 ? STR_TAPE_SIDE_A : STR_TAPE_SIDE_B, entry);
}

static void status_text(const NowPlayingScreen *now_playing, char *buffer, size_t capacity)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    modes_text(now_playing, &builder);
    if (now_playing->config.player != NULL && now_playing->config.player->cassette.active) {
        char tape[STATUS_CAPACITY];
        tape_text(now_playing, tape, sizeof tape);
        join(&builder, tape);
    }
    if (now_playing->status.ab_repeat != 0 ||
        (now_playing->repeat_feedback_ms != 0 &&
         !deadline_elapsed(now_playing->now_ms, now_playing->repeat_feedback_ms,
                           NOW_PLAYING_BADGE_MS))) {
        static const StringId states[] = {STR_AB_OFF, STR_AB_A, STR_AB_LOOP};
        join(&builder, i18n_text(states[now_playing->status.ab_repeat]));
    }
}

static const FooterHint LYRICS_HINT[] = {{FOOTER_KEY_HOLD_MENU, STR_HINT_SHOW_LYRICS}};
static const FooterHints LYRICS_CUE = {
    .items = LYRICS_HINT, .count = 1, .align = FOOTER_ALIGN_START};

static bool lyrics_cued(const NowPlayingScreen *now_playing)
{
    return now_playing->config.lyrics != NULL &&
           (now_playing->config.settings == NULL ||
            (now_playing->config.settings->long_press_action == 0 &&
             settings_button_action(now_playing->config.settings, PLAYBACK_MENU_HOLD) ==
                 BUTTON_ACTION_DEFAULT));
}

static void draw_cue(const NowPlayingScreen *now_playing, Canvas *canvas, Rect area)
{
    const Theme *theme = now_playing->config.theme;
    char modes[STATUS_CAPACITY];
    status_text(now_playing, modes, sizeof modes);
    if (modes[0] == '\0' && lyrics_cued(now_playing)) {
        footer_hints_draw_inline(canvas, theme, area, LYRICS_CUE);
        return;
    }
    TextStyle style = {.font = theme->fonts.small, .color = theme->colors.text_secondary};
    draw_aligned(canvas, style, area, modes, theme_is_portrait(theme) ? 1 : 0);
}

static const uint8_t BADGE_ICONS[] = {
    [NOW_PLAYING_FEEDBACK_NEXT] = ICON_NEXT,
    [NOW_PLAYING_FEEDBACK_PREVIOUS] = ICON_PREVIOUS,
    [NOW_PLAYING_FEEDBACK_PAUSE] = ICON_PAUSE,
    [NOW_PLAYING_FEEDBACK_PLAY] = ICON_PLAY,
};

static Rect centred(Rect art, int size)
{
    return (Rect){art.x + (art.width - size) / 2, art.y + (art.height - size) / 2, size, size};
}

static void draw_badge(const NowPlayingScreen *now_playing, Canvas *canvas, Rect art)
{
    NowPlayingFeedback feedback = now_playing->feedback;
    if (feedback == NOW_PLAYING_FEEDBACK_VOLUME || !showing(now_playing, feedback)) {
        return;
    }
    const Theme *theme = now_playing->config.theme;
    Color ink = theme->colors.text;
    canvas_fill_rect(canvas, centred(art, BADGE_SIZE), theme->colors.background);
    icon_draw(canvas, (IconId)BADGE_ICONS[feedback], centred(art, BADGE_ICON_SIZE),
              (IconInk){ink, ink});
}

static void draw_title(const Theme *theme, Canvas *canvas, int lift)
{
    int padding = theme->metrics.padding;
    Rect area = {padding, theme->metrics.header_height + padding / 2,
                 theme->metrics.screen_width - 2 * padding, lift};
    label_draw_paragraph(canvas, (TextStyle){theme->fonts.header, theme->colors.text, false},
                         (Label){area, i18n_text(STR_NOW_PLAYING)});
}

static void draw_transport(const NowPlayingScreen *now_playing, Canvas *canvas,
                           NowPlayingFrame frame)
{
    const Theme *theme = now_playing->config.theme;
    if (theme_is_portrait(theme)) {
        canvas_fill_rect(
            canvas,
            (Rect){frame.progress.x, frame.progress.y - TRANSPORT_RULE, frame.progress.width, 1},
            theme->colors.divider);
    }
    draw_progress(now_playing, canvas, frame.progress);
    draw_times(now_playing, canvas, frame.times);
    draw_cue(now_playing, canvas, frame.cue);
}

static NowPlayingFrame edge_to_edge_frame(const Theme *theme)
{
    int wide = theme->metrics.screen_width;
    int high = theme->metrics.screen_height;
    int padding = theme->metrics.padding;
    int side = wide < high ? wide : high;
    if (theme_is_portrait(theme)) {
        int width = wide - 2 * padding;
        int column = side + NOW_PLAYING_COLUMN_GAP;
        return (NowPlayingFrame){{0, 0, side, side},
                                 {padding, column, width, high - 92 - column},
                                 {padding, high - 78, width, 3},
                                 {padding, high - 70, width, 20},
                                 {padding, high - 44, width, 44}};
    }
    int column = side + padding;
    int width = wide - column - padding;
    return (NowPlayingFrame){{0, 0, side, side},
                             {column, padding + 2, width, high - 68 - padding},
                             {column, high - 56, width, 3},
                             {column, high - 48, width, 20},
                             {column, high - 24, width, 22}};
}

#if !defined(ECHO_DEVICE_MODULE) || defined(ECHO_LYRIC_MODULE)
LyricVisualizerMode now_playing_lyric_visual_mode(NowPlayingStyle preset, unsigned mode)
{
    if (mode != LYRIC_VISUAL_PRESET && mode < LYRIC_VISUAL_COUNT) {
        return (LyricVisualizerMode)mode;
    }
    if (preset == NOW_PLAYING_STUDIO) {
        return LYRIC_VISUAL_SEGMENTED_BOTH;
    }
    if (preset == NOW_PLAYING_HYBRID || preset == NOW_PLAYING_IMMERSIVE) {
        return LYRIC_VISUAL_BARS;
    }
    return LYRIC_VISUAL_WAVE;
}

static LyricVisualizerMode lyric_visual_mode(const NowPlayingScreen *np)
{
    if (style_of(np) == NOW_PLAYING_IMMERSIVE) {
        unsigned scene = np->config.settings->immersive_scene;
        if (scene == IMMERSIVE_SCENE_OFF) {
            return LYRIC_VISUAL_OFF;
        }
        return scene == IMMERSIVE_SCOPE || scene == IMMERSIVE_MULTI_WAVE ? LYRIC_VISUAL_WAVE
                                                                         : LYRIC_VISUAL_BARS;
    }
    return now_playing_lyric_visual_mode(style_of(np), np->config.settings->lyric_visualizer);
}

static bool lyric_visual_bars(LyricVisualizerMode mode)
{
    return mode == LYRIC_VISUAL_BARS || mode == LYRIC_VISUAL_SEGMENTED ||
           mode == LYRIC_VISUAL_BOTH || mode == LYRIC_VISUAL_SEGMENTED_BOTH;
}

static bool lyric_visual_wave(LyricVisualizerMode mode)
{
    return mode == LYRIC_VISUAL_WAVE || mode == LYRIC_VISUAL_BOTH ||
           mode == LYRIC_VISUAL_SEGMENTED_BOTH;
}
static bool lyric_scope_animate(NowPlayingScreen *np, FrameDiff *diff, bool visible)
{
    (void)diff;
    LyricVisualWork *work = playing_work_lyric_visual();
    LyricVisualizerMode mode = lyric_visual_mode(np);
    bool playing = visible && np->status.has_track && np->status.state == PLAYER_PLAYING;
    bool is_immersive = style_of(np) == NOW_PLAYING_IMMERSIVE;
    bool multi = is_immersive && np->config.settings->immersive_scene == IMMERSIVE_MULTI_WAVE;
    uint8_t mode_key = multi ? LYRIC_VISUAL_COUNT : (uint8_t)mode;
    bool immersive = is_immersive && np->config.settings->immersive_lyrics != IMMERSIVE_LYRICS_OFF;
    bool timed = immersive && work->lyrics.ready && work->lyrics.timed &&
                 np->config.settings->immersive_motion == IMMERSIVE_WARP;
    uint32_t token = player_token(np->config.player);
    bool changed = false;
    if (!playing || !timed) {
        changed = work->motion_phase != 3;
        work->motion_phase = 3;
        work->motion_center = -2;
    } else if (work->motion_token != token || work->motion_center != work->lyrics.center) {
        work->motion_token = token;
        work->motion_center = work->lyrics.center;
        work->motion_start = np->now_ms;
        work->motion_phase = 0;
        changed = true;
    }
    if (playing && timed) {
        unsigned elapsed = np->now_ms - work->motion_start;
        unsigned phase = elapsed < 80 ? 0 : elapsed < 160 ? 1 : elapsed < 240 ? 2 : 3;
        changed |= phase != work->motion_phase;
        work->motion_phase = (uint8_t)phase;
    }
    bool pulse = immersive && np->config.settings->immersive_motion == IMMERSIVE_PULSE;
    if (!playing || (mode == LYRIC_VISUAL_OFF && !pulse)) {
        changed |= work->active;
        work->active = false;
        return visible && changed;
    }
    if (work->active && work->token == token && work->mode == mode_key &&
        np->now_ms - work->updated_ms < AUDIO_VISUAL_FRAME_MS) {
        return changed;
    }
    changed |= !work->active || work->token != token || work->mode != mode_key;
    AudioVisualBuffer buffer = hal_audio_visual_buffer();
    if (lyric_visual_bars(mode) || pulse) {
        AudioVisualLevels levels = audio_visual_measure(&work->fft, buffer, true);
        unsigned sum = 0;
        for (unsigned i = 0; i < AUDIO_VISUAL_BANDS; ++i) {
            changed |= work->bands[i] != levels.band[i];
            work->bands[i] = levels.band[i];
            sum += levels.band[i];
        }
        unsigned energy = sum / AUDIO_VISUAL_BANDS;
        uint8_t next_energy = (uint8_t)((3u * work->energy + energy) / 4u);
        changed |= pulse && next_energy != work->energy;
        work->energy = next_energy;
    }
    if (multi) {
        int16_t stereo[2][AUDIO_VISUAL_WAVE_POINTS];
        audio_visual_stereo_waveform(buffer, stereo[0], stereo[1]);
        changed |= memcmp(stereo, work->stereo, sizeof stereo) != 0;
        memcpy(work->stereo, stereo, sizeof stereo);
        for (unsigned i = 0; i < AUDIO_VISUAL_WAVE_POINTS; ++i) {
            work->wave[i] = (int16_t)(((int)stereo[0][i] + stereo[1][i]) / 2);
        }
    } else if (lyric_visual_wave(mode)) {
        int16_t wave[AUDIO_VISUAL_WAVE_POINTS];
        audio_visual_waveform(buffer, wave);
        changed |= memcmp(wave, work->wave, sizeof wave) != 0;
        memcpy(work->wave, wave, sizeof wave);
    }
    work->mode = mode_key;
    work->token = token;
    work->updated_ms = np->now_ms;
    work->active = true;
    return changed;
}

static void draw_lyric_visual(const NowPlayingScreen *np, Canvas *canvas, Rect area)
{
    if (area.height < 8 || area.width < AUDIO_VISUAL_BANDS * 2 || !touches(canvas, area)) {
        return;
    }
    const Theme *theme = np->config.theme;
    const LyricVisualWork *work = playing_work_current_visual();
    bool active = work != NULL && work->active && work->token == player_token(np->config.player) &&
                  np->status.state == PLAYER_PLAYING;
    LyricVisualizerMode mode = lyric_visual_mode(np);
    active = active && work->mode == mode;
    bool bars = lyric_visual_bars(mode), wave = lyric_visual_wave(mode);
    int bars_height = bars ? (wave ? area.height * 2 / 3 : area.height) : 0;
    int bars_bottom = area.y + bars_height;
    for (int i = 0; bars && i < AUDIO_VISUAL_BANDS; ++i) {
        int left = area.x + i * area.width / AUDIO_VISUAL_BANDS;
        int right = area.x + (i + 1) * area.width / AUDIO_VISUAL_BANDS - 1;
        int height = active ? work->bands[i] * bars_height / 255 : 0;
        if (mode == LYRIC_VISUAL_SEGMENTED || mode == LYRIC_VISUAL_SEGMENTED_BOTH) {
            int step = bars_height >= 30 ? 5 : 3;
            int cells = bars_height / step;
            int lit = active ? (work->bands[i] * cells + 127) / 255 : 0;
            Color dim = color_between(theme->colors.background, theme->colors.accent, 1, 5);
            for (int cell = 0; cell < cells; ++cell) {
                canvas_fill_rect(
                    canvas, (Rect){left, bars_bottom - (cell + 1) * step, right - left, step - 1},
                    cell < lit ? theme->colors.accent : dim);
            }
        } else if (height > 0) {
            canvas_fill_rect(canvas, (Rect){left, bars_bottom - height, right - left, height},
                             theme->colors.accent);
        }
    }
    if (!wave) {
        return;
    }
    int wave_top = bars ? bars_bottom + 2 : area.y;
    int wave_height = area.y + area.height - wave_top;
    if (wave_height < 2) {
        return;
    }
    int mid = wave_top + wave_height / 2;
    int amplitude = (wave_height - 1) / 2;
    int previous_x = area.x, previous_y = mid;
    for (int i = 0; i < AUDIO_VISUAL_WAVE_POINTS; ++i) {
        int x = area.x + i * (area.width - 1) / (AUDIO_VISUAL_WAVE_POINTS - 1);
        int y = mid - (active ? (int)work->wave[i] * amplitude / 32768 : 0);
        if (i == 0) {
            previous_y = y;
        }
        canvas_fill_rect(canvas, (Rect){previous_x, previous_y, x - previous_x + 1, 1},
                         theme->colors.accent);
        int top = y < previous_y ? y : previous_y;
        int height = y < previous_y ? previous_y - y : y - previous_y;
        canvas_fill_rect(canvas, (Rect){x, top, 1, height + 1}, theme->colors.accent);
        previous_x = x;
        previous_y = y;
    }
}

static LyricLayout immersive_layout(const Theme *theme, LyricVisualizerMode mode)
{
    NowPlayingFrame frame = edge_to_edge_frame(theme);
    Rect column = frame.column;
    int title = font_line_height(theme->fonts.title);
    int small = font_line_height(theme->fonts.small);
    int bottom = theme->metrics.screen_height;
    int detail = font_line_height(&FONT_INTER_REGULAR_16);
    int y = column.y + title + small + 2 * detail + 3;
    LyricLayout f = {0};
    f.art = frame.art;
    f.title = (Rect){column.x, column.y, column.width, title};
    f.artist = (Rect){column.x, column.y + title, column.width, small};
    f.album = (Rect){column.x, f.artist.y + small, column.width, detail};
    f.format = (Rect){column.x, f.album.y + detail, column.width, detail};
    f.progress = (Rect){column.x, bottom - small - 12, column.width, 3};
    f.times = (Rect){column.x, f.progress.y + 5, column.width, small};
    Rect lyrics = {column.x, y, column.width, f.progress.y - y - 4};
    if (mode != LYRIC_VISUAL_OFF) {
        f.visual = lyrics;
    }
    f.lyrics = (Rect){lyrics.x + 2, lyrics.y, lyrics.width - 4, lyrics.height};
    return f;
}

static WirePoint ellipse_point(Rect area, unsigned angle, int radius)
{
    int rx = area.width / 2 - 3, ry = area.height / 2 - 3;
    int cx = area.x + area.width / 2, cy = area.y + area.height / 2;
    return (WirePoint){
        cx * WIREFRAME_SUBPIXEL + rx * wireframe_cos((uint8_t)angle) / 1024 * radius / 100,
        cy * WIREFRAME_SUBPIXEL + ry * wireframe_sin((uint8_t)angle) / 1024 * radius / 100, 0};
}

static void scene_ellipse(Canvas *canvas, Rect area, int radius, unsigned phase, bool petals,
                          WireStroke stroke)
{
    WirePoint previous = ellipse_point(area, phase, petals ? radius - 9 : radius);
    for (unsigned i = 1; i <= 48; ++i) {
        unsigned angle = phase + i * 256 / 48;
        int r = radius;
        if (petals) {
            r -= wireframe_cos((uint8_t)(i * 256 / 48 * 8)) * 9 / WIREFRAME_ONE;
        }
        WirePoint point = ellipse_point(area, angle, r);
        wireframe_line(canvas, previous, point, stroke);
        previous = point;
    }
}

static void immersive_wave(Canvas *canvas, Rect area, const int16_t *samples, WireStroke stroke)
{
    if (area.height < 7 || !touches(canvas, area)) {
        return;
    }
    WirePoint previous = {0};
    for (unsigned i = 0; i < AUDIO_VISUAL_WAVE_POINTS; ++i) {
        int x = area.x + (int)i * (area.width - 1) / (AUDIO_VISUAL_WAVE_POINTS - 1);
        int y = area.y + area.height / 2;
        if (samples != NULL) {
            y -= samples[i] * (area.height / 2 - 3) / 32768;
        }
        WirePoint point = {x * 16, y * 16, 0};
        if (i != 0) {
            wireframe_line(canvas, previous, point, stroke);
            if (stroke.alpha == COLOR_ALPHA_OPAQUE) {
                WirePoint below = {previous.x, previous.y + 16, 0};
                WirePoint tip = {point.x, point.y + 16, 0};
                wireframe_line(canvas, below, tip, stroke);
            }
        }
        previous = point;
    }
}

static void draw_immersive_scene(const NowPlayingScreen *np, Canvas *canvas, Rect area,
                                 bool has_lyrics)
{
    if (area.height < 16 || area.width < 20 || !touches(canvas, area)) {
        return;
    }
    unsigned scene = np->config.settings->immersive_scene;
    if (scene == IMMERSIVE_SCENE_OFF) {
        return;
    }
    const LyricVisualWork *work = playing_work_current_visual();
    bool active = work != NULL && work->active && work->token == player_token(np->config.player) &&
                  np->status.state == PLAYER_PLAYING;
    Canvas clip = canvas_clipped(canvas, area);
    const Theme *theme = np->config.theme;
    unsigned phase = active ? work->updated_ms / 90 : 0;
    WireStroke faint = {theme->colors.accent, has_lyrics ? 6 : 9};
    WireStroke bright = {theme->colors.accent, has_lyrics ? 12 : COLOR_ALPHA_OPAQUE};
    if (scene == IMMERSIVE_MANDALA) {
        scene_ellipse(&clip, area, 52, 0, false, faint);
        scene_ellipse(&clip, area, 68, phase, true, faint);
        scene_ellipse(&clip, area, 94, 0, false, faint);
        for (unsigned i = 0; i < 32; ++i) {
            unsigned band = i < 16 ? i : 31 - i;
            int level = active ? work->bands[band] : 0;
            unsigned angle = i * 8;
            WirePoint from = ellipse_point(area, angle, 72);
            WirePoint to = ellipse_point(area, angle, 76 + level * 22 / 255);
            wireframe_line(&clip, from, to, bright);
            WirePoint dot = ellipse_point(area, angle + 4, 97);
            wireframe_line(&clip, dot, dot, faint);
        }
    } else if (scene == IMMERSIVE_ORBITAL) {
        for (unsigned i = 0; i < 3; ++i) {
            int radius = 48 + (int)i * 23;
            scene_ellipse(&clip, area, radius, 0, false, faint);
            for (unsigned j = 0; j < 8; ++j) {
                unsigned level = active ? work->bands[(i * 5 + j) % AUDIO_VISUAL_BANDS] : 0u;
                unsigned angle = j * 32 + phase * (i + 1);
                WirePoint from = ellipse_point(area, angle, radius);
                WirePoint to = ellipse_point(area, angle + 3 + level / 32, radius);
                wireframe_line(&clip, from, to, bright);
            }
        }
    } else if (scene == IMMERSIVE_CONSTELLATION) {
        WirePoint previous = {0};
        for (unsigned i = 0; i < 24; ++i) {
            int level = active ? work->bands[i % AUDIO_VISUAL_BANDS] : 0;
            unsigned angle = i * 107 + phase;
            WirePoint point = ellipse_point(area, angle, 36 + (int)(i * 19 % 44) + level / 16);
            if (i % 3 != 0) {
                wireframe_line(&clip, previous, point, faint);
            }
            WirePoint tip = {point.x + 16 + level / 8, point.y, 0};
            wireframe_line(&clip, point, tip, bright);
            tip = (WirePoint){point.x, point.y + 16 + level / 8, 0};
            wireframe_line(&clip, point, tip, bright);
            previous = point;
        }
    } else if (scene == IMMERSIVE_SCOPE) {
        immersive_wave(&clip, area, active ? work->wave : NULL, bright);
    } else if (scene == IMMERSIVE_MULTI_WAVE) {
        bool stereo = active && work->mode == LYRIC_VISUAL_COUNT;
        Rect lane = {area.x, area.y, area.width, area.height / 3};
        immersive_wave(&clip, lane, stereo ? work->stereo[0] : NULL, bright);
        lane.y += lane.height;
        WireStroke mix = {theme->colors.text_secondary, faint.alpha};
        immersive_wave(&clip, lane, stereo ? work->wave : NULL, mix);
        lane.y += lane.height;
        bright.color = theme->colors.accent_alt;
        immersive_wave(&clip, lane, stereo ? work->stereo[1] : NULL, bright);
    } else {
        for (unsigned i = 0; i < AUDIO_VISUAL_BANDS; ++i) {
            int x = (area.x + (int)(2 * i + 1) * area.width / (2 * AUDIO_VISUAL_BANDS)) * 16;
            int level = active ? work->bands[i] : 0;
            int y = (area.y + area.height - 2) * 16;
            WirePoint from = {x, y, 0};
            WirePoint to = {x, y - (area.height - 4) * 16 * level / 255, 0};
            wireframe_line(&clip, from, to, bright);
            if (!has_lyrics) {
                from.x += 16;
                to.x += 16;
                wireframe_line(&clip, from, to, bright);
            }
        }
    }
}

LyricLayout now_playing_lyric_layout(const Theme *theme, Rect content, NowPlayingStyle preset,
                                     LyricVisualizerMode mode)
{
    if (preset == NOW_PLAYING_IMMERSIVE) {
        return immersive_layout(theme, mode);
    }
    int pad = theme->metrics.padding;
    int width = content.width - 2 * pad;
    int bottom = content.y + content.height;
    int small = font_line_height(theme->fonts.small);
    int title = font_line_height(theme->fonts.title);
    bool portrait = theme_is_portrait(theme);
    bool hybrid = preset == NOW_PLAYING_HYBRID;
    bool studio = preset == NOW_PLAYING_STUDIO;
    int transport = small + 12;
    int top = content.y + (hybrid ? 0 : pad / 2);
    int limit = portrait ? (hybrid   ? content.width
                            : studio ? 144
                                     : 112)
                         : (hybrid   ? content.height
                            : studio ? 118
                                     : 128);
    int lyric_rows = portrait ? 4 : 3;
    int visual_min = mode == LYRIC_VISUAL_OFF ? 0 : hybrid ? 20 : 30;
    int side = portrait ? bottom - transport - top - title - (lyric_rows + 1) * small -
                              (studio ? small + 2 : 0) - visual_min - pad - 8
                        : bottom - transport - top - (hybrid ? 0 : pad);
    int art_width = hybrid && portrait ? content.width : width;
    if (side > art_width) {
        side = art_width;
    }
    if (side > limit) {
        side = limit;
    }
    if (side < 1) {
        side = 1;
    }
    LyricLayout f = {0};
    int left = hybrid ? 0 : pad;
    if (portrait) {
        left = (content.width - side) / 2;
    }
    f.art = (Rect){content.x + left, top, side, side};
    int x = portrait ? content.x + pad : f.art.x + side + pad;
    int y = portrait ? f.art.y + side + pad / 2 : top;
    int w = content.x + content.width - x - pad;
    f.title = (Rect){x, y, w, title};
    y += title;
    f.artist = (Rect){x, y, w, small};
    y += small + 3;
    if (studio && portrait) {
        f.format = (Rect){x, y, w, small};
        y += small + 2;
    } else if (studio) {
        int artist_width = w / 3;
        f.artist.width = artist_width;
        f.format = (Rect){x + artist_width + 4, f.artist.y, w - artist_width - 4, small};
    }
    int lyrics_end = bottom - transport - pad / 2;
    int available = lyrics_end - y - lyric_rows * small - 4;
    int visual_height = portrait ? 68 : 32;
    if (studio) {
        visual_height = portrait ? 66 : 38;
    } else if (hybrid) {
        visual_height = portrait ? 28 : 24;
    }
    if (mode == LYRIC_VISUAL_OFF) {
        visual_height = 0;
    }
    if (visual_height > available) {
        visual_height = available;
    }
    if (visual_height < 8) {
        visual_height = 0;
    }
    f.visual = (Rect){x, lyrics_end - visual_height, w, visual_height};
    if (visual_height > 0) {
        lyrics_end = f.visual.y - 4;
    }
    f.lyrics = (Rect){x, y, w, lyrics_end - y};
    f.progress = (Rect){content.x + pad, bottom - transport, width, 3};
    f.times = (Rect){content.x + pad, f.progress.y + 5, width, small};
    return f;
}

static void draw_lyric_lines(const NowPlayingScreen *np, Canvas *canvas, Rect area,
                             const LyricsPanel *panel)
{
    const Theme *theme = np->config.theme;
    int line = font_line_height(theme->fonts.small);
    int rows = area.height / line;
    int inset = 4;
    int width = area.width - inset;
    int current_rows = label_wrap_count(theme->fonts.small, panel->lines[1], width);
    int max_rows = rows > 1 ? rows - 1 : 1;
    if (current_rows > max_rows) {
        current_rows = max_rows;
    }
    const Font *focus_font = theme->fonts.small;
    int focus_height = current_rows * line;
    if (panel->timed) {
        const Font *preferred =
            style_of(np) == NOW_PLAYING_LYRIC_SCOPE ? theme->fonts.title : theme->fonts.body;
        int count = label_wrap_count(preferred, panel->lines[1], width);
        int height = count * font_line_height(preferred);
        if (height + 2 * line <= area.height) {
            focus_font = preferred;
            focus_height = height;
        }
    }
    bool previous = area.height >= focus_height + 2 * line;
    bool next = area.height >= focus_height + line;
    int y = area.y + (area.height - focus_height - (previous + next) * line) / 2;
    TextStyle quiet = {theme->fonts.small, theme->colors.text_secondary, false};
    if (previous) {
        label_draw(canvas, quiet, (Label){{area.x + inset, y, width, line}, panel->lines[0]});
        y += line;
    }
    Rect current = {area.x + inset, y, width, focus_height};
    Color focus_color = panel->timed ? theme->colors.text : theme->colors.text_secondary;
    TextStyle focus = {focus_font, focus_color, false};
    if (panel->timed) {
        canvas_fill_rect(canvas, (Rect){area.x, y + 2, 2, current.height - 4},
                         theme->colors.accent);
    }
    label_draw_paragraph(canvas, focus, (Label){current, panel->lines[1]});
    if (next) {
        label_draw(canvas, quiet,
                   (Label){{area.x + inset, y + current.height, width, line}, panel->lines[2]});
    }
}

static void immersive_lyric_label(const NowPlayingScreen *np, Canvas *canvas, TextStyle style,
                                  Label label)
{
    if (np != NULL && np->config.settings->immersive_scene != IMMERSIVE_SCENE_OFF &&
        touches(canvas, label.area)) {
        const Theme *theme = np->config.theme;
        Color backdrop = theme->colors.background;
        if (theme->appearance == UINT8_MAX - 1 && !np->config.settings->chameleon_solid) {
            backdrop = color_between(theme->colors.backdrop_top, theme->colors.backdrop_bottom,
                                     label.area.y + label.area.height / 2,
                                     theme->metrics.screen_height - 1);
        }
        TextStyle halo = {style.font, backdrop, false};
        Rect bounds = {label.area.x - 1, label.area.y, label.area.width + 2, label.area.height};
        Canvas row = canvas_clipped(canvas, bounds);
        for (int side = 0; side < 4; ++side) {
            Label offset = label;
            offset.area.x += (side == 0) - (side == 1);
            offset.area.y += (side == 2) - (side == 3);
            label_draw(&row, halo, offset);
        }
    }
    label_draw(canvas, style, label);
}

static void centered_lyric(const NowPlayingScreen *np, Canvas *canvas, TextStyle style, Rect area,
                           const char *text)
{
    int line = font_line_height(style.font);
    Canvas clip = canvas_clipped(canvas, area);
    while (*text && area.height >= line) {
        char row[LYRICS_LINE_BYTES];
        size_t count = label_wrap_line(style.font, text, area.width);
        if (count == 0 || count >= sizeof row) {
            break;
        }
        memcpy(row, text, count);
        row[count] = '\0';
        if (area.height < 2 * line && text[count] != '\0') {
            Rect bounds = {area.x, area.y, area.width, line};
            immersive_lyric_label(np, &clip, style, (Label){bounds, text});
            break;
        }
        Rect bounds = {area.x, area.y, area.width, line};
        Rect centered = label_centered_area(style.font, bounds, row);
        immersive_lyric_label(np, &clip, style, (Label){centered, row});
        text += count;
        while (*text == ' ') {
            ++text;
        }
        area.y += line;
        area.height -= line;
    }
}

static bool draw_kinetic_lyric(const NowPlayingScreen *np, Canvas *canvas, Rect area,
                               const Font *font, Color ink, const char *text)
{
    const Theme *theme = np->config.theme;
    char phrase[LYRICS_LINE_BYTES];
    size_t bytes = 0;
    while (bytes < sizeof phrase && text[bytes] != '\0') {
        ++bytes;
    }
    if (bytes == sizeof phrase) {
        return false;
    }
    size_t split = 0;
    for (size_t i = 1; i < bytes; ++i) {
        if (text[i] == ' ' &&
            (split == 0 || (i > bytes / 2 ? i - bytes / 2 : bytes / 2 - i) <
                               (split > bytes / 2 ? split - bytes / 2 : bytes / 2 - split))) {
            split = i;
        }
    }
    if (split == 0 || split >= sizeof phrase || text[split + 1] == '\0') {
        return false;
    }
    memcpy(phrase, text, split);
    phrase[split] = '\0';
    const Font *second = theme->fonts.body;
    int first_height = label_wrap_count(font, phrase, area.width) * font_line_height(font);
    int second_height =
        label_wrap_count(second, text + split + 1, area.width) * font_line_height(second);
    if (first_height + second_height + 2 > area.height) {
        return false;
    }
    int top = area.y + (area.height - first_height - second_height - 2) / 2;
    centered_lyric(np, canvas, (TextStyle){font, ink, false},
                   (Rect){area.x, top, area.width, first_height}, phrase);
    centered_lyric(np, canvas, (TextStyle){second, theme->colors.text_secondary, false},
                   (Rect){area.x, top + first_height + 2, area.width, second_height},
                   text + split + 1);
    return true;
}

static void draw_immersive_lyrics(const NowPlayingScreen *np, Canvas *canvas, Rect area,
                                  const LyricsPanel *panel)
{
    const Theme *theme = np->config.theme;
    const Settings *settings = np->config.settings;
    const LyricVisualWork *work = playing_work_current_visual();
    unsigned style = settings->immersive_lyrics;
    unsigned motion = settings->immersive_motion;
    const Font *font = theme->fonts.title;
    const Font *context_font = &FONT_INTER_REGULAR_16;
    int small = font_line_height(context_font);
    int context = style == IMMERSIVE_FLOW ? 2 : 1;
    if (style == IMMERSIVE_KINETIC) {
        context = 0;
        font = &FONT_INTER_SEMIBOLD_26;
    }
    unsigned phase = work != NULL ? work->motion_phase : 3;
    if (panel->timed && motion == IMMERSIVE_WARP && phase < 3) {
        font = phase == 0   ? theme->fonts.small
               : phase == 1 ? theme->fonts.body
                            : &FONT_INTER_SEMIBOLD_26;
    } else if (panel->timed && motion == IMMERSIVE_PULSE && work != NULL && work->active &&
               work->energy > 100) {
        font = &FONT_INTER_SEMIBOLD_26;
    }
    if (style == IMMERSIVE_KINETIC && panel->timed &&
        draw_kinetic_lyric(np, canvas, area, font, theme->colors.text, panel->lines[1])) {
        return;
    }
    int height = label_wrap_count(font, panel->lines[1], area.width) * font_line_height(font);
    if (height > area.height - 2 * small && style != IMMERSIVE_KINETIC) {
        font = theme->fonts.body;
        height = label_wrap_count(font, panel->lines[1], area.width) * font_line_height(font);
    }
    while (context > 0 && height + 2 * context * small > area.height) {
        --context;
    }
    if (height > area.height) {
        font = context_font;
        height = label_wrap_count(font, panel->lines[1], area.width) * small;
        if (height > area.height) {
            height = area.height / small * small;
        }
    }
    int y = area.y + (area.height - height - 2 * context * small) / 2;
    TextStyle quiet = {
        context_font, color_between(theme->colors.text_secondary, theme->colors.text, 1, 2), false};
    TextStyle distant = {context_font, theme->colors.text_secondary, false};
    for (int i = context; i > 0; --i) {
        const char *line = i == 2 ? panel->outer[0] : panel->lines[0];
        centered_lyric(NULL, canvas, i == 2 ? distant : quiet, (Rect){area.x, y, area.width, small},
                       line);
        y += small;
    }
    Color ink = panel->timed ? theme->colors.text : theme->colors.text_secondary;
    if (panel->timed && style == IMMERSIVE_CHAMELEON) {
        ink = color_between(ink, theme->colors.accent, 1, 4);
    }
    centered_lyric(np, canvas, (TextStyle){font, ink, false}, (Rect){area.x, y, area.width, height},
                   panel->lines[1]);
    y += height;
    for (int i = 1; i <= context; ++i) {
        const char *line = i == 2 ? panel->outer[1] : panel->lines[2];
        centered_lyric(NULL, canvas, i == 2 ? distant : quiet, (Rect){area.x, y, area.width, small},
                       line);
        y += small;
    }
}

static void draw_lyric_scope(const NowPlayingScreen *np, Canvas *canvas, Rect content)
{
    const Theme *theme = np->config.theme;
    NowPlayingStyle preset = style_of(np);
    bool studio = preset == NOW_PLAYING_STUDIO;
    LyricLayout f = now_playing_lyric_layout(theme, content, preset, lyric_visual_mode(np));
    Rect art = f.art;
    if (studio) {
        canvas_fill_rect(canvas, (Rect){art.x - 1, art.y - 1, art.width + 2, art.height + 2},
                         theme->colors.divider);
    }
    bool immersive = preset == NOW_PLAYING_IMMERSIVE;
    if (touches(canvas, art) && immersive) {
        draw_cover(np, canvas, false, art);
    } else if (touches(canvas, art)) {
        Image cover;
        if (current_cover(np, &cover)) {
            image_draw_cover_bicubic(canvas, cover, art);
        } else {
            canvas_fill_rect(canvas, art, theme->colors.backdrop_top);
            icon_draw(canvas, ICON_MUSIC, centred(art, 20),
                      (IconInk){theme->colors.accent, theme->colors.accent});
        }
    }
    TextStyle title = {theme->fonts.title, theme->colors.text, false};
    if (immersive) {
        draw_scrolling(np, canvas, (Label){f.title, np->title}, title);
    } else {
        label_draw(canvas, title, (Label){f.title, np->title});
    }
    TextStyle artist = {theme->fonts.small, theme->colors.text_secondary, false};
    if (immersive) {
        draw_scrolling(np, canvas, (Label){f.artist, np->artist}, artist);
    } else {
        label_draw(canvas, artist, (Label){f.artist, np->artist});
    }
    if (immersive) {
        char format[STATUS_CAPACITY];
        TextStyle detail = {&FONT_INTER_REGULAR_16, theme->colors.text_secondary, false};
        draw_scrolling(np, canvas, (Label){f.album, np->album}, detail);
        now_playing_format_text(&np->status, format, sizeof format, NOW_PLAYING_FORMAT_ALL);
        draw_scrolling(np, canvas, (Label){f.format, format}, detail);
    } else if (studio) {
        char format[STATUS_CAPACITY];
        now_playing_format_text(&np->status, format, sizeof format, NOW_PLAYING_FORMAT_STREAM);
        label_draw(canvas, (TextStyle){theme->fonts.small, theme->colors.text_secondary, false},
                   (Label){f.format, format});
    }
    const LyricsPanel *panel = playing_work_current_lyrics();
    Rect lines = f.lyrics;
    bool has_lyrics = panel != NULL && panel->ready && panel->index.count > 0;
    if (immersive && np->config.settings->immersive_lyrics == IMMERSIVE_LYRICS_OFF) {
        has_lyrics = false;
    }
    if (immersive) {
        draw_immersive_scene(np, canvas, f.visual, has_lyrics);
    }
    if (has_lyrics) {
        if (touches(canvas, lines)) {
            if (immersive) {
                draw_immersive_lyrics(np, canvas, lines, panel);
            } else {
                draw_lyric_lines(np, canvas, lines, panel);
            }
        }
        if (np->status.state == PLAYER_PLAYING) {
            marquee_watch_area(MARQUEE_BAND_TIME, lines);
        }
    } else if (!immersive) {
        label_draw(canvas, artist, (Label){lines, i18n_text(STR_NO_LYRICS)});
    }
    if (!immersive) {
        draw_lyric_visual(np, canvas, f.visual);
    }
    draw_progress(np, canvas, f.progress);
    draw_times(np, canvas, f.times);
    draw_badge(np, canvas, art);
}

#endif

static unsigned gradient_channel(unsigned from, unsigned to, unsigned phase, unsigned threshold)
{
    unsigned quarters = (from * (256 - phase) + to * phase) >> 6;
    return (quarters + 3 - threshold) >> 2;
}

static Color gradient_pixel(Color from, Color to, unsigned phase, unsigned threshold)
{
    unsigned red = gradient_channel(from >> 11, to >> 11, phase, threshold);
    unsigned green = gradient_channel((from >> 5) & 63, (to >> 5) & 63, phase, threshold);
    unsigned blue = gradient_channel(from & 31, to & 31, phase, threshold);
    return (Color)((red << 11) | (green << 5) | blue);
}

static void draw_chameleon_gradient(Canvas *canvas, Rect area, Color from, Color to)
{
    Rect visible = rect_intersection(canvas->clip, area);
    if (rect_is_empty(visible)) {
        return;
    }
    if (area.height < 2 || from == to) {
        canvas_fill_rect(canvas, area, to);
        return;
    }
    for (int y = visible.y; y < visible.y + visible.height; ++y) {
        unsigned phase = (unsigned)(y - area.y) * 256 / (unsigned)(area.height - 1);
        unsigned threshold = (y - area.y) & 1 ? 3 : 0;
        Color first = gradient_pixel(from, to, phase, threshold);
        Color second = gradient_pixel(from, to, phase, threshold ^ 2);
        int row_offset = (y - canvas->bounds.y) * canvas->bounds.width;
        Color *row = canvas->pixels + row_offset + (visible.x - canvas->bounds.x);
        if ((visible.x - area.x) & 1) {
            Color swap = first;
            first = second;
            second = swap;
        }
        int count = visible.width;
        if (((uintptr_t)row & 2u) != 0 && count > 0) {
            *row++ = first;
            count--;
            Color swap = first;
            first = second;
            second = swap;
        }
        uint32_t pair = (uint32_t)first | (uint32_t)second << 16;
        for (; count >= 2; count -= 2, row += 2) {
            __builtin_memcpy(row, &pair, sizeof pair);
        }
        if (count > 0) {
            *row = first;
        }
    }
}

static void draw(void *context, Canvas *canvas)
{
    const NowPlayingScreen *now_playing = context;
    const Theme *theme = now_playing->config.theme;
    Rect content = theme_content_area(theme);
    bool full = now_playing->screen.full_screen;
    bool bleed = edge_to_edge(now_playing);
    bool gradient = theme->appearance == UINT8_MAX - 1 && now_playing->config.settings != NULL &&
                    !now_playing->config.settings->chameleon_solid;
    if (full) {
        if (bleed && gradient) {
            Rect screen = {0, 0, theme->metrics.screen_width, theme->metrics.screen_height};
            draw_chameleon_gradient(canvas, screen, theme->colors.backdrop_top,
                                    theme->colors.backdrop_bottom);
        } else {
            canvas_clear(canvas, theme->colors.background);
        }
    }
    bool artwork = !bleed && theme_art_draw(theme, canvas, THEME_ART_NOW_PLAYING, content);
    if (!artwork && !full) {
        if (gradient) {
            draw_chameleon_gradient(canvas, content, theme->colors.backdrop_top,
                                    theme->colors.backdrop_bottom);
        } else {
            canvas_fill_rect(canvas, content, theme->colors.background);
        }
    }
    int lift = full ? 0 : now_playing_title_lift(theme);
    if (!full) {
        header_draw(canvas, theme, lift > 0 ? NULL : i18n_text(STR_NOW_PLAYING));
    }
    if (!now_playing->status.has_track) {
        message_draw(canvas, theme,
                     full ? (Rect){0, 0, theme->metrics.screen_width, theme->metrics.screen_height}
                          : content,
                     i18n_text(STR_NOTHING_PLAYING));
        return;
    }
#if !defined(ECHO_DEVICE_MODULE) || defined(ECHO_LYRIC_MODULE)
    if (settings_now_playing_uses_lyrics(style_of(now_playing))) {
        if (lift > 0) {
            draw_title(theme, canvas, lift);
            content.y += lift;
            content.height -= lift;
        }
        draw_lyric_scope(now_playing, canvas, content);
        return;
    }
#endif
    NowPlayingFrame frame = bleed ? edge_to_edge_frame(theme)
                                  : board_now_playing_frame(theme, styled(now_playing), lift);
    if (full && !bleed) {
        frame.art = cassette_landscape_body(theme);
        frame.column = cassette_landscape_metadata(frame.art);
    }
    if (styled(now_playing)) {
        if (!staged(now_playing)) {
            watch_position(now_playing, MARQUEE_BAND_TIME, content);
        }
        now_playing->config.cassette_draw(now_playing, canvas);
    } else if (touches(canvas, bleed ? frame.art : stage_of(theme, frame.art))) {
        draw_cover(now_playing, canvas, artwork, frame.art);
    }
    if (bleed) {
        Rect seam = theme_is_portrait(theme) ? (Rect){0, frame.art.height, frame.art.width, 1}
                                             : (Rect){frame.art.width, 0, 1, frame.art.height};
        canvas_fill_rect(canvas, seam, theme->colors.divider);
    }
    if (lift > 0) {
        draw_title(theme, canvas, lift);
    }
    if (touches(canvas, frame.column)) {
        draw_column(now_playing, canvas, frame.column);
    }
    draw_badge(now_playing, canvas, frame.art);
    draw_transport(now_playing, canvas, frame);
}

static void attach(NowPlayingScreen *now_playing)
{
    now_playing->screen.enter = enter;
    now_playing->screen.handle_key = handle_key;
    now_playing->screen.update = update;
    now_playing->screen.draw = draw;
#if !defined(ECHO_DEVICE_MODULE) || defined(ECHO_LYRIC_MODULE)
    if (settings_now_playing_uses_lyrics(style_of(now_playing))) {
        now_playing->config.cassette_animate = lyric_scope_animate;
    }
#endif
    now_playing->screen.untitled_header = false;
    now_playing->screen.full_screen =
        edge_to_edge(now_playing) || (style_of(now_playing) == NOW_PLAYING_CASSETTE &&
                                      now_playing->config.cassette_draw != NULL &&
                                      !theme_is_portrait(now_playing->config.theme));
}

void now_playing_screen_attach(NowPlayingScreen *now_playing)
{
    now_playing->lyric_layout = false;
    attach(now_playing);
    now_playing->screen.handle_key = handle_app_key;
}

#if !defined(ECHO_DEVICE_MODULE) || defined(ECHO_LYRIC_MODULE)
void now_playing_screen_attach_lyrics(NowPlayingScreen *now_playing)
{
    now_playing->lyric_layout = true;
    now_playing->config.cassette_draw = NULL;
    now_playing->config.cassette_animate = NULL;
    attach(now_playing);
    now_playing->screen.handle_key = handle_app_key;
}
#endif

Screen *now_playing_screen_init(NowPlayingScreen *now_playing, NowPlayingConfig config)
{
    now_playing_screen_setup(now_playing, config);
#if !defined(ECHO_DEVICE_MODULE) || defined(ECHO_LYRIC_MODULE)
    now_playing->lyric_layout = true;
#endif
    attach(now_playing);
    return &now_playing->screen;
}
