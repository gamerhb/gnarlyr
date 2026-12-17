#pragma once

#include "player.h"
#include "library/lyrics.h"

enum { LYRICS_VISIBLE_LINES = 3, LYRICS_LINE_BYTES = 192 };

/* Owned by the active UI module, never retain a pointer across module eviction. */
typedef struct LyricsPanel {
    LyricsIndex index;
    char lines[LYRICS_VISIBLE_LINES][LYRICS_LINE_BYTES];
    char path[PLAYER_PATH_CAPACITY];
    uint32_t cue_start_ms;
    uint32_t token;
    uint16_t track;
    int16_t scroll;
    int center;
    bool timed;
    bool ready;
    bool known;
    bool has_track;
} LyricsPanel;

void lyrics_panel_reset(LyricsPanel *panel);
void lyrics_panel_follow(LyricsPanel *panel, const Library *library, uint32_t token,
                         PlayerStatus status);
