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

TbBool CreatureSprites_RequireAnimation(uint32_t first_frame_id);
TbBool CreatureSprites_Acquire(uint32_t frame_id, struct CreatureFrameView* out);

struct KeeperSprite* CreatureSprites_Meta(uint32_t frame_id);
uint32_t CreatureSprites_OriginalCount(void);

struct KeeperSprite* CreatureSprites_ModMetaSlot(uint32_t slot);
void   CreatureSprites_AdoptModFrame(uint32_t slot, unsigned char* rle_bytes, uint32_t size);
void   CreatureSprites_BeginModSet(void);

#ifdef __cplusplus
}
#endif
#endif
