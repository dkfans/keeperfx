/** @file CreatureSpriteStore.cpp
 *     One owner for creature frames; frees only frames the renderer has finished with. */
#include "pre_inc.h"
#include "kfx/sprites/CreatureSpriteStore.h"
#include "kfx/sprites/JtyFrameSource.h"
#include "kfx/sprites/SpritesLog.h"
#include "kfx/renderer/RendererManager.h"
#include "kfx/renderer/RendererFrameCounter.h"
#include "engine_render.h"   // KEEPERSPRITE_ADD_OFFSET, KEEPERSPRITE_ADD_NUM
#include "bflib_filelst.h"   // modify_data_load_filename_function
#include "config.h"          // prepare_file_path, FGrp_StdData
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include "post_inc.h"

bool CreatureSpriteStore::Init(std::unique_ptr<ICreatureFrameSource> original, std::vector<KeeperSprite> original_meta)
{
    if (original == nullptr)
        return false;
    m_original_source = std::move(original);
    m_original_meta = std::move(original_meta);
    m_original.clear();
    m_original.resize(m_original_meta.size());
    m_mod_meta.assign(KEEPERSPRITE_ADD_NUM, KeeperSprite{});
    m_mod.clear();
    m_mod.resize(KEEPERSPRITE_ADD_NUM);
    m_resident_bytes = 0;
    return true;
}

void CreatureSpriteStore::Shutdown()
{
    // Only called after the renderer has stopped; nothing can still read.
    m_retired.clear();
    m_original.clear();
    m_mod.clear();
    m_original_source.reset();
    m_resident_bytes = 0;
}

CreatureSpriteStore::Entry* CreatureSpriteStore::entry_for(uint32_t frame_id)
{
    if (frame_id >= KEEPERSPRITE_ADD_OFFSET) {
        uint32_t slot = frame_id - KEEPERSPRITE_ADD_OFFSET;
        return slot < m_mod.size() ? &m_mod[slot] : nullptr;
    }
    return frame_id < m_original.size() ? &m_original[frame_id] : nullptr;
}

KeeperSprite* CreatureSpriteStore::Meta(uint32_t frame_id)
{
    if (frame_id >= KEEPERSPRITE_ADD_OFFSET) {
        uint32_t slot = frame_id - KEEPERSPRITE_ADD_OFFSET;
        return slot < m_mod_meta.size() ? &m_mod_meta[slot] : nullptr;
    }
    return frame_id < m_original_meta.size() ? &m_original_meta[frame_id] : nullptr;
}

KeeperSprite* CreatureSpriteStore::ModMetaSlot(uint32_t slot)
{
    return slot < m_mod_meta.size() ? &m_mod_meta[slot] : nullptr;
}

bool CreatureSpriteStore::load_original(uint32_t frame_id, Entry& entry)
{
    if (entry.read_failed)
        return false;
    FrameBytes frame_bytes;
    if (!m_original_source->Read(frame_id, CFR_32, frame_bytes)) {
        SPRITESERROR("Could not read original creature frame %u", (unsigned)frame_id);
        entry.read_failed = true;
        return false;
    }
    entry.bytes = std::move(frame_bytes.bytes);
    entry.size = frame_bytes.size;
    m_resident_bytes += entry.size;
    return true;
}

bool CreatureSpriteStore::RequireAnimation(uint32_t first_frame_id)
{
    if (first_frame_id >= KEEPERSPRITE_ADD_OFFSET)
        return true; // mod frames are adopted when the mod set loads
    const KeeperSprite* first = Meta(first_frame_id);
    if (first == nullptr)
        return false;
    const uint32_t count = first->Rotable ? 5u * first->FramesCount : first->FramesCount;
    for (uint32_t i = 0; i < count; i++) {
        Entry* entry = entry_for(first_frame_id + i);
        if (entry == nullptr)
            return false;
        if (!entry->bytes && !load_original(first_frame_id + i, *entry))
            return false;
    }
    return true;
}

bool CreatureSpriteStore::Acquire(uint32_t frame_id, uint64_t current_frame, CreatureFrameView* out)
{
    Entry* entry = entry_for(frame_id);
    if (entry == nullptr)
        return false;
    const bool is_mod = frame_id >= KEEPERSPRITE_ADD_OFFSET;
    if (!entry->bytes) {
        if (is_mod || !load_original(frame_id, *entry))
            return false;
    }
    entry->last_used = current_frame;
    out->data = entry->bytes.get();
    out->size = entry->size;
    out->meta = Meta(frame_id);
    out->cache_key = creature_frame_cache_key(frame_id, CFR_32, is_mod ? m_mod_generation : 0);
    return true;
}

