/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_theme.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check_strip(const ChamNative *state, const Theme *fallback, int width, int height)
{
    Color row[480];
    Theme out;
    cham_native_theme(state, fallback, &out);
    assert(out.metrics.screen_width == fallback->metrics.screen_width);
    for (int y = 0; y < height; ++y) {
        Canvas canvas = canvas_make(row, (Rect){0, y, width, 1});
        cham_native_background(state, &canvas, (Rect){0, 0, width, height}, fallback, true);
        assert(row[0] == row[width - 1]);
        assert(cham_contrast(row[0], out.colors.text) >= 450);
        assert(cham_contrast(row[0], out.colors.accent) >= 450);
        assert(cham_contrast(row[0], out.colors.text_secondary) >= 450);
        if (!y) assert(row[0] == out.colors.backdrop_top);
        if (y == height - 1) assert(row[0] == out.colors.backdrop_bottom);
    }
    assert(cham_contrast(out.colors.selection_text, out.colors.selection_background) >= 450);
    assert(cham_contrast(out.colors.header_text, out.colors.header_top) >= 450);
    assert(cham_contrast(out.colors.danger, out.colors.background) >= 450);
    assert(cham_contrast(out.colors.success, out.colors.background) >= 450);
}

int main(void)
{
    Theme fallback = {.colors = {.background = 0x1234}, .metrics = {.screen_width = 480}};
    ChamNative state = {0};
    Color art[256];
    Image cover = {.pixels = art, .width = 16, .height = 16};
    const Color cases[] = {0xffff, 0, 0xf800, 0x07e0, 0x001f, 0x8410, 0xffe0, 0x7bef};
    uint32_t seed = 7;
    unsigned generation = 0;
    for (unsigned k = 0; k < 108; ++k) {
        for (unsigned i = 0; i < 256; ++i) {
            seed = seed * 1664525u + 1013904223u;
            art[i] = k < 8 ? cases[k] : (Color)(seed >> 16);
        }
        ++generation;
        for (int m = CHAM_ADAPTIVE; m <= CHAM_DARK; ++m) {
            assert(cham_native_update(&state, generation, (ChamMode)m, cover));
            assert(!cham_native_update(&state, generation, (ChamMode)m, cover));
            assert(state.valid);
            check_strip(&state, &fallback, 480, 222);
            check_strip(&state, &fallback, 222, 480);
        }
    }
    assert(cham_native_update(&state, ++generation, CHAM_ADAPTIVE, (Image){0}));
    assert(!state.valid);
    Theme out;
    cham_native_theme(&state, &fallback, &out);
    assert(out.colors.background == fallback.colors.background);
    Color row[4] = {0, 0, 0, 0};
    Canvas canvas = canvas_make(row, (Rect){0, 0, 4, 1});
    cham_native_background(&state, &canvas, (Rect){0, 0, 4, 1}, &fallback, true);
    assert(row[0] == 0x1234 && row[3] == 0x1234);
    puts("PASS: 324 native palette cases, 648 orientation renders, cache and fallback checks");
}
