/** @file CreatureFrameKey.h
 *     Identity of one creature frame at one resolution, and its GPU cache key. */
#ifndef KFX_SPRITES_CREATUREFRAMEKEY_H
#define KFX_SPRITES_CREATUREFRAMEKEY_H

#include <stdint.h>

/** Resolution sets a creature frame can be held at. */
enum CreatureFrameResolution {
    CFR_32  = 0, /**< The original game's frames (creature.jty / thingspr-32). */
    CFR_128 = 1, /**< Reserved for a 128 px pack. */
};

/** "No cache key": the frame bypasses the GPU cache. */
#define CREATURE_FRAME_KEY_NONE UINT64_MAX

/** frame_id in the top 32 bits, resolution in 4 bits, content generation in 28 bits. */
static inline uint64_t creature_frame_cache_key(uint32_t frame_id, uint8_t resolution, uint32_t generation)
{
    return ((uint64_t)frame_id << 32) | ((uint64_t)(resolution & 0xFu) << 28) | (uint64_t)(generation & 0x0FFFFFFFu);
}

#endif
