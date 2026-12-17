#include "theme_picker.h"

#include "app_screens.h"
#include "core/i18n.h"
#include "default_theme.h"
#include "ui/header.h"
#include "ui/list_navigation.h"

static const StringId BUILTINS[] = {STR_THEME_GRAPHITE, STR_THEME_NEON_NOIR, STR_THEME_SUNSET,
                                    STR_THEME_SEA_GLASS, STR_THEME_CLASSIC};

static int pack_end(void)
{
    return APPEARANCE_THEME_COUNT + theme_picker_catalog()->count;
}

static int native_index(int index)
{
    return index < APPEARANCE_THEME_COUNT ? index
           : index >= pack_end()          ? THEME_CHAMELEON + index - pack_end()
                                          : -1;
}

static int count(const void *context)
{
    (void)context;
    return pack_end() + THEME_NATIVE_COUNT - THEME_CHAMELEON;
}

static const char *label(const void *context, int index)
{
    (void)context;
    if (index < APPEARANCE_THEME_COUNT) {
        return i18n_text(BUILTINS[index]);
    }
    if (index >= pack_end()) {
        static const StringId names[] = {STR_THEME_CHAMELEON, STR_THEME_CHAMELEON_LIGHT,
                                         STR_THEME_CHAMELEON_DARK};
        return i18n_text(names[index - pack_end()]);
    }
    return theme_picker_catalog()->entries[index - APPEARANCE_THEME_COUNT].name;
}

static const char *detail(const void *context, int index)
{
    (void)context;
    if (native_index(index) >= 0) {
        return NULL;
    }
    const ThemeCatalogEntry *entry =
        &theme_picker_catalog()->entries[index - APPEARANCE_THEME_COUNT];
    if (!entry->valid) {
        return i18n_text(STR_THEME_DAMAGED);
    }
    if (!entry->verified && !entry->low_contrast) {
        return entry->author;
    }
    char *text = theme_catalog_detail();
    StringBuilder builder = string_builder_make(text, 96);
    const char *arguments[] = {
        entry->author, i18n_text(entry->verified ? STR_THEME_VERIFIED : STR_THEME_LOW_CONTRAST)};
    i18n_format(&builder, STR_THEME_CREDIT, arguments, 2);
    return text;
}

static ThemeRuntime *runtime_of(ThemePicker *picker)
{
    return picker->screens->context.themes;
}

static void preview_pack(ThemePicker *picker, ThemeRuntime *runtime, int at)
{
    ThemeCatalog *catalog = theme_picker_catalog();
    ThemeCatalogEntry *entry = &catalog->entries[at];
    if (!entry->valid || theme_runtime_load(runtime, entry->filename)) {
        return;
    }
    uint8_t id[16];
    for (int byte = 0; byte < 16; byte++) {
        id[byte] = entry->id[byte];
    }
    theme_catalog_mark_damaged(entry->filename);
    theme_catalog_scan(catalog);
    int next = theme_catalog_find(catalog, id);
    if (next >= 0 && theme_runtime_load(runtime, catalog->entries[next].filename)) {
        picker->preview = APPEARANCE_THEME_COUNT + next;
        list_view_select(&picker->list, picker->preview, picker->now_ms);
    }
}

static void preview(ThemePicker *picker)
{
    if (picker->preview == picker->list.selected) {
        return;
    }
    picker->preview = picker->list.selected;
    ThemeRuntime *runtime = runtime_of(picker);
    int index = picker->preview;
    runtime->previewing = true;
    runtime->shown_base = runtime->saved_base;
    theme_runtime_close(runtime);
    int builtin = native_index(index);
    if (builtin >= 0) {
        runtime->shown_base = (uint8_t)builtin;
    } else {
        preview_pack(picker, runtime, index - APPEARANCE_THEME_COUNT);
    }
    default_theme_invalidate(picker->screens->context.styled_theme);
}

