/* src/kfx/palette/PaletteTables.h */
#ifndef KFX_PALETTE_TABLES_H
#define KFX_PALETTE_TABLES_H

#ifdef __cplusplus
extern "C" {
#endif

/** Computes (or loads from cache) the default palette's five derived
 *  tables into slot 0 -- i.e. into the legacy globals pixmap,
 *  alpha_sprite_table, colours, red_pal, white_pal, via PaletteRegistry's
 *  aliasing. Call exactly once at startup, replacing the old
 *  init_fades_table()+init_alpha_table()+init_colours() call sites. */
void PaletteTables_InitDefault(void);

#ifdef __cplusplus
}
#endif
#endif
