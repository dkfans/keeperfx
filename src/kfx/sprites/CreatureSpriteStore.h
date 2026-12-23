/** @file CreatureSpriteStore.h
 *     Owner of all creature frames. Game thread only. */
#ifndef KFX_SPRITES_CREATURESPRITESTORE_H
#define KFX_SPRITES_CREATURESPRITESTORE_H

#include "kfx/sprites/CreatureSprites.h"
#include "kfx/sprites/ICreatureFrameSource.h"
#include "creature_graphics.h"   // struct KeeperSprite
#include <memory>
#include <vector>

class CreatureSpriteStore {
public:
    bool Init(std::unique_ptr<ICreatureFrameSource> original, std::vector<KeeperSprite> original_meta);
    void Shutdown();
    void Pump(uint64_t completed_frames);

    bool RequireAnimation(uint32_t first_frame_id);
    bool Acquire(uint32_t frame_id, uint64_t current_frame, CreatureFrameView* out);

    KeeperSprite* Meta(uint32_t frame_id);
    uint32_t OriginalCount() const { return (uint32_t)m_original_meta.size(); }
    KeeperSprite* ModMetaSlot(uint32_t slot);
    void AdoptModFrame(uint32_t slot, unsigned char* rle_bytes, uint32_t size);
    void BeginModSet();

    uint64_t ResidentBytes() const { return m_resident_bytes; }

private:
    struct Entry {
        std::unique_ptr<uint8_t[]> bytes;   // null = absent
        uint32_t size = 0;
        uint64_t last_used = 0;
        bool read_failed = false;            // stops a bad frame being re-read and re-logged every draw
    };
    struct Retired {
        std::unique_ptr<uint8_t[]> bytes;
        uint32_t size = 0;
        uint64_t last_used = 0;
    };
    Entry* entry_for(uint32_t frame_id);
    bool load_original(uint32_t frame_id, Entry& entry);
    void retire(Entry& entry);

    std::unique_ptr<ICreatureFrameSource> m_original_source;
    std::vector<KeeperSprite> m_original_meta;
    std::vector<KeeperSprite> m_mod_meta;
    std::vector<Entry> m_original;     // indexed by frame_id, resolution CFR_32
    std::vector<Entry> m_mod;          // indexed by frame_id - KEEPERSPRITE_ADD_OFFSET
    std::vector<Retired> m_retired;
    uint32_t m_mod_generation = 1;
    uint64_t m_resident_bytes = 0;
};

/** The one store behind the CreatureSprites_* calls. */
CreatureSpriteStore& creature_sprite_store();

#endif
