/** @file shelf_packer_tests.cpp
 *     Where the shelf packer puts rectangles, and when it refuses one. */
#include "pre_inc.h"
#include "doctest.h"
#include "kfx/renderer/opengl/atlas/ShelfPacker.h"
#include "post_inc.h"

TEST_CASE("rectangles go left to right, then below the tallest one on the shelf")
{
    ShelfPacker packer(32, 64, 1);
    int32_t x = 0, y = 0;
    REQUIRE(packer.Alloc(15, 10, &x, &y));
    CHECK(x == 0);
    CHECK(y == 0);
    REQUIRE(packer.Alloc(15, 20, &x, &y));
    CHECK(x == 16);
    CHECK(y == 0);
    REQUIRE(packer.Alloc(15, 5, &x, &y));
    CHECK(x == 0);
    CHECK(y == 21);
}

TEST_CASE("a rectangle that doesn't fit leaves the packer as it was")
{
    ShelfPacker packer(32, 32, 1);
    int32_t x = 0, y = 0;
    REQUIRE(packer.Alloc(10, 10, &x, &y));
    CHECK_FALSE(packer.Alloc(32, 1, &x, &y));   // too wide once the margin is added
    CHECK_FALSE(packer.Alloc(30, 30, &x, &y));  // would need a shelf that runs off the bottom
    REQUIRE(packer.Alloc(10, 10, &x, &y));
    CHECK(x == 11);
    CHECK(y == 0);
}

TEST_CASE("a full packer takes more after it is resized or reset")
{
    ShelfPacker packer(16, 16, 0);
    int32_t x = 0, y = 0;
    REQUIRE(packer.Alloc(16, 16, &x, &y));
    CHECK_FALSE(packer.Alloc(16, 16, &x, &y));
    packer.Resize(16, 32);
    REQUIRE(packer.Alloc(16, 16, &x, &y));
    CHECK(y == 16);
    packer.Reset();
    REQUIRE(packer.Alloc(16, 16, &x, &y));
    CHECK(y == 0);
}
