/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "chameleon.h"
#include "gfx/image.h"
#include "ui/theme.h"

/* Caller supplies a new generation whenever decoded artwork is replaced or invalidated.
 * No borrowed artwork pointer is retained. Missing art selects the supplied fallback. */
typedef struct {
    ChamPalette palette;
    uint32_t generation;
    ChamMode mode;
    bool known;
    bool valid;
} ChamNative;
bool cham_native_update(ChamNative *state, uint32_t generation, ChamMode mode, Image cover);
void cham_native_theme(const ChamNative *state, const Theme *fallback, Theme *out);
void cham_native_background(const ChamNative *state, Canvas *canvas, Rect area,
                            const Theme *fallback, bool gradient);
