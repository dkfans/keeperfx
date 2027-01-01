/** @file CreatureSpriteLoader.cpp
 *     Background loading of creature frames. The worker reads files only;
 *     it never logs and never touches game state. */
#include "pre_inc.h"
#include "kfx/sprites/CreatureSpriteLoader.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>
#include "post_inc.h"

namespace {

class CreatureSpriteLoader
{
public:
    ~CreatureSpriteLoader() { Shutdown(); }

    void Queue(const CreatureLoadJob* jobs, size_t count, CreatureLoadPriority priority)
    {
        if (count == 0)
            return;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            std::deque<CreatureLoadJob>& queue = (priority == CLP_Needed) ? m_needed_jobs : m_prefetch_jobs;
            queue.insert(queue.end(), jobs, jobs + count);
            if (!m_worker.joinable())
            {
                m_quit = false;
                m_worker = std::thread(&CreatureSpriteLoader::WorkerMain, this);
            }
        }
        m_wake.notify_one();
    }

    bool TakeDone(CreatureLoadResult& out)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_done.empty())
            return false;
        out = std::move(m_done.front());
        m_done.pop_front();
        return true;
    }

    void Shutdown()
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_quit = true;
        }
        m_wake.notify_one();
        if (m_worker.joinable())
            m_worker.join();
        std::lock_guard<std::mutex> lock(m_mutex);
        m_needed_jobs.clear();
        m_prefetch_jobs.clear();
        m_done.clear();
    }

    void PublishModGeneration(uint32_t generation)
    {
        m_mod_generation.store(generation, std::memory_order_release);
    }

private:
    void WorkerMain()
    {
        for (;;)
        {
            CreatureLoadJob job;
            {
                std::unique_lock<std::mutex> lock(m_mutex);
                m_wake.wait(lock, [this] { return m_quit || !m_needed_jobs.empty() || !m_prefetch_jobs.empty(); });
                if (m_quit)
                    return;
                std::deque<CreatureLoadJob>& queue = m_needed_jobs.empty() ? m_prefetch_jobs : m_needed_jobs;
                job = std::move(queue.front());
                queue.pop_front();
            }
            CreatureLoadResult result{ job.frame_id, job.resolution, job.generation, {}, false, {} };
            // A replaced mod set's frames would only be thrown away, so they are not read.
            const bool stale = (job.generation != 0)
                && (job.generation != m_mod_generation.load(std::memory_order_acquire));
            if (!stale)
                result.ok = job.source->Read(job.frame_id, job.resolution, result.bytes);
            result.source = std::move(job.source);
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_done.push_back(std::move(result));
            }
        }
    }

    std::mutex m_mutex;
    std::condition_variable m_wake;
    std::deque<CreatureLoadJob> m_needed_jobs;
    std::deque<CreatureLoadJob> m_prefetch_jobs;
    std::deque<CreatureLoadResult> m_done;
    std::thread m_worker;
    bool m_quit = false;
    std::atomic<uint32_t> m_mod_generation{ 0 };
};

CreatureSpriteLoader g_loader;

} // namespace

void CreatureSpriteLoader_Queue(const CreatureLoadJob* jobs, size_t count, CreatureLoadPriority priority)
{
    g_loader.Queue(jobs, count, priority);
}
void CreatureSpriteLoader_PublishModGeneration(uint32_t generation) { g_loader.PublishModGeneration(generation); }
bool CreatureSpriteLoader_TakeDone(CreatureLoadResult& out) { return g_loader.TakeDone(out); }
void CreatureSpriteLoader_Shutdown() { g_loader.Shutdown(); }
