/* src/kfx/palette/PaletteRegistry.c */
#include "pre_inc.h"
#include "kfx/palette/PaletteRegistry.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "post_inc.h"

#define PALETTE_REGISTRY_MAX_SLOTS 256  /* safety net only, see header comment */

static struct PaletteSlot *slots[PALETTE_REGISTRY_MAX_SLOTS];
static int slot_count = 0;

void PaletteRegistry_Init(void)
{
    if (slot_count > 0) {
        return; /* already initialised */
    }
    slots[0] = (struct PaletteSlot *)calloc(1, sizeof(struct PaletteSlot));
    assert(slots[0] != NULL);
    slots[0]->fade        = &pixmap;
    slots[0]->alpha        = &alpha_sprite_table;
    slots[0]->rgb2idx      = &colours;
    slots[0]->red_shift    = red_pal;
    slots[0]->white_shift  = white_pal;
    memset(slots[0]->source_palette, 0, PALETTE_SIZE); /* set by PaletteTables_InitDefault() */
    slot_count = 1;
}

static int find_slot_by_palette(const unsigned char source_palette[PALETTE_SIZE])
{
    for (int i = 0; i < slot_count; i++) {
        if (memcmp(slots[i]->source_palette, source_palette, PALETTE_SIZE) == 0) {
            return i;
        }
    }
    return -1;
}

PaletteHandle Palette_Register(const unsigned char source_palette[PALETTE_SIZE])
{
    int existing = find_slot_by_palette(source_palette);
    if (existing >= 0) {
        return (PaletteHandle)existing;
    }
    assert(slot_count < PALETTE_REGISTRY_MAX_SLOTS);
    struct PaletteSlot *slot = (struct PaletteSlot *)calloc(1, sizeof(struct PaletteSlot));
    assert(slot != NULL);
    slot->fade        = (struct TbColorTables *)calloc(1, sizeof(struct TbColorTables));
    slot->alpha       = (struct TbAlphaTables *)calloc(1, sizeof(struct TbAlphaTables));
    slot->rgb2idx     = (TbRGBColorTable *)calloc(1, sizeof(TbRGBColorTable));
    slot->red_shift   = (unsigned char *)calloc(1, PALETTE_COLORS);
    slot->white_shift = (unsigned char *)calloc(1, PALETTE_COLORS);
    memcpy(slot->source_palette, source_palette, PALETTE_SIZE);

    compute_fade_tables(slot->fade, slot->source_palette, slot->source_palette);
    compute_alpha_tables(slot->alpha, slot->source_palette, slot->source_palette);
    compute_rgb2idx_table(*slot->rgb2idx, slot->source_palette);
    compute_shifted_palette_table(slot->red_shift, slot->source_palette, slot->source_palette, 20, -10, -10);
    compute_shifted_palette_table(slot->white_shift, slot->source_palette, slot->source_palette, 48, 48, 48);

    slots[slot_count] = slot;
    PaletteHandle handle = (PaletteHandle)slot_count;
    slot_count++;
    return handle;
}

const struct PaletteSlot *Palette_GetSlot(PaletteHandle handle)
{
    if (handle < 0 || handle >= slot_count) {
        return NULL;
    }
    return slots[handle];
}

void Palette_UnregisterLevelPalettes(void)
{
    for (int i = 1; i < slot_count; i++) {
        free(slots[i]->fade);
        free(slots[i]->alpha);
        free(slots[i]->rgb2idx);
        free(slots[i]->red_shift);
        free(slots[i]->white_shift);
        free(slots[i]);
        slots[i] = NULL;
    }
    slot_count = 1;
}