static bool pack_unchanged(ThemeRuntime *runtime, int at)
{
    ThemeCatalogEntry *entry = &theme_picker_catalog()->entries[at];
    uint8_t id[16];
    for (int byte = 0; byte < 16; byte++) {
        id[byte] = runtime->pack.id[byte];
    }
    if (runtime->active && theme_runtime_load(runtime, entry->filename) &&
        theme_catalog_same_id(runtime->pack.id, id)) {
        return true;
    }
    theme_catalog_mark_damaged(entry->filename);
    entry->valid = false;
    theme_runtime_close(runtime);
    return false;
}

static ScreenAction select_theme(void *context, int index)
{
    ThemePicker *picker = context;
    ThemeRuntime *runtime = runtime_of(picker);
    int builtin = native_index(index);
    if (builtin < 0 && !pack_unchanged(runtime, index - APPEARANCE_THEME_COUNT)) {
        toast_show(picker->screens->context.toast, i18n_text(STR_THEME_DAMAGED), picker->now_ms);
        return screen_action_none();
    }
    if (!theme_runtime_save(runtime, builtin)) {
        toast_show(picker->screens->context.toast, i18n_text(STR_SETTINGS_NOT_SAVED),
                   picker->now_ms);
        return screen_action_none();
    }
    if (builtin >= 0) {
        default_theme_set_appearance(picker->screens->context.styled_theme,
                                     builtin < APPEARANCE_THEME_COUNT ? (AppearanceTheme)builtin
                                                                      : APPEARANCE_NEON_NOIR);
    }
    return screen_action_pop();
}

static ScreenAction key(void *context, KeyEvent event, uint32_t now_ms)
{
    ThemePicker *picker = context;
    picker->now_ms = now_ms;
    ListSelection selection = {.select = select_theme, .context = picker};
    ScreenAction action = list_navigation_handle(&picker->list, event, now_ms, selection);
    if (action.type == SCREEN_ACTION_NONE) {
        preview(picker);
    }
    return action;
}

static void enter(void *context, uint32_t now_ms)
{
    ThemePicker *picker = context;
    ThemeRuntime *runtime = runtime_of(picker);
    if (!runtime->stored) {
        runtime->saved_base = (uint8_t)picker->screens->context.settings->settings.appearance;
    }
    theme_catalog_scan(theme_picker_catalog());
    int selected = runtime->saved_base < THEME_CHAMELEON
                       ? runtime->saved_base
                       : pack_end() + runtime->saved_base - THEME_CHAMELEON;
    for (unsigned at = 0; at < theme_picker_catalog()->count; at++) {
        if (theme_picker_catalog()->entries[at].valid &&
            theme_catalog_same_id(runtime->saved_id, theme_picker_catalog()->entries[at].id)) {
            selected = APPEARANCE_THEME_COUNT + (int)at;
        }
    }
    picker->now_ms = now_ms;
    picker->preview = -1;
    list_view_select(&picker->list, selected, now_ms);
    preview(picker);
}

static void update(void *context, uint32_t now_ms)
{
    ThemePicker *picker = context;
    picker->now_ms = now_ms;
    list_view_fit(&picker->list);
    preview(picker);
}

static void draw(void *context, Canvas *canvas)
{
    ThemePicker *picker = context;
    const Theme *theme = picker->screens->context.theme;
    header_draw(canvas, theme, picker->screen.title);
    list_view_draw(&picker->list, canvas, theme_content_area(theme), picker->now_ms);
}

void theme_picker_init(ThemePicker *picker, AppScreens *screens)
{
    *picker = (ThemePicker){.screens = screens, .preview = -1};
    picker->model = (ListModel){
        .context = picker, .count = count, .label = label, .detail = detail, .detail_below = true};
    list_view_init(&picker->list, &picker->model, screens->context.theme, 0);
    picker->list.background = THEME_ART_HOME;
    picker->screen = (Screen){.title = i18n_text(STR_THEME),
                              .context = picker,
                              .enter = enter,
                              .handle_key = key,
                              .update = update,
                              .draw = draw};
}
