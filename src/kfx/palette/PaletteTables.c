/* src/kfx/palette/PaletteTables.c */
#include "pre_inc.h"
#include "kfx/palette/PaletteTables.h"
#include "kfx/palette/PaletteRegistry.h"
#include "kfx/palette/PaletteCache.h"
#include "vidmode.h"
#include "vidfade.h"
#include "bflib_video.h"
#include "front_simple.h" /* extern unsigned char *engine_palette; -- a pointer, not a fixed array */
#include <stdint.h>
#include <string.h>
#include "post_inc.h"

void PaletteTables_InitDefault(void)
{
    static const TbPixel abyss_colours[] = {160, 1, 253};

    PaletteRegistry_Init();
    const struct PaletteSlot *slot0 = Palette_GetSlot(PALETTE_HANDLE_DEFAULT);

    if (!PaletteCache_TryLoad(engine_palette, (struct PaletteSlot *)slot0)) {
        compute_fade_tables(slot0->fade, engine_palette, engine_palette);
        compute_alpha_tables(slot0->alpha, engine_palette, engine_palette);
        compute_rgb2idx_table(*slot0->rgb2idx, engine_palette);
        compute_shifted_palette_table(slot0->red_shift, engine_palette, engine_palette, 20, -10, -10);
        compute_shifted_palette_table(slot0->white_shift, engine_palette, engine_palette, 48, 48, 48);
        PaletteCache_Save(engine_palette, slot0);
    }
    /* record which palette these derived tables belong to, on both the
     * compute and the cache-hit path -- Palette_Register()'s dedup and any
     * future Palette_GetSlot() lookup by content rely on this being set. */
    memcpy((void *)slot0->source_palette, engine_palette, PALETTE_SIZE);

    lbDisplay.FadeTable = pixmap.fade_tables;
    TbPixel cblack = 144;
    /* Update black color -- moved verbatim from the old init_fades_table() */
    for (int32_t i = 0; i < 8192; i++) {
        if (pixmap.fade_tables[i] == 0) {
            pixmap.fade_tables[i] = cblack;
        }
    }
    for (int i = 0; i < 256; i++) {
        pixmap.map_abyss[i] = abyss_colours[pixmap.ghost[i] * 3 >> 8];
    }
    fade_tables_ready = 1;
}
