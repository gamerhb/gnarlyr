/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAMELEON_H
#define CHAMELEON_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef enum { CHAM_ADAPTIVE, CHAM_LIGHT, CHAM_DARK } ChamMode;
typedef struct { uint16_t background, secondary, accent, text, muted; bool light; } ChamPalette;
/* pixels are host-order RGB565; stride is in pixels. On false, leave out unchanged. */
bool cham_extract(const uint16_t *pixels, size_t width, size_t height, size_t stride, ChamMode mode, ChamPalette *out);
uint16_t cham_gradient(const ChamPalette *p, unsigned row, unsigned height);
/* Contrast ratio times 100, rounded down, using quantized sRGB channels. */
unsigned cham_contrast(uint16_t a, uint16_t b);
#endif
