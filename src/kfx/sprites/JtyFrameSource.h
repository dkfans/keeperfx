/** @file JtyFrameSource.h
 *     The original game's creature frames: a frame table (.tab) and one data file (.jty). */
#ifndef KFX_SPRITES_JTYFRAMESOURCE_H
#define KFX_SPRITES_JTYFRAMESOURCE_H

#include "kfx/sprites/ICreatureFrameSource.h"
#include "bflib_fileio.h"        // TbFileHandle
#include "creature_graphics.h"   // struct KeeperSprite
#include <string>
#include <thread>
#include <vector>

class JtyFrameSource : public ICreatureFrameSource {
public:
    JtyFrameSource() = default;
    JtyFrameSource(const JtyFrameSource&) = delete;
    JtyFrameSource& operator=(const JtyFrameSource&) = delete;
    ~JtyFrameSource() override;

    /** Loads the frame table into out_meta and opens the data file. */
    bool Open(const char* table_path, const char* frames_path, std::vector<KeeperSprite>& out_meta);
    bool Read(uint32_t frame_id, uint8_t resolution, FrameBytes& out) override;

private:
    std::vector<uint32_t> m_offsets;   // data offset per frame, plus the end of the file
    TbFileHandle m_file = nullptr;     // only for the thread that called Open
    std::thread::id m_owner_thread;
    std::string m_frames_path;         // other threads open their own handle from this
};

#endif
