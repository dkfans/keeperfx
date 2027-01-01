/* src/kfx/palette/PaletteRegistry.h */
#ifndef KFX_PALETTE_REGISTRY_H
#define KFX_PALETTE_REGISTRY_H

#include "vidmode.h"   /* struct TbColorTables, struct TbAlphaTables */
#include "vidfade.h"    /* TbRGBColorTable */
#include "bflib_video.h" /* PALETTE_SIZE */

#ifdef __cplusplus
extern "C" {
#endif

typedef int PaletteHandle;
#define PALETTE_HANDLE_INVALID  (-1)
#define PALETTE_HANDLE_DEFAULT  (0)

struct PaletteSlot {
    struct TbColorTables *fade;
    struct TbAlphaTables *alpha;
    TbRGBColorTable       *rgb2idx;
    unsigned char         *red_shift;   /* 256 bytes */
    unsigned char         *white_shift; /* 256 bytes */
    unsigned char          source_palette[PALETTE_SIZE];
};

/** Must be called once at startup, before any of PaletteTables_InitDefault()'s
 *  compute/cache calls run. Wires slot 0's pointers at the pre-existing
 *  legacy globals (pixmap, alpha_sprite_table, colours, red_pal, white_pal) --
 *  no allocation, no copy, so every existing reader of those globals is
 *  unaffected by this subsystem's existence. */
void PaletteRegistry_Init(void);

/** Returns the handle for source_palette, registering a new slot (computing
 *  its derived tables) if this exact palette hasn't been seen this session.
 *  Returns the same handle for repeat calls with identical bytes. Never
 *  returns PALETTE_HANDLE_INVALID; a generous internal safety cap on slot
 *  count (hundreds) guards against runaway growth from a hashing bug, not
 *  from real content, and asserts rather than silently misbehaving if ever
 *  hit. */
PaletteHandle Palette_Register(const unsigned char source_palette[PALETTE_SIZE]);

/** NULL for an invalid/unknown handle. */
const struct PaletteSlot *Palette_GetSlot(PaletteHandle handle);

/** Frees every slot except PALETTE_HANDLE_DEFAULT. Called at level teardown. */
void Palette_UnregisterLevelPalettes(void);

#ifdef __cplusplus
}
#endif
#endif
