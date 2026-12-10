/* src/kfx/palette/PaletteCache.c */
#include "pre_inc.h"
#include "kfx/palette/PaletteCache.h"
#include "kfx/platform/PlatformManager.h"
#include <zlib.h>
#include <stdio.h>
#include <string.h>
#if defined(_WIN32)
#include <direct.h> /* _mkdir */
#else
#include <sys/stat.h> /* mkdir */
#endif
#include "post_inc.h"

#define PALETTE_CACHE_MAGIC   0x504C5443u /* "PLTC" */
#define PALETTE_CACHE_VERSION 1u

struct PaletteCacheHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t palette_crc32;
    uint32_t payload_size; /* sum of the five tables' sizes, as this build
                            * computes them -- bumping PALETTE_CACHE_VERSION
                            * is still required whenever a compute_* function
                            * changes its output without changing a table's
                            * size, but this catches a struct layout change. */
};

static uint32_t palette_cache_payload_size(const struct PaletteSlot *slot)
{
    return (uint32_t)(sizeof(*slot->fade) + sizeof(*slot->alpha) + sizeof(*slot->rgb2idx)
        + PALETTE_COLORS + PALETTE_COLORS);
}

static void build_cache_path(char *buf, size_t buflen, uint32_t crc)
{
    /* Create both levels -- don't rely on PlatformManager_GetUserPrefDir()'s
     * own directory already existing (SDL's SDL_GetPrefPath() happens to
     * pre-create it, but that's not a contract this code should lean on). */
#if defined(_WIN32)
    _mkdir(PlatformManager_GetUserPrefDir());
#else
    mkdir(PlatformManager_GetUserPrefDir(), 0755);
#endif
    snprintf(buf, buflen, "%s/palette_cache", PlatformManager_GetUserPrefDir());
#if defined(_WIN32)
    _mkdir(buf);
#else
    mkdir(buf, 0755);
#endif
    snprintf(buf, buflen, "%s/palette_cache/%08x.palcache", PlatformManager_GetUserPrefDir(), crc);
}

TbBool PaletteCache_TryLoad(const unsigned char source_palette[PALETTE_SIZE], struct PaletteSlot *out_slot)
{
    uint32_t crc = (uint32_t)crc32(0, source_palette, PALETTE_SIZE);
    char path[600];
    build_cache_path(path, sizeof(path), crc);

    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }

    struct PaletteCacheHeader header;
    TbBool ok = true;
    if (fread(&header, sizeof(header), 1, f) != 1) {
        ok = false;
    } else if (header.magic != PALETTE_CACHE_MAGIC || header.version != PALETTE_CACHE_VERSION
               || header.palette_crc32 != crc
               || header.payload_size != palette_cache_payload_size(out_slot)) {
        ok = false; /* stale/foreign/corrupt, or this build's table layout
                     * changed since the file was written -- recompute. */
    }
    if (ok && fread(out_slot->fade, sizeof(*out_slot->fade), 1, f) != 1) ok = false;
    if (ok && fread(out_slot->alpha, sizeof(*out_slot->alpha), 1, f) != 1) ok = false;
    if (ok && fread(out_slot->rgb2idx, sizeof(*out_slot->rgb2idx), 1, f) != 1) ok = false;
    if (ok && fread(out_slot->red_shift, PALETTE_COLORS, 1, f) != 1) ok = false;
    if (ok && fread(out_slot->white_shift, PALETTE_COLORS, 1, f) != 1) ok = false;

    fclose(f);
    return ok;
}

void PaletteCache_Save(const unsigned char source_palette[PALETTE_SIZE], const struct PaletteSlot *slot)
{
    uint32_t crc = (uint32_t)crc32(0, source_palette, PALETTE_SIZE);
    char path[600];
    build_cache_path(path, sizeof(path), crc);

    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return; /* unwritable -- silently skip caching, same as before */
    }
    struct PaletteCacheHeader header = { PALETTE_CACHE_MAGIC, PALETTE_CACHE_VERSION, crc, palette_cache_payload_size(slot) };
    fwrite(&header, sizeof(header), 1, f);
    fwrite(slot->fade, sizeof(*slot->fade), 1, f);
    fwrite(slot->alpha, sizeof(*slot->alpha), 1, f);
    fwrite(slot->rgb2idx, sizeof(*slot->rgb2idx), 1, f);
    fwrite(slot->red_shift, PALETTE_COLORS, 1, f);
    fwrite(slot->white_shift, PALETTE_COLORS, 1, f);
    fclose(f);
}
