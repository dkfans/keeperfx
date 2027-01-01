/** @file stubs.cpp
 *     Link stand-ins for the engine functions the sprite store refers to, so its test needs no game code. */
#include "pre_inc.h"
#include "kfx/sprites/JtyFrameSource.h"
#include "kfx/sprites/ModZipFrameSource.h"
#include "kfx/sprites/CreatureSpriteLoader.h"
#include <deque>
#include "kfx/renderer/RendererManager.h"
#include "kfx/renderer/RendererFrameCounter.h"
#include "bflib_filelst.h"
#include "config.h"
#include <cstring>
#include "post_inc.h"

uint64_t RendererCompletedFrame(void) { return 0; }
uint64_t RendererFrameCounter_Current() { return 0; }

static const char* no_filename(const char* filename) { return filename; }
ModifyDataLoadFnameFunc* modify_data_load_filename_function = no_filename;

char* prepare_file_path(short, const char*)
{
    static char empty[1] = "";
    return empty;
}

JtyFrameSource::~JtyFrameSource() = default;
bool JtyFrameSource::Open(const char*, const char*, std::vector<KeeperSprite>&) { return false; }
bool JtyFrameSource::Read(uint32_t, uint8_t, FrameBytes&) { return false; }

// Stands in for the zip reader: a registered slot reads as 64 fixed bytes.
ModZipFrameSource::ModZipFrameSource(uint32_t first_frame_id, uint32_t slot_count, const uint8_t*, size_t)
    : m_first_frame_id(first_frame_id), m_slots(slot_count) {}

bool ModZipFrameSource::Register(uint32_t slot, ModFrameLocation location)
{
    if (m_sealed || slot >= m_slots.size())
        return false;
    location.registered = true;
    m_slots[slot] = std::move(location);
    return true;
}

bool ModZipFrameSource::Read(uint32_t frame_id, uint8_t, FrameBytes& out)
{
    const uint32_t slot = frame_id - m_first_frame_id;
    if (slot >= m_slots.size() || !m_slots[slot].registered)
        return false;
    out.size = 64;
    out.bytes.reset(new uint8_t[out.size]);
    memset(out.bytes.get(), 0x5A, out.size);
    return true;
}

// Stands in for the loader thread: a queued job is read at once, so the tests need no waiting.
static std::deque<CreatureLoadResult> g_done;
static uint32_t g_mod_generation = 0;

void CreatureSpriteLoader_Queue(const CreatureLoadJob* jobs, size_t count, enum CreatureLoadPriority)
{
    for (size_t i = 0; i < count; i++) {
        const CreatureLoadJob& job = jobs[i];
        CreatureLoadResult result{job.frame_id, job.resolution, job.generation, {}, false, job.source};
        if (job.generation == 0 || job.generation == g_mod_generation)
            result.ok = job.source->Read(job.frame_id, job.resolution, result.bytes);
        g_done.push_back(std::move(result));
    }
}

void CreatureSpriteLoader_PublishModGeneration(uint32_t generation) { g_mod_generation = generation; }

bool CreatureSpriteLoader_TakeDone(CreatureLoadResult& out)
{
    if (g_done.empty())
        return false;
    out = std::move(g_done.front());
    g_done.pop_front();
    return true;
}

void CreatureSpriteLoader_Shutdown() { g_done.clear(); }
