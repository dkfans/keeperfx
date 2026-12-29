/******************************************************************************/
/** @file SaveSpriteNames.cpp
 *     SPRN chunk: the names of the mod animations and icons whose numbers a save holds, and the mapping of
 *     those numbers, on load, to the ones this run gave the same names.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "config_magic.h"
#include "config_objects.h"
#include "config_trapdoor.h"
#include "custom_sprites.h"
#include "engine_render.h"
#include "game_legacy.h"
#include "gui_msgs.h"
#include "sprites.h"
#include "thing_data.h"
#include "thing_effects.h"
#include "post_inc.h"

#include <algorithm>
#include <cstring>

#include "kfx/save/SaveManager_Internal.h"
#include "kfx/save/SaveSpriteNames.h"
#include "kfx/save/core/save_bytes.h"

namespace savegame {
namespace {

/** The table ids of the SPRN chunk. */
enum SpriteTableId : uint16_t {
    STI_Animation = 1,
    STI_Icon = 2,
};

constexpr CustomGraphicsKind TABLE_KINDS[2] = { CGK_Animation, CGK_Icon };
constexpr uint16_t TABLE_IDS[2] = { STI_Animation, STI_Icon };

/** The first number of the mod graphics of a table; numbers below it are built in and never change. */
int64_t first_mod_number(int table)
{
    return (table == 0) ? KEEPERSPRITE_ADD_OFFSET : GUI_PANEL_SPRITES_COUNT;
}

const char *table_noun(int table)
{
    return (table == 0) ? "animation" : "icon";
}

/** The animation a thing's model config gives it, for a thing whose saved animation has no match. */
bool config_animation(const Thing *thing, int32_t *anim)
{
    switch (thing->class_id)
    {
    case TCls_Trap:       *anim = get_trap_model_stats(thing->model)->sprite_anim_idx; return true;
    case TCls_Object:     *anim = get_object_model_stats(thing->model)->sprite_anim_idx; return true;
    case TCls_Shot:       *anim = get_shot_model_stats(thing->model)->sprite_anim_idx; return true;
    case TCls_EffectElem: *anim = get_effect_element_model_stats(thing->model)->sprite_idx; return true;
    default:              return false; /* creatures work theirs out again every turn */
    }
}

} // namespace

enum SaveResult WriteSpriteNames(SaveBuffer *out, SaveError *err)
{
    int failed = save_buf_u16(out, 2);
    for (int table = 0; table < 2; table++)
    {
        const int count = custom_graphics_count(TABLE_KINDS[table]);
        failed |= save_buf_u16(out, TABLE_IDS[table]);
        failed |= save_buf_u32(out, static_cast<uint32_t>(count));
        for (int idx = 0; idx < count; idx++)
        {
            CustomGraphicsEntry entry;
            custom_graphics_at(TABLE_KINDS[table], idx, &entry);
            const size_t name_len = strnlen(entry.name, UINT16_MAX);
            failed |= save_buf_u16(out, static_cast<uint16_t>(name_len));
            failed |= save_buf_append(out, entry.name, static_cast<uint32_t>(name_len));
            failed |= save_buf_u32(out, static_cast<uint32_t>(entry.first_id));
            failed |= save_buf_u32(out, static_cast<uint32_t>(entry.fp_first_id));
            failed |= save_buf_u32(out, static_cast<uint32_t>(entry.frames));
        }
    }
    return (failed != 0) ? save_fail(err, SVR_NoMemory, "out of memory writing the sprite name table") : SVR_Ok;
}

bool SpriteRemapper::Parse(const uint8_t *data, uint32_t len)
{
    active_ = false;
    for (Table &table : tables_)
    {
        table.entries.clear();
        table.ranges.clear();
    }
    if ((data == nullptr) || (len == 0))
        return true;
    savebytes::ByteReader reader(data, len);
    const auto table_count = reader.Get<uint16_t>();
    for (uint32_t table_idx = 0; (table_idx < table_count) && reader.ok(); table_idx++)
    {
        const auto id = reader.Get<uint16_t>();
        const auto count = reader.Get<uint32_t>();
        if (count > reader.left() / 14) /* a name's length and three numbers at least */
            reader.Fail();
        const int table = (id == STI_Animation) ? 0 : ((id == STI_Icon) ? 1 : -1);
        for (uint32_t idx = 0; (idx < count) && reader.ok(); idx++)
        {
            uint16_t name_len;
            const uint8_t *name = reader.TakeString(&name_len);
            const auto first_id = static_cast<int32_t>(reader.Get<uint32_t>());
            const auto fp_first_id = static_cast<int32_t>(reader.Get<uint32_t>());
            const auto frames = static_cast<int32_t>(reader.Get<uint32_t>());
            if (!reader.ok() || (table < 0)) /* a table this build doesn't know is from a newer one */
                continue;
            Table &dst = tables_[table];
            Entry entry{ std::string(reinterpret_cast<const char *>(name), name_len), false, 0, 0, 0, false };
            CustomGraphicsEntry now;
            if (custom_graphics_find(TABLE_KINDS[table], entry.name.c_str(), &now))
            {
                entry.found_now = true;
                entry.now_first_id = now.first_id;
                entry.now_fp_first_id = now.fp_first_id;
                entry.now_frames = now.frames;
            }
            const auto entry_idx = static_cast<uint32_t>(dst.entries.size());
            dst.entries.push_back(std::move(entry));
            if (frames > 0)
            {
                dst.ranges.push_back(Range{ first_id, frames, entry_idx, false });
                if ((table == 0) && (fp_first_id != 0) && (fp_first_id != first_id))
                    dst.ranges.push_back(Range{ fp_first_id, frames, entry_idx, true });
            }
        }
    }
    if (!reader.ok())
    {
        for (Table &table : tables_)
        {
            table.entries.clear();
            table.ranges.clear();
        }
        return false;
    }
    for (Table &table : tables_)
        std::sort(table.ranges.begin(), table.ranges.end(), [](const Range &a, const Range &b) { return a.start < b.start; });
    active_ = true;
    return true;
}

