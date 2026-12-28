/** @file gl_caps_tests.cpp
 *     The limits that decide whether OpenGL can run, and how far the atlases grow. */
#include "pre_inc.h"
#include "doctest.h"
#include "kfx/renderer/opengl/core/GLCaps.h"
#include "post_inc.h"

namespace {

GLCaps minimum_caps()
{
    GLCaps caps;
    caps.major = kGLMinMajor;
    caps.minor = kGLMinMinor;
    caps.max_texture_size = kGLMinTextureSize;
    caps.max_array_layers = kGLMinArrayLayers;
    return caps;
}

bool mentions(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

} // namespace

TEST_CASE("a driver at the minimum limits is accepted")
{
    GLCaps caps = minimum_caps();
    CHECK(GLCaps_CheckHard(caps).empty());
    caps.major = 4;
    caps.minor = 0;
    CHECK(GLCaps_CheckHard(caps).empty());
}

TEST_CASE("each limit below the minimum is named in the reason")
{
    GLCaps old_version = minimum_caps();
    old_version.minor = 2;
    CHECK(mentions(GLCaps_CheckHard(old_version), "OpenGL 3.2"));

    GLCaps small_texture = minimum_caps();
    small_texture.max_texture_size = 1024;
    CHECK(mentions(GLCaps_CheckHard(small_texture), "1024 pixels"));

    GLCaps few_layers = minimum_caps();
    few_layers.max_array_layers = 16;
    CHECK(mentions(GLCaps_CheckHard(few_layers), "16 texture layers"));
}

TEST_CASE("an atlas doubles until it holds what is needed, and stops at the limit")
{
    CHECK(AtlasNextCapacity(0, 1, 64) == 1);
    CHECK(AtlasNextCapacity(1, 5, 64) == 8);
    CHECK(AtlasNextCapacity(4, 3, 64) == 4);
    CHECK(AtlasNextCapacity(16, 100, 64) == 64);
    CHECK(AtlasNextCapacity(48, 49, 64) == 64);
    CHECK(AtlasNextCapacity(128, 1, 64) == 64);
    CHECK(AtlasNextCapacity(1, INT32_MAX, INT32_MAX) == INT32_MAX);
}

TEST_CASE("the largest window side is the smallest of the driver's limits")
{
    GLCaps caps;
    caps.max_texture_size = 8192;
    caps.max_renderbuffer_size = 16384;
    caps.max_viewport_w = 32768;
    caps.max_viewport_h = 4096;
    CHECK(GLCaps_MaxScreenSide(caps) == 4096);
}

TEST_CASE("the low-limits option lowers limits and never raises one")
{
    GLCaps caps;
    caps.max_texture_size = 16384;
    caps.max_array_layers = 32;
    GLCaps_ApplyLow(caps);
    CHECK(caps.max_texture_size == 2048);
    CHECK(caps.max_array_layers == 32);
}

TEST_CASE("a forced-failure stage name is read in any case")
{
    GLFailStage stage = GLFailStage::None;
    REQUIRE(GLStartupOptions_ParseFailStage("Shader", &stage));
    CHECK(stage == GLFailStage::Shader);
    CHECK_FALSE(GLStartupOptions_ParseFailStage("shaders", &stage));
    CHECK_FALSE(GLStartupOptions_ParseFailStage(nullptr, &stage));
}
