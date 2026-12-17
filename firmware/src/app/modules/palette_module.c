#include "chameleon_cache.h"
#include "screen_modules.h"
#include "theme_runtime.h"

static void refresh(ChameleonCache *cache, const Player *player, const CoverCache *covers,
                    bool current, uint16_t album, unsigned base)
{
    ChamMode mode = base == THEME_CHAMELEON_LIGHT  ? CHAM_LIGHT
                    : base == THEME_CHAMELEON_DARK ? CHAM_DARK
                                                   : CHAM_ADAPTIVE;
    bool same_cover = cache->valid && cache->generation == covers->full_generation;
    if (same_cover && cache->token != player->current_token) {
        if (covers->full_album == LIBRARY_NONE) {
            same_cover = covers->full_track == player->track;
        } else {
            LibraryTrack record;
            same_cover = library_read_track(player->library, player->track, &record) &&
                         record.album == covers->full_album;
        }
    }
    if (same_cover && cache->base == base) {
        return;
    }
    cache->valid = false;
    if (current || same_cover) {
        if (!current) {
            album = covers->full_album;
        }
        Image image = {0};
        if ((album == LIBRARY_NONE && covers->full_track != player->track) ||
            cover_cache_full(covers, album, &image) != COVER_LOADED) {
            return;
        }
        ChamNative native = {0};
        (void)cham_native_update(&native, covers->full_generation, mode, image);
        if (native.valid) {
            Theme theme = {0};
            cham_native_theme(&native, &theme, &theme);
            cache->colors = theme.colors;
            cache->valid = true;
        }
    }
}

const PaletteModuleEntry PALETTE_MODULE_ENTRY = {SCREEN_MODULE_MAGIC(SCREEN_MODULE_PALETTE),
                                                 refresh};