SaveSpriteRemap SpriteRemapper::OverlayHook()
{
    return SaveSpriteRemap{ &SpriteRemapper::MapHook, this };
}

bool SpriteRemapper::MapHook(void *context, uint8_t sprite_ref, int64_t stored, int64_t *mapped)
{
    return static_cast<SpriteRemapper *>(context)->Map(sprite_ref, stored, mapped);
}

bool SpriteRemapper::Map(uint8_t sprite_ref, int64_t stored, int64_t *mapped)
{
    const int table = (sprite_ref == SSR_Animation) ? 0 : 1;
    if (!active_ || (stored < first_mod_number(table)))
    {
        *mapped = stored;
        return true;
    }
    Table &dst = tables_[table];
    auto range = std::upper_bound(dst.ranges.begin(), dst.ranges.end(), stored,
        [](int64_t value, const Range &candidate) { return value < candidate.start; });
    if (range == dst.ranges.begin())
    {
        unmatched_++;
        return false;
    }
    --range;
    const int64_t offset = stored - range->start;
    if (offset >= range->frames)
    {
        unmatched_++; /* a number no name covers, such as frames of a sprite a later file replaced */
        return false;
    }
    Entry &entry = dst.entries[range->entry];
    if (!entry.found_now || (offset >= entry.now_frames))
    {
        if (!entry.reported)
        {
            SAVEWARN("the save's mod %s \"%s\" %s; using the config's instead", table_noun(table), entry.name.c_str(),
                entry.found_now ? "has fewer frames now" : "isn't loaded now");
            entry.reported = true;
        }
        unmatched_++;
        return false;
    }
    *mapped = (range->first_person ? entry.now_fp_first_id : entry.now_first_id) + offset;
    if (*mapped != stored)
        changed_++;
    return true;
}

void SpriteRemapper::RemapStruct(const SaveStructDesc *desc, uint8_t *base)
{
    for (uint32_t field_idx = 0; field_idx < desc->field_count; field_idx++)
    {
        const SaveFieldDesc *field = &desc->fields[field_idx];
        if (!save_field_included(field, SVM_Save))
            continue;
        if (field->stored_type == SV_STRUCT)
        {
            const uint32_t count = save_field_count(field);
            const uint32_t elem = field->mem_size / count;
            for (uint32_t idx = 0; idx < count; idx++)
                RemapStruct(field->sub, base + field->offset + (static_cast<size_t>(idx) * elem));
            continue;
        }
        if ((field->sprite_ref == SSR_None) || (field->stored_type == SV_UNION))
            continue;
        const uint32_t count = save_field_count(field);
        const uint32_t elem = field->mem_size / count;
        for (uint32_t idx = 0; idx < count; idx++)
        {
            uint8_t *bytes = base + field->offset + (static_cast<size_t>(idx) * elem);
            SaveValue value;
            save_value_load_mem(bytes, elem, field->stored_type, &value);
            if (value.is_float)
                continue;
            const int64_t stored = value.neg ? -static_cast<int64_t>(value.mag) : static_cast<int64_t>(value.mag);
            int64_t mapped;
            if (Map(field->sprite_ref, stored, &mapped))
            {
                if (mapped == stored)
                    continue;
            }
            else if (desc == &save_desc_Thing)
            {
                auto *thing = reinterpret_cast<Thing *>(base);
                int32_t anim;
                if (config_animation(thing, &anim))
                {
                    set_thing_animation(thing, anim, -1);
                    if (thing->anim_time >= (thing->max_frames << 8))
                        thing->anim_time = 0;
                }
                continue;
            }
            else
            {
                mapped = field->default_value;
            }
            value.neg = (mapped < 0);
            value.mag = value.neg ? static_cast<uint64_t>(-mapped) : static_cast<uint64_t>(mapped);
            save_value_store_mem(bytes, elem, field->stored_type, &value, 1);
        }
    }
}

void SpriteRemapper::RemapGame(Game *game_state)
{
    if (!active_)
        return;
    RemapStruct(&save_desc_Game, reinterpret_cast<uint8_t *>(game_state));
    // A custom message keeps its icon in plyr_idx
    for (GuiMessage &message : game_state->messages)
    {
        if (message.type != MsgType_Custom)
            continue;
        int64_t mapped;
        message.plyr_idx = Map(SSR_Icon, message.plyr_idx, &mapped) ? static_cast<short>(mapped) : 0;
    }
}

void SpriteRemapper::LogSummary(const char *fname) const
{
    if ((changed_ > 0) || (unmatched_ > 0))
        SAVELOG("\"%s\": %u mod graphics numbers moved to the same names now, %u had no match", fname,
            (unsigned)changed_, (unsigned)unmatched_);
}

} // namespace savegame