void CreatureSpriteStore::retire(Entry& entry)
{
    if (!entry.bytes)
        return;
    m_resident_bytes -= entry.size;
    m_retired.push_back(Retired{ std::move(entry.bytes), entry.size, entry.last_used });
    entry.size = 0;
}

void CreatureSpriteStore::AdoptModFrame(uint32_t slot, unsigned char* rle_bytes, uint32_t size)
{
    if (slot >= m_mod.size() || rle_bytes == nullptr || size == 0) {
        SPRITESWARN("Ignoring mod creature frame for slot %u with %u bytes", (unsigned)slot, (unsigned)size);
        free(rle_bytes);
        return;
    }
    Entry& entry = m_mod[slot];
    retire(entry);
    entry.bytes.reset(new uint8_t[size]);
    memcpy(entry.bytes.get(), rle_bytes, size);
    free(rle_bytes);
    entry.size = size;
    entry.last_used = 0;
    m_resident_bytes += size;
}

void CreatureSpriteStore::BeginModSet()
{
    for (Entry& entry : m_mod)
        retire(entry);
    std::fill(m_mod_meta.begin(), m_mod_meta.end(), KeeperSprite{});
    // New content may reuse ids 16384+; a new generation makes old GPU copies stop matching.
    m_mod_generation = (m_mod_generation + 1) & 0x0FFFFFFFu;
    if (m_mod_generation == 0)
        m_mod_generation = 1;
}

void CreatureSpriteStore::Pump(uint64_t completed_frames)
{
    size_t keep = 0;
    for (size_t i = 0; i < m_retired.size(); i++) {
        if (m_retired[i].last_used < completed_frames)
            continue; // unique_ptr frees when overwritten/erased below
        if (keep != i)
            m_retired[keep] = std::move(m_retired[i]);
        keep++;
    }
    m_retired.resize(keep);
}

// ---------------------------------------------------------------- C API
static CreatureSpriteStore g_store;

extern "C" {
TbBool CreatureSprites_Init(void)
{
    // Each path resolves the way the game's own loaders do, so alternative data dirs keep working.
    // prepare_file_path returns a shared buffer, hence the immediate copies.
#ifdef SPRITE_FORMAT_V2
    const std::string table_path = modify_data_load_filename_function("data/thingspr-32.tab");
    const std::string frames_path = prepare_file_fmtpath(FGrp_StdData, "thingspr-%d.jty", 32);
#else
    const std::string table_path = modify_data_load_filename_function("data/creature.tab");
    const std::string frames_path = prepare_file_path(FGrp_StdData, "creature.jty");
#endif
    auto source = std::make_unique<JtyFrameSource>();
    std::vector<KeeperSprite> meta;
    if (!source->Open(table_path.c_str(), frames_path.c_str(), meta))
        return false;
    SPRITESLOG("%u original creature frames indexed", (unsigned)meta.size());
    return g_store.Init(std::move(source), std::move(meta));
}
void CreatureSprites_Shutdown(void) { g_store.Shutdown(); }
TbBool CreatureSprites_RequireAnimation(uint32_t first_frame_id) { return g_store.RequireAnimation(first_frame_id); }
TbBool CreatureSprites_Acquire(uint32_t frame_id, struct CreatureFrameView* out)
{
    return g_store.Acquire(frame_id, RendererFrameCounter_Current(), out);
}
struct KeeperSprite* CreatureSprites_Meta(uint32_t frame_id) { return g_store.Meta(frame_id); }
uint32_t CreatureSprites_OriginalCount(void) { return g_store.OriginalCount(); }
struct KeeperSprite* CreatureSprites_ModMetaSlot(uint32_t slot) { return g_store.ModMetaSlot(slot); }
void CreatureSprites_AdoptModFrame(uint32_t slot, unsigned char* rle_bytes, uint32_t size) { g_store.AdoptModFrame(slot, rle_bytes, size); }
void CreatureSprites_BeginModSet(void) { g_store.BeginModSet(); }
void CreatureSprites_Pump(void) { g_store.Pump(RendererCompletedFrame()); }
}

CreatureSpriteStore& creature_sprite_store() { return g_store; }
