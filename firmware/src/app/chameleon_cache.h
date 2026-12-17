#pragma once

#include "../../../experiments/chameleon/native_theme.h"
#include "cover_cache.h"
#include "player.h"

typedef struct ChameleonCache {
    ThemeColors colors;
    uint32_t token;
    uint32_t generation;
    uint8_t base;
    bool current;
    bool valid;
} ChameleonCache;

typedef struct PaletteModuleEntry {
    uint32_t magic;
    void (*refresh)(ChameleonCache *cache, const Player *player, const CoverCache *covers,
                    bool current, uint16_t album, unsigned base);
} PaletteModuleEntry;

extern const PaletteModuleEntry PALETTE_MODULE_ENTRY;
