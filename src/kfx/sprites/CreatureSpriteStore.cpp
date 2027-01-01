/** @file CreatureSpriteStore.cpp
 *     One owner for creature frames; frees only frames the renderer has finished with. */
#include "pre_inc.h"
#include "kfx/sprites/CreatureSpriteStore.h"
#include "kfx/sprites/CreatureSpriteLoader.h"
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

bool CreatureSpriteStore::Init(std::shared_ptr<ICreatureFrameSource> original, std::vector<KeeperSprite> original_meta)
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
    m_retired_bytes = 0;
    m_misses = 0;
    CreatureSpriteLoader_PublishModGeneration(m_mod_generation);
    return true;
}

void CreatureSpriteStore::Shutdown()
{
    // Only called after the renderer and the loader have stopped; nothing can still read.
    m_retired.clear();
    m_original.clear();
    m_mod.clear();
    m_jobs.clear();
    m_original_source.reset();
    m_mod_source.reset();
    m_resident_bytes = 0;
    m_retired_bytes = 0;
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

bool CreatureSpriteStore::load_now(uint32_t frame_id, Entry& entry)
{
    if (entry.read_failed)
        return false;
    const bool is_mod = frame_id >= KEEPERSPRITE_ADD_OFFSET;
    ICreatureFrameSource* source = m_original_source.get();
    if (is_mod)
        source = m_mod_source.get();
    if (source == nullptr)
        return false;
    m_misses++;
    SPRITESDBG(7, "Frame %u was needed before it loaded; reading it now", (unsigned)frame_id);
    FrameBytes frame_bytes;
    if (!source->Read(frame_id, CFR_32, frame_bytes)) {
        SPRITESERROR("Could not read %s creature frame %u", is_mod ? "mod" : "original", (unsigned)frame_id);
        entry.read_failed = true;
        return false;
    }
    entry.bytes = std::move(frame_bytes.bytes);
    entry.size = frame_bytes.size;
    m_resident_bytes += entry.size;
    return true;
}

bool CreatureSpriteStore::RequestAnimation(uint32_t first_frame_id, CreatureLoadPriority priority)
{
    const KeeperSprite* first = Meta(first_frame_id);
    if (first == nullptr)
        return false;
    const uint32_t count = first->Rotable ? 5u * first->FramesCount : first->FramesCount;
    if (count == 0)
        return true;
    const bool is_mod = first_frame_id >= KEEPERSPRITE_ADD_OFFSET;
    const uint32_t last_frame_id = first_frame_id + count - 1;
    // Both tables are contiguous, so a valid last frame on the same side means every frame is valid.
    if (entry_for(last_frame_id) == nullptr || ((last_frame_id >= KEEPERSPRITE_ADD_OFFSET) != is_mod))
        return false;
    std::shared_ptr<ICreatureFrameSource> source;
    if (is_mod) {
        // Until the mod set is sealed its slot table may still change; such frames load on first draw.
        if (m_mod_source == nullptr || !m_mod_source->IsSealed())
            return true;
        source = m_mod_source;
    } else {
        source = m_original_source;
    }
    if (source == nullptr)
        return true;
    const uint32_t generation = is_mod ? m_mod_generation : 0;
    m_jobs.clear();
    for (uint32_t frame_id = first_frame_id; frame_id <= last_frame_id; frame_id++) {
        Entry* entry = entry_for(frame_id);
        if (entry->bytes || entry->read_failed)
            continue;
        // A frame waiting behind the prefetch gets a second job up front; Pump drops whichever result lands second.
        const bool needed = (priority == CLP_Needed);
        if (entry->queued && (entry->queued_needed || !needed))
            continue;
        entry->queued = true;
        entry->queued_needed = entry->queued_needed || needed;
        m_jobs.push_back(CreatureLoadJob{ frame_id, CFR_32, generation, source });
    }
    CreatureSpriteLoader_Queue(m_jobs.data(), m_jobs.size(), priority);
    m_jobs.clear();
    return true;
}

bool CreatureSpriteStore::Acquire(uint32_t frame_id, uint64_t current_frame, CreatureFrameView* out)
{
    Entry* entry = entry_for(frame_id);
    if (entry == nullptr)
        return false;
    if (!entry->bytes && !load_now(frame_id, *entry))
        return false;
    const bool is_mod = frame_id >= KEEPERSPRITE_ADD_OFFSET;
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
    m_retired_bytes += entry.size;
    m_retired.push_back(Retired{ std::move(entry.bytes), entry.size, entry.last_used });
    entry.size = 0;
}

bool CreatureSpriteStore::RegisterModFrame(uint32_t slot, ModFrameLocation location)
{
    if (m_mod_source == nullptr || slot >= m_mod.size() || !m_mod_source->Register(slot, std::move(location))) {
        SPRITESWARN("Ignoring mod creature frame for slot %u", (unsigned)slot);
        return false;
    }
    return true;
}

void CreatureSpriteStore::BeginModSet(const uint8_t* conversion_table, size_t table_size)
{
    for (Entry& entry : m_mod) {
        retire(entry);
        entry.read_failed = false;
        entry.queued = false;   // jobs still in flight carry the old generation; the loader skips them
        entry.queued_needed = false;
    }
    std::fill(m_mod_meta.begin(), m_mod_meta.end(), KeeperSprite{});
    if (conversion_table == nullptr || table_size == 0)
        SPRITESWARN("No palette conversion table; mod creature frames will not load");
    // Queued jobs keep the old source alive through their own reference.
    m_mod_source = std::make_shared<ModZipFrameSource>(KEEPERSPRITE_ADD_OFFSET, (uint32_t)m_mod.size(),
                                                       conversion_table, table_size);
    // New content may reuse ids 16384+; a new generation makes old GPU copies stop matching.
    m_mod_generation = (m_mod_generation + 1) & 0x0FFFFFFFu;
    if (m_mod_generation == 0)
        m_mod_generation = 1;
    CreatureSpriteLoader_PublishModGeneration(m_mod_generation);
}

void CreatureSpriteStore::SealModSet()
{
    if (m_mod_source != nullptr)
        m_mod_source->Seal();
}

void CreatureSpriteStore::take_loaded(CreatureLoadResult& result)
{
    const bool is_mod = result.frame_id >= KEEPERSPRITE_ADD_OFFSET;
    // A replaced mod set: its slots now hold other frames, and their queued flags belong to the new set.
    if (is_mod && result.generation != m_mod_generation)
        return;
    Entry* entry = entry_for(result.frame_id);
    if (entry == nullptr)
        return;
    entry->queued = false;
    entry->queued_needed = false;
    if (entry->bytes || entry->read_failed)
        return; // read already by a draw or an earlier job, or already reported as unreadable
    if (!result.ok) {
        SPRITESERROR("Could not load %s creature frame %u", is_mod ? "mod" : "original", (unsigned)result.frame_id);
        entry->read_failed = true;
        return;
    }
    entry->bytes = std::move(result.bytes.bytes);
    entry->size = result.bytes.size;
    m_resident_bytes += entry->size;
}

void CreatureSpriteStore::Pump(uint64_t completed_frames)
{
    CreatureLoadResult result;
    while (CreatureSpriteLoader_TakeDone(result))
        take_loaded(result);
    result.source.reset();
    size_t keep = 0;
    for (size_t i = 0; i < m_retired.size(); i++) {
        if (m_retired[i].last_used < completed_frames) {
            m_retired_bytes -= m_retired[i].size;
            continue; // unique_ptr frees when overwritten/erased below
        }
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
void CreatureSprites_Shutdown(void)
{
    CreatureSpriteLoader_Shutdown(); // the worker reads from the store's sources
    g_store.Shutdown();
}
TbBool CreatureSprites_RequestAnimation(uint32_t first_frame_id) { return g_store.RequestAnimation(first_frame_id, CLP_Needed); }
TbBool CreatureSprites_PrefetchAnimation(uint32_t first_frame_id) { return g_store.RequestAnimation(first_frame_id, CLP_Prefetch); }
uint32_t CreatureSprites_Misses(void) { return g_store.Misses(); }
TbBool CreatureSprites_Acquire(uint32_t frame_id, struct CreatureFrameView* out)
{
    return g_store.Acquire(frame_id, RendererFrameCounter_Current(), out);
}
struct KeeperSprite* CreatureSprites_Meta(uint32_t frame_id) { return g_store.Meta(frame_id); }
uint32_t CreatureSprites_OriginalCount(void) { return g_store.OriginalCount(); }
struct KeeperSprite* CreatureSprites_ModMetaSlot(uint32_t slot) { return g_store.ModMetaSlot(slot); }
TbBool CreatureSprites_RegisterModFrame(uint32_t slot, const char* zip_path, const char* entry_name,
                                       uint64_t zip_dir_pos, uint64_t zip_file_num,
                                       int32_t x, int32_t y, int32_t width, int32_t height)
{
    if (zip_path == nullptr || entry_name == nullptr)
        return false;
    ModFrameLocation location;
    location.zip_path = zip_path;
    location.entry_name = entry_name;
    location.zip_dir_pos = zip_dir_pos;
    location.zip_file_num = zip_file_num;
    location.x = x;
    location.y = y;
    location.width = width;
    location.height = height;
    return g_store.RegisterModFrame(slot, std::move(location));
}
void CreatureSprites_BeginModSet(const uint8_t* conversion_table, uint32_t table_size)
{
    g_store.BeginModSet(conversion_table, table_size);
}
void CreatureSprites_SealModSet(void) { g_store.SealModSet(); }
void CreatureSprites_Pump(void) { g_store.Pump(RendererCompletedFrame()); }
}

CreatureSpriteStore& creature_sprite_store() { return g_store; }
