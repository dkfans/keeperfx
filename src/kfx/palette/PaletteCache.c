/* src/kfx/palette/PaletteCache.c */
#include "pre_inc.h"
#include "kfx/palette/PaletteCache.h"
#include "kfx/platform/PlatformManager.h"
#include "bflib_fileio.h"
#include <zlib.h>
#include <stdio.h>
#include <string.h>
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
    /* No manual mkdir needed: LbFileOpen(..., Lb_FILE_MODE_NEW) creates every
     * missing parent directory for the path it's given. */
    snprintf(buf, buflen, "%s/palette_cache/%08x.palcache", PlatformManager_GetUserPrefDir(), crc);
}

TbBool PaletteCache_TryLoad(const unsigned char source_palette[PALETTE_SIZE], struct PaletteSlot *out_slot)
{
    uint32_t crc = (uint32_t)crc32(0, source_palette, PALETTE_SIZE);
    char path[600];
    build_cache_path(path, sizeof(path), crc);

    TbFileHandle fh = LbFileOpen(path, Lb_FILE_MODE_READ_ONLY);
    if (fh == NULL) {
        return false;
    }

    struct PaletteCacheHeader header;
    TbBool ok = true;
    if (LbFileRead(fh, &header, sizeof(header)) != (int)sizeof(header)) {
        ok = false;
    } else if (header.magic != PALETTE_CACHE_MAGIC || header.version != PALETTE_CACHE_VERSION
               || header.palette_crc32 != crc
               || header.payload_size != palette_cache_payload_size(out_slot)) {
        ok = false; /* stale/foreign/corrupt, or this build's table layout
                     * changed since the file was written -- recompute. */
    }
    if (ok && LbFileRead(fh, out_slot->fade, sizeof(*out_slot->fade)) != (int)sizeof(*out_slot->fade)) ok = false;
    if (ok && LbFileRead(fh, out_slot->alpha, sizeof(*out_slot->alpha)) != (int)sizeof(*out_slot->alpha)) ok = false;
    if (ok && LbFileRead(fh, out_slot->rgb2idx, sizeof(*out_slot->rgb2idx)) != (int)sizeof(*out_slot->rgb2idx)) ok = false;
    if (ok && LbFileRead(fh, out_slot->red_shift, PALETTE_COLORS) != PALETTE_COLORS) ok = false;
    if (ok && LbFileRead(fh, out_slot->white_shift, PALETTE_COLORS) != PALETTE_COLORS) ok = false;

    LbFileClose(fh);
    return ok;
}

void PaletteCache_Save(const unsigned char source_palette[PALETTE_SIZE], const struct PaletteSlot *slot)
{
    uint32_t crc = (uint32_t)crc32(0, source_palette, PALETTE_SIZE);
    char path[600];
    build_cache_path(path, sizeof(path), crc);

    TbFileHandle fh = LbFileOpen(path, Lb_FILE_MODE_NEW);
    if (fh == NULL) {
        return; /* unwritable -- silently skip caching, same as before */
    }
    struct PaletteCacheHeader header = { PALETTE_CACHE_MAGIC, PALETTE_CACHE_VERSION, crc, palette_cache_payload_size(slot) };
    LbFileWrite(fh, &header, sizeof(header));
    LbFileWrite(fh, slot->fade, sizeof(*slot->fade));
    LbFileWrite(fh, slot->alpha, sizeof(*slot->alpha));
    LbFileWrite(fh, slot->rgb2idx, sizeof(*slot->rgb2idx));
    LbFileWrite(fh, slot->red_shift, PALETTE_COLORS);
    LbFileWrite(fh, slot->white_shift, PALETTE_COLORS);
    LbFileClose(fh);
}
