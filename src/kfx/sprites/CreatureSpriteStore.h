/** @file CreatureSpriteStore.h
 *     Owner of all creature frames. Game thread only. */
#ifndef KFX_SPRITES_CREATURESPRITESTORE_H
#define KFX_SPRITES_CREATURESPRITESTORE_H

#include "kfx/sprites/CreatureSprites.h"
#include "kfx/sprites/ICreatureFrameSource.h"
#include "kfx/sprites/ModZipFrameSource.h"
#include "kfx/sprites/CreatureSpriteLoader.h"
#include "creature_graphics.h"   // struct KeeperSprite
#include <memory>
#include <vector>

class CreatureSpriteStore {
public:
    bool Init(std::shared_ptr<ICreatureFrameSource> original, std::vector<KeeperSprite> original_meta);
    void Shutdown();
    void Pump(uint64_t completed_frames);

    /** Queues every frame of the animation that is not held yet; never blocks. */
    bool RequestAnimation(uint32_t first_frame_id, CreatureLoadPriority priority);
    /** Reads the frame now if it has not loaded yet, counting that as a miss. */
    bool Acquire(uint32_t frame_id, uint64_t current_frame, CreatureFrameView* out);

    KeeperSprite* Meta(uint32_t frame_id);
    uint32_t OriginalCount() const { return (uint32_t)m_original_meta.size(); }
    KeeperSprite* ModMetaSlot(uint32_t slot);
    bool RegisterModFrame(uint32_t slot, ModFrameLocation location);
    void BeginModSet(const uint8_t* conversion_table, size_t table_size);
    void SealModSet();

    uint64_t ResidentBytes() const { return m_resident_bytes; }
    uint64_t RetiredBytes() const { return m_retired_bytes; }
    uint32_t Misses() const { return m_misses; }

private:
    struct Entry {
        std::unique_ptr<uint8_t[]> bytes;   // null = absent
        uint32_t size = 0;
        uint64_t last_used = 0;
        bool read_failed = false;            // stops a bad frame being re-read and re-logged every draw
        bool queued = false;                 // a loader job for it is in flight
        bool queued_needed = false;          // one of those jobs is in the Needed queue
    };
    struct Retired {
        std::unique_ptr<uint8_t[]> bytes;
        uint32_t size = 0;
        uint64_t last_used = 0;
    };
    Entry* entry_for(uint32_t frame_id);
    bool load_now(uint32_t frame_id, Entry& entry);
    void take_loaded(CreatureLoadResult& result);
    void retire(Entry& entry);

    std::shared_ptr<ICreatureFrameSource> m_original_source;
    std::shared_ptr<ModZipFrameSource> m_mod_source;
    std::vector<KeeperSprite> m_original_meta;
    std::vector<KeeperSprite> m_mod_meta;
    std::vector<Entry> m_original;     // indexed by frame_id, resolution CFR_32
    std::vector<Entry> m_mod;          // indexed by frame_id - KEEPERSPRITE_ADD_OFFSET
    std::vector<Retired> m_retired;
    uint32_t m_mod_generation = 1;
    uint64_t m_resident_bytes = 0;
    uint64_t m_retired_bytes = 0;
    uint32_t m_misses = 0;
    std::vector<CreatureLoadJob> m_jobs;   // reused so a request with nothing to load allocates nothing
};

/** The one store behind the CreatureSprites_* calls. */
CreatureSpriteStore& creature_sprite_store();

#endif
