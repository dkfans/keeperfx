#include "pre_inc.h"
#include "kfx/renderer/opengl/atlas/SpriteCacheLayers.h"
#include <cstdint>
#include <iterator>
#include "post_inc.h"

SpriteCacheLayers::SpriteCacheLayers(int32_t layer_dim, int32_t margin)
    : m_layer_dim(layer_dim), m_margin(margin) {}

void SpriteCacheLayers::SetCapacity(int32_t layers)
{
    while ((int32_t)m_layers.size() < layers)
    {
        Layer l;
        l.packer = ShelfPacker(m_layer_dim, m_layer_dim, m_margin);
        m_layers.push_back(l);
    }
}

void SpriteCacheLayers::SetCeiling(int32_t layers) { m_ceiling = layers; }

bool SpriteCacheLayers::Find(uint64_t key, Entry* out) const
{
    auto it = m_entries.find(key);
    if (it == m_entries.end())
        return false;
    *out = it->second;
    out->fresh_layer = false;
    return true;
}

bool SpriteCacheLayers::try_layer(int32_t layer, uint64_t key, int32_t w, int32_t h, uint64_t frame, Entry* out)
{
    Layer& l = m_layers[layer];
    int32_t x, y;
    if (!l.packer.Alloc(w, h, &x, &y))
        return false;
    Entry e{ layer, x, y, w, h, false, l.needs_zero };
    l.needs_zero = false;
    if (!l.in_use)
    {
        l.in_use = true;
        ++m_used_layers;
        if (m_used_layers > m_peak_layers)
            m_peak_layers = m_used_layers;
    }
    l.last_used = frame;
    m_entries[key] = e;
    *out = e;
    return true;
}

SpriteCacheLayers::PlaceResult SpriteCacheLayers::Place(uint64_t key, int32_t w, int32_t h, uint64_t frame, Entry* out)
{
    if (w + m_margin > m_layer_dim || h + m_margin > m_layer_dim)
        return TooBig;
    for (int32_t i = (int32_t)m_layers.size() - 1; i >= 0; --i)
        if (m_layers[i].in_use && try_layer(i, key, w, h, frame, out))
            return Placed;
    for (int32_t i = 0; i < (int32_t)m_layers.size(); ++i)
        if (!m_layers[i].in_use && try_layer(i, key, w, h, frame, out))
            return Placed;
    // A layer nothing has touched since the level started holds another level's frames
    // (mod frames get new keys each level), so reuse it before growing the texture.
    const int32_t stale = least_recent_layer(frame, m_level_start);
    if (stale >= 0)
        return evict_and_place(stale, key, w, h, frame, out);
    if ((int32_t)m_layers.size() < m_ceiling)
        return NeedsGrow;

    const int32_t victim = least_recent_layer(frame, UINT64_MAX);
    if (victim < 0)
        return NoRoom;
    return evict_and_place(victim, key, w, h, frame, out);
}

int32_t SpriteCacheLayers::least_recent_layer(uint64_t frame, uint64_t used_before) const
{
    int32_t victim = -1;
    for (int32_t i = 0; i < (int32_t)m_layers.size(); ++i)
    {
        const Layer& l = m_layers[i];
        if (!l.in_use || l.last_used == frame || l.last_used >= used_before)
            continue;
        if (victim < 0 || l.last_used < m_layers[victim].last_used)
            victim = i;
    }
    return victim;
}

SpriteCacheLayers::PlaceResult SpriteCacheLayers::evict_and_place(int32_t victim, uint64_t key, int32_t w, int32_t h, uint64_t frame, Entry* out)
{
    for (auto it = m_entries.begin(); it != m_entries.end(); )
        it = (it->second.layer == victim) ? m_entries.erase(it) : std::next(it);
    Layer& v = m_layers[victim];
    v.packer.Reset();
    v.needs_zero = true;
    v.in_use = false;
    --m_used_layers;
    ++m_evictions;
    return try_layer(victim, key, w, h, frame, out) ? PlacedAfterEvict : NoRoom;
}

void SpriteCacheLayers::SetDarkens(uint64_t key, bool darkens)
{
    auto it = m_entries.find(key);
    if (it != m_entries.end())
        it->second.darkens = darkens;
}

void SpriteCacheLayers::MarkUsed(int32_t layer, uint64_t frame)
{
    if (layer >= 0 && layer < (int32_t)m_layers.size())
        m_layers[layer].last_used = frame;
}

void SpriteCacheLayers::Clear()
{
    m_entries.clear();
    for (Layer& l : m_layers)
    {
        l.packer.Reset();
        l.in_use = false;
        l.needs_zero = true;
        l.last_used = 0;
    }
    m_used_layers = 0;
}
