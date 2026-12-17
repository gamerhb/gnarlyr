/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_theme.h"

bool cham_native_update(ChamNative *state, uint32_t generation, ChamMode mode, Image cover)
{
    if (state->known && state->generation == generation && state->mode == mode) {
        return false;
    }
    state->known = true;
    state->generation = generation;
    state->mode = mode;
    state->valid = cover.width > 0 && cover.height > 0 &&
                   cham_extract(cover.pixels, (size_t)cover.width, (size_t)cover.height,
                                (size_t)cover.width, mode, &state->palette);
    return true;
}

static Color semantic(const ChamPalette *p, Color preferred)
{
    for (int step = 0; step <= 16; ++step) {
        Color candidate = color_between(preferred, p->text, step, 16);
        if (cham_contrast(candidate, p->background) >= 460 &&
            cham_contrast(candidate, p->secondary) >= 460) {
            return candidate;
        }
    }
    return p->text;
}

void cham_native_theme(const ChamNative *state, const Theme *fallback, Theme *out)
{
    *out = *fallback;
    if (!state->valid) {
        return;
    }
    const ChamPalette *p = &state->palette;
    out->colors = (ThemeColors){
        .background = p->background, .text = p->text,
        .text_secondary = p->muted, .text_tertiary = p->muted,
        .selection_background = p->secondary, .selection_top = p->secondary,
        .selection_shine = p->secondary, .selection_text = p->text,
        .header_background = p->background, .header_top = p->secondary,
        .header_text = p->text, .divider = color_between(p->background, p->text, 1, 5),
        .scrollbar_thumb = p->accent, .danger = semantic(p, COLOR_RGB(220, 55, 50)),
        .success = semantic(p, COLOR_RGB(30, 160, 85)), .chevron = p->muted,
        .accent = p->accent, .accent_alt = p->muted,
        .backdrop_top = p->background, .backdrop_bottom = p->secondary,
    };
    out->horizon = false;
    out->header_rule = false;
    out->draw_art = NULL;
    out->art_context = NULL;
    out->visual_style = NULL;
}

void cham_native_background(const ChamNative *state, Canvas *canvas, Rect area,
                            const Theme *fallback, bool gradient)
{
    if (!state->valid) {
        canvas_fill_rect(canvas, area, fallback->colors.background);
        return;
    }
    if (!gradient) {
        canvas_fill_rect(canvas, area, state->palette.background);
        return;
    }
    canvas_fill_gradient(canvas, area, state->palette.background, state->palette.secondary);
}
