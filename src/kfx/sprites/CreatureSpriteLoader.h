/** @file CreatureSpriteLoader.h
 *     Background loading of creature frames. */
#ifndef KFX_SPRITES_CREATURESPRITELOADER_H
#define KFX_SPRITES_CREATURESPRITELOADER_H

#include "kfx/sprites/ICreatureFrameSource.h"
#include <cstddef>
#include <cstdint>
#include <memory>

/** Which queue a job goes to; the worker empties Needed before it takes any Prefetch job. */
enum CreatureLoadPriority {
    CLP_Prefetch = 0, /**< Bulk loading ahead of play, such as every creature at level start. */
    CLP_Needed   = 1, /**< A frame that is about to be drawn: an animation just started or is on screen. */
};

/** One frame to load. */
struct CreatureLoadJob {
    uint32_t frame_id;
    uint8_t resolution;
    /** Mod set the frame belongs to; 0 for original frames, which never go stale. */
    uint32_t generation;
    /** Shared so that replacing a source cannot free it under a queued job. */
    std::shared_ptr<ICreatureFrameSource> source;
};

/** A finished job. bytes are only meaningful when ok is true; a skipped stale job comes back not ok. */
struct CreatureLoadResult {
    uint32_t frame_id;
    uint8_t resolution;
    uint32_t generation;
    FrameBytes bytes;
    bool ok;
    /** Handed back so the last reference to a source is dropped on the game thread. */
    std::shared_ptr<ICreatureFrameSource> source;
};

// Queue, TakeDone, Shutdown and PublishModGeneration are called from the game thread only.
void CreatureSpriteLoader_Queue(const CreatureLoadJob* jobs, size_t count, enum CreatureLoadPriority priority);
/** The current mod set; queued mod jobs of any other generation are skipped without being read. */
void CreatureSpriteLoader_PublishModGeneration(uint32_t generation);
bool CreatureSpriteLoader_TakeDone(CreatureLoadResult& out);
/** Stops the worker and drops everything queued or finished. */
void CreatureSpriteLoader_Shutdown();

#endif
