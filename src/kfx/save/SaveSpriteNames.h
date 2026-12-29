/******************************************************************************/
/** @file SaveSpriteNames.h
 *     SPRN chunk: the names of the mod animations and icons whose numbers a save holds, and the mapping of
 *     those numbers, on load, to the ones this run gave the same names.
 */
/******************************************************************************/
#ifndef KFX_SAVE_SPRITE_NAMES_H
#define KFX_SAVE_SPRITE_NAMES_H

#include <cstdint>
#include <string>
#include <vector>

#include "kfx/save/core/save_codec.h"
#include "kfx/save/core/save_schema.h"

struct Game;

namespace savegame {

/** Writes the SPRN chunk body from the mod animations and icons loaded now. */
enum SaveResult WriteSpriteNames(SaveBuffer *out, SaveError *err);

/** Maps the mod graphics numbers of a loaded save to the numbers this run uses. */
class SpriteRemapper {
public:
    /** Reads a SPRN body. With none (a save older than the chunk) every number is kept as it is. False when the
     *  body is damaged; the remapper then keeps every number too. Call after the mod files are loaded. */
    bool Parse(const uint8_t *data, uint32_t len);
    /** For save_config_overlay_apply. */
    SaveSpriteRemap OverlayHook();
    /** Maps every graphics-number field the save stores in game_state. A number with no match takes its
     *  fallback: a thing's animation from its model's config, other fields their default value. */
    void RemapGame(Game *game_state);
    /** One line when any number changed or had no match. */
    void LogSummary(const char *fname) const;

private:
    /** The numbers of one named entry in the save, by view. */
    struct Range {
        int64_t start;
        int32_t frames;
        uint32_t entry;
        bool first_person;
    };
    struct Entry {
        std::string name;
        bool found_now;
        /* The numbers this run gave the name. */
        int32_t now_first_id;
        int32_t now_fp_first_id;
        int32_t now_frames;
        bool reported;
    };
    struct Table {
        std::vector<Entry> entries;
        std::vector<Range> ranges;   /* sorted by start */
    };

    static bool MapHook(void *context, uint8_t sprite_ref, int64_t stored, int64_t *mapped);
    bool Map(uint8_t sprite_ref, int64_t stored, int64_t *mapped);
    void RemapStruct(const SaveStructDesc *desc, uint8_t *base);

    Table tables_[2];   /* animations, icons */
    bool active_ = false;
    uint32_t changed_ = 0;
    uint32_t unmatched_ = 0;
};

} // namespace savegame

#endif
