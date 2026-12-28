/** @file creature_sprite_store_tests.cpp
 *     Retired creature frames are freed only once the renderer is past the last frame that drew them. */
#include "pre_inc.h"
#include "doctest.h"
#include "kfx/sprites/CreatureSpriteStore.h"
#include "engine_render.h"   // KEEPERSPRITE_ADD_OFFSET
#include "post_inc.h"

namespace {

/** Has no original frames; the tests only use mod frames. */
class FakeFrameSource : public ICreatureFrameSource {
public:
    bool Read(uint32_t, uint8_t, FrameBytes&) override { return false; }
};

constexpr uint32_t frame_size = 64;   // what the stand-in mod source reads
constexpr uint32_t drawn_frame = KEEPERSPRITE_ADD_OFFSET + 0;
// A slot of its own: a slot remembers the last frame that drew it, even across mod sets.
constexpr uint32_t undrawn_frame = KEEPERSPRITE_ADD_OFFSET + 1;

/** Starts a mod set with a single-frame animation in each of the two slots; nothing is read yet. */
void new_mod_set(CreatureSpriteStore& store)
{
    const uint8_t table[4] = {};
    store.BeginModSet(table, sizeof(table));
    for (uint32_t slot = 0; slot < 2; slot++) {
        store.ModMetaSlot(slot)->FramesCount = 1;
        store.RegisterModFrame(slot, ModFrameLocation{});
    }
    store.SealModSet();
}

struct StoreFixture {
    CreatureSpriteStore store;
    StoreFixture() { REQUIRE(store.Init(std::make_unique<FakeFrameSource>(), std::vector<KeeperSprite>(1))); }
    ~StoreFixture() { store.Shutdown(); }
};

} // namespace

TEST_CASE_FIXTURE(StoreFixture, "a retired frame stays until the frame that drew it is complete")
{
    new_mod_set(store);
    CreatureFrameView view = {};
    REQUIRE(store.Acquire(drawn_frame, 10, &view));
    CHECK(view.size == frame_size);
    CHECK(store.Misses() == 1);   // never queued, so it was read on the spot

    new_mod_set(store);
    CHECK(store.ResidentBytes() == 0);
    CHECK(store.RetiredBytes() == frame_size);

    store.Pump(10);
    CHECK(store.RetiredBytes() == frame_size);
    // Reads the retired bytes; a sanitizer build fails here if they were freed early.
    CHECK(view.data[0] == 0x5A);
    CHECK(view.data[frame_size - 1] == 0x5A);

    store.Pump(11);
    CHECK(store.RetiredBytes() == 0);
}

TEST_CASE_FIXTURE(StoreFixture, "a frame loaded but never drawn is freed by the first completed frame")
{
    new_mod_set(store);
    store.RequestAnimation(undrawn_frame, CLP_Needed);
    store.Pump(0);
    CHECK(store.ResidentBytes() == frame_size);
    CHECK(store.Misses() == 0);

    new_mod_set(store);
    CHECK(store.RetiredBytes() == frame_size);
    store.Pump(1);
    CHECK(store.RetiredBytes() == 0);
}
