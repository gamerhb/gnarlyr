#pragma once

#include "player.h"
#include "ui/screen.h"
#include "ui/theme.h"

struct LyricsPanel;

typedef struct LyricsScreenConfig {
    Player *player;
    const Library *library;
    const Theme *theme;
} LyricsScreenConfig;

typedef struct LyricsScreen {
    Screen screen;
    LyricsScreenConfig config;
} LyricsScreen;

Screen *lyrics_screen_init(LyricsScreen *screen, LyricsScreenConfig config);

const struct LyricsPanel *lyrics_screen_panel(const LyricsScreen *screen);
