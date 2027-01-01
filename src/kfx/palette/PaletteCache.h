/* src/kfx/palette/PaletteCache.h */
#ifndef KFX_PALETTE_CACHE_H
#define KFX_PALETTE_CACHE_H

#include "kfx/palette/PaletteRegistry.h"
#include "bflib_basics.h" /* TbBool */

#ifdef __cplusplus
extern "C" {
#endif

/** Tries to load a previously-cached blob for source_palette, keyed by a
 *  CRC32 of its 768 bytes (not file size -- fixes the stale-cache bug).
 *  On a hit, fills out_slot->fade/alpha/rgb2idx/red_shift/white_shift
 *  (which the caller must already have allocated) and returns true.
 *  On a miss (no file, hash mismatch, or truncated/corrupt file), returns
 *  false and leaves out_slot untouched. */
TbBool PaletteCache_TryLoad(const unsigned char source_palette[PALETTE_SIZE], struct PaletteSlot *out_slot);

/** Best-effort save. If the cache directory can't be created or written
 *  (e.g. a sandboxed/unwritable HOME), does nothing and returns silently --
 *  same graceful-degradation behavior the old FGrp_StdData path had on a
 *  read-only install, just relocated to a directory that is normally
 *  writable in the first place. */
void PaletteCache_Save(const unsigned char source_palette[PALETTE_SIZE], const struct PaletteSlot *slot);

#ifdef __cplusplus
}
#endif
#endif
