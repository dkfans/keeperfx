/** @file sprite_cache_layers_tests.cpp
 *     Which layer a creature frame goes to, when the cache grows and what it evicts. */
#include "pre_inc.h"
#include "doctest.h"
#include "kfx/renderer/opengl/atlas/SpriteCacheLayers.h"
#include "post_inc.h"

namespace {

constexpr int32_t dim = 32;

/** A frame that fills a whole layer, so every placement needs a layer of its own. */
SpriteCacheLayers::PlaceResult place_full(SpriteCacheLayers& cache, uint64_t key, uint64_t frame, SpriteCacheLayers::Entry* out)
{
    return cache.Place(key, dim, dim, frame, out);
}

SpriteCacheLayers make_cache(int32_t capacity, int32_t ceiling)
{
    SpriteCacheLayers cache(dim, 0);
    cache.SetCapacity(capacity);
    cache.SetCeiling(ceiling);
    return cache;
}

bool holds(const SpriteCacheLayers& cache, uint64_t key)
{
    SpriteCacheLayers::Entry e = {};
    return cache.Find(key, &e);
}

} // namespace

TEST_CASE("a frame larger than a layer is refused")
{
    SpriteCacheLayers cache(dim, 1);
    cache.SetCapacity(1);
    cache.SetCeiling(1);
    SpriteCacheLayers::Entry e = {};
    CHECK(cache.Place(1, dim, 8, 1, &e) == SpriteCacheLayers::TooBig);   // no room for the margin
    CHECK(cache.Place(1, 8, dim, 1, &e) == SpriteCacheLayers::TooBig);
    CHECK(cache.UsedLayers() == 0);
}

TEST_CASE("only the first frame in a layer asks for it to be zeroed")
{
    SpriteCacheLayers cache = make_cache(1, 1);
    SpriteCacheLayers::Entry first = {}, second = {}, found = {};
    REQUIRE(cache.Place(1, 8, 8, 1, &first) == SpriteCacheLayers::Placed);
    REQUIRE(cache.Place(2, 8, 8, 1, &second) == SpriteCacheLayers::Placed);
    CHECK(first.fresh_layer);
    CHECK_FALSE(second.fresh_layer);
    CHECK(second.layer == first.layer);
    REQUIRE(cache.Find(1, &found));
    CHECK_FALSE(found.fresh_layer);
    CHECK_FALSE(found.darkens);
    cache.SetDarkens(1, true);
    REQUIRE(cache.Find(1, &found));
    CHECK(found.darkens);
    CHECK_FALSE(holds(cache, 3));
}

TEST_CASE("a full cache grows before it evicts, up to its ceiling")
{
    SpriteCacheLayers cache = make_cache(0, 2);
    SpriteCacheLayers::Entry e = {};
    CHECK(place_full(cache, 1, 10, &e) == SpriteCacheLayers::NeedsGrow);
    cache.SetCapacity(1);
    CHECK(place_full(cache, 1, 10, &e) == SpriteCacheLayers::Placed);
    CHECK(place_full(cache, 2, 11, &e) == SpriteCacheLayers::NeedsGrow);
    cache.SetCapacity(2);
    CHECK(place_full(cache, 2, 11, &e) == SpriteCacheLayers::Placed);
    CHECK(cache.UsedLayers() == 2);
    CHECK(cache.Evictions() == 0);
}

TEST_CASE("at the ceiling the layer used longest ago is emptied")
{
    SpriteCacheLayers cache = make_cache(2, 2);
    SpriteCacheLayers::Entry first = {}, second = {}, third = {};
    REQUIRE(place_full(cache, 1, 10, &first) == SpriteCacheLayers::Placed);
    REQUIRE(place_full(cache, 2, 11, &second) == SpriteCacheLayers::Placed);
    cache.MarkUsed(first.layer, 12);
    REQUIRE(place_full(cache, 3, 13, &third) == SpriteCacheLayers::PlacedAfterEvict);
    CHECK(third.layer == second.layer);
    CHECK(third.fresh_layer);
    CHECK(holds(cache, 1));
    CHECK_FALSE(holds(cache, 2));
    CHECK(cache.Evictions() == 1);
}

TEST_CASE("a layer drawn this frame is never emptied")
{
    SpriteCacheLayers cache = make_cache(1, 1);
    SpriteCacheLayers::Entry e = {};
    REQUIRE(place_full(cache, 1, 5, &e) == SpriteCacheLayers::Placed);
    CHECK(place_full(cache, 2, 5, &e) == SpriteCacheLayers::NoRoom);
    CHECK(holds(cache, 1));
    CHECK(cache.Evictions() == 0);
}

TEST_CASE("a layer left over from the previous level is reused before the cache grows")
{
    SpriteCacheLayers cache = make_cache(1, 4);
    SpriteCacheLayers::Entry e = {};
    REQUIRE(place_full(cache, 1, 10, &e) == SpriteCacheLayers::Placed);
    cache.SetLevelStart(20);
    CHECK(place_full(cache, 2, 20, &e) == SpriteCacheLayers::PlacedAfterEvict);
    CHECK(cache.Capacity() == 1);
    // Used in the level's first frame, so it belongs to this level and stays.
    CHECK(place_full(cache, 3, 21, &e) == SpriteCacheLayers::NeedsGrow);
    CHECK(holds(cache, 2));
}

TEST_CASE("clearing empties the cache and zeroes layers again")
{
    SpriteCacheLayers cache = make_cache(2, 2);
    SpriteCacheLayers::Entry e = {};
    REQUIRE(place_full(cache, 1, 1, &e) == SpriteCacheLayers::Placed);
    REQUIRE(place_full(cache, 2, 1, &e) == SpriteCacheLayers::Placed);
    cache.Clear();
    CHECK_FALSE(holds(cache, 1));
    CHECK(cache.UsedLayers() == 0);
    CHECK(cache.PeakLayers() == 2);
    REQUIRE(place_full(cache, 3, 2, &e) == SpriteCacheLayers::Placed);
    CHECK(e.fresh_layer);
}
