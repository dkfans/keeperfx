/** @file CreatureSprites.h
 *     Creature frame data for game code. One owner (the creature sprite store);
 *     memory is freed only after the renderer finishes the last frame that used it. */
#ifndef KFX_SPRITES_CREATURESPRITES_H
#define KFX_SPRITES_CREATURESPRITES_H

#include <stdint.h>
#include "bflib_basics.h"
#include "kfx/sprites/CreatureFrameKey.h"

#ifdef __cplusplus
extern "C" {
#endif

struct KeeperSprite;

/** What a draw needs for one frame. `data` is valid until the renderer completes the current frame;
 *  `meta` only until the mod set changes. */
struct CreatureFrameView {
    const unsigned char* data;        /**< RLE bytes. */
    uint32_t size;
    const struct KeeperSprite* meta;
    uint64_t cache_key;               /**< creature_frame_cache_key(); stable while content is. */
};

TbBool CreatureSprites_Init(void);
void   CreatureSprites_Shutdown(void);
void   CreatureSprites_Pump(void);

/** Starts loading the animation's frames in the background; never blocks.
 *  False if the animation is out of range. */
TbBool CreatureSprites_RequestAnimation(uint32_t first_frame_id);
/** Like RequestAnimation, but served after every request made for a draw. */
TbBool CreatureSprites_PrefetchAnimation(uint32_t first_frame_id);
/** A frame not loaded yet is read on the spot; each such read counts as a miss. */
TbBool CreatureSprites_Acquire(uint32_t frame_id, struct CreatureFrameView* out);
uint32_t CreatureSprites_Misses(void);

struct KeeperSprite* CreatureSprites_Meta(uint32_t frame_id);
uint32_t CreatureSprites_OriginalCount(void);

struct KeeperSprite* CreatureSprites_ModMetaSlot(uint32_t slot);
/** Records where a mod frame's PNG is; it is decoded when first needed. Between BeginModSet and SealModSet. */
TbBool CreatureSprites_RegisterModFrame(uint32_t slot, const char* zip_path, const char* entry_name,
                                       uint64_t zip_dir_pos, uint64_t zip_file_num,
                                       int32_t x, int32_t y, int32_t width, int32_t height);
/** conversion_table maps 6-bit RGB to palette indices; the store keeps its own copy. */
void   CreatureSprites_BeginModSet(const uint8_t* conversion_table, uint32_t table_size);
/** No more mod frames will be registered; they may now load in the background. */
void   CreatureSprites_SealModSet(void);

#ifdef __cplusplus
}
#endif
#endif
