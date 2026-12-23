/** @file ICreatureFrameSource.h
 *     Where frame bytes come from. The store never knows file formats. */
#ifndef KFX_SPRITES_ICREATUREFRAMESOURCE_H
#define KFX_SPRITES_ICREATUREFRAMESOURCE_H

#include <cstdint>
#include <memory>

struct FrameBytes {
    std::unique_ptr<uint8_t[]> bytes;
    uint32_t size = 0;
};

class ICreatureFrameSource {
public:
    virtual ~ICreatureFrameSource() = default;
    /** Reads one frame. Game thread only. */
    virtual bool Read(uint32_t frame_id, uint8_t resolution, FrameBytes& out) = 0;
};

#endif
