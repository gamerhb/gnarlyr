#include "lyrics_screen.h"
#include "lyrics_panel.h"

#include <stddef.h>

#include "core/format.h"
#include "core/i18n.h"
#include "hal/storage.h"
#include "hal/system.h"
#include "library/lyrics.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/marquee.h"
#include "ui/message_screen.h"
#include "ui/navigation.h"

enum {
    FOOTER_HEIGHT = 24,
    LINE_GAP = 6
};

static LyricsPanel panel;
static const LyricsScreen *owner;

static void update(void *context, uint32_t now_ms)
{
    LyricsScreen *screen = context;
    (void)now_ms;
    if (owner != screen) {
        lyrics_panel_reset(&panel);
        owner = screen;
    }
    lyrics_panel_follow(&panel, screen->config.library, screen->config.player->current_token,
                        player_status(screen->config.player));
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    LyricsScreen *screen = context;
    Navigation navigation = navigation_from_key(event);
    if (navigation.intent == NAVIGATION_HOME) {
        return screen_action_pop_to_root();
    }
    if (navigation.intent == NAVIGATION_BACK) {
        return screen_action_pop();
    }
    if (navigation.intent == NAVIGATION_PREVIOUS || navigation.intent == NAVIGATION_NEXT) {
        int scroll = panel.scroll + (navigation.intent == NAVIGATION_NEXT ? 1 : -1);
        if (scroll > -LYRICS_LINE_CAPACITY && scroll < LYRICS_LINE_CAPACITY) {
            panel.scroll = (int16_t)scroll;
        }
    } else if (navigation.intent == NAVIGATION_OPTIONS) {
        panel.scroll = 0;
    } else if (navigation.intent == NAVIGATION_SELECT) {
        player_toggle_pause(screen->config.player);
    }
    update(screen, now_ms);
    return screen_action_none();
}

static void draw_footer(LyricsScreen *screen, Canvas *canvas, Rect content)
{
    const Theme *theme = screen->config.theme;
    PlayerStatus status = player_status(screen->config.player);
    int padding = theme->metrics.padding;
    int top = content.y + content.height - FOOTER_HEIGHT;
    int width = content.width - 2 * padding;
    canvas_fill_rect(canvas, (Rect){content.x + padding, top, width, 3}, theme->colors.divider);
    uint32_t fill =
        status.duration_ms == 0
            ? 0
            : (uint32_t)((uint64_t)status.position_ms * (uint32_t)width / status.duration_ms);
    canvas_fill_rect(
        canvas, (Rect){content.x + padding, top, fill > (uint32_t)width ? width : (int)fill, 3},
        theme->colors.selection_top);
    char elapsed[16];
    format_duration(status.position_ms, elapsed, sizeof elapsed);
    TextStyle style = {.font = theme->fonts.small, .color = theme->colors.text_secondary};
    label_draw(canvas, style, (Label){{content.x + padding, top + 4, width, 20}, elapsed});
}

static void draw(void *context, Canvas *canvas)
{
    LyricsScreen *screen = context;
    const Theme *theme = screen->config.theme;
    Rect content = theme_content_area(theme);
    canvas_fill_rect(canvas, content, theme->colors.background);
    header_draw(canvas, theme, screen->screen.title);
    if (!panel.ready || panel.index.count == 0) {
        Rect message = content;
        message.height = content.height * 2 / 3;
        message_draw(canvas, theme, message, i18n_text(STR_NO_LYRICS));
        TextStyle style = {.font = theme->fonts.small, .color = theme->colors.text_secondary};
        Rect hint = {content.x + theme->metrics.padding, content.y + message.height,
                     content.width - 2 * theme->metrics.padding, content.height - message.height};
        label_draw_wrapped(canvas, style, (Label){hint, i18n_text(STR_LYRICS_HINT)});
        return;
    }
    marquee_watch_area(MARQUEE_BAND_TIME, content);
    Rect area = content;
    area.x += theme->metrics.padding;
    area.width -= 2 * theme->metrics.padding;
    area.height -= FOOTER_HEIGHT;
    int side = (area.height - 2 * LINE_GAP) / 4;
    for (int index = 0; index < LYRICS_VISIBLE_LINES; index++) {
        bool current = index == 1;
        Rect line = {area.x,
                     area.y + (index == 0   ? 0
                               : index == 1 ? side + LINE_GAP
                                            : area.height - side),
                     area.width, current ? area.height - 2 * side - 2 * LINE_GAP : side};
        TextStyle style = {.font = current && panel.timed ? theme->fonts.title : theme->fonts.body,
                           .color = current && panel.timed ? theme->colors.text
                                                           : theme->colors.text_secondary};
        label_draw_wrapped(canvas, style, (Label){line, panel.lines[index]});
    }
    draw_footer(screen, canvas, content);
}

static void enter(void *context, uint32_t now_ms)
{
    LyricsScreen *screen = context;
    owner = NULL;
    update(screen, now_ms);
}

Screen *lyrics_screen_init(LyricsScreen *screen, LyricsScreenConfig config)
{
    *screen = (LyricsScreen){.config = config};
    screen->screen = (Screen){.title = i18n_text(STR_LYRICS),
                              .context = screen,
                              .enter = enter,
                              .handle_key = handle_key,
                              .update = update,
                              .draw = draw};
    return &screen->screen;
}

const LyricsPanel *lyrics_screen_panel(const LyricsScreen *screen)
{
    return owner == screen ? &panel : NULL;
}
