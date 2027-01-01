/** @file ModZipFrameSource.h
 *     Creature frames from mod and level zips, decoded from their PNG only when read. */
#ifndef KFX_SPRITES_MODZIPFRAMESOURCE_H
#define KFX_SPRITES_MODZIPFRAMESOURCE_H

#include "kfx/sprites/ICreatureFrameSource.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/** Where one frame's PNG lives in its zip. */
struct ModFrameLocation {
    std::string zip_path;
    std::string entry_name;
    uint64_t zip_dir_pos = 0;   ///< minizip's unz64_file_pos, so Read can jump to the entry.
    uint64_t zip_file_num = 0;
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;
    int32_t height = 0;
    bool registered = false;
};

class ModZipFrameSource : public ICreatureFrameSource {
public:
    /** conversion_table maps 6-bit RGB to palette indices; it is copied, so Read never shares it. */
    ModZipFrameSource(uint32_t first_frame_id, uint32_t slot_count,
                      const uint8_t* conversion_table, size_t table_size);
    ModZipFrameSource(const ModZipFrameSource&) = delete;
    ModZipFrameSource& operator=(const ModZipFrameSource&) = delete;

    /** Game thread, before Seal. */
    bool Register(uint32_t slot, ModFrameLocation location);
    /** After this the slot table never changes, so the loader thread may Read. */
    void Seal() { m_sealed = true; }
    bool IsSealed() const { return m_sealed; }

    bool Read(uint32_t frame_id, uint8_t resolution, FrameBytes& out) override;

private:
    uint32_t m_first_frame_id;
    std::vector<ModFrameLocation> m_slots;   // sized once, so registering never moves it
    std::vector<uint8_t> m_conversion_table;
    bool m_sealed = false;
};

#endif
