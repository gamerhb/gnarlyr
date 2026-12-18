#pragma once

#include "library/lyrics.h"
#include "player.h"

enum {
    LYRICS_VISIBLE_LINES = 3,
    LYRICS_LINE_BYTES = 192
};

typedef struct LyricsPanel {
    LyricsIndex index;
    char lines[LYRICS_VISIBLE_LINES][LYRICS_LINE_BYTES];
    char outer[2][LYRICS_LINE_BYTES];
    char path[PLAYER_PATH_CAPACITY];
    uint32_t cue_start_ms;
    uint32_t token;
    uint16_t track;
    int16_t scroll;
    int center;
    bool devanagari;
    bool timed;
    bool ready;
    bool known;
    bool has_track;
} LyricsPanel;

void lyrics_shape_devanagari(char *text);
void lyrics_panel_reset(LyricsPanel *panel);
void lyrics_panel_follow(LyricsPanel *panel, const Library *library, uint32_t token,
                         PlayerStatus status);
