#include <doctest.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "kfx/audio/BusLimiter.h"

using kfx::audio::BusLimiter;

namespace {
float peak_of(const std::vector<float> & samples) {
    float peak = 0.0f;
    for (const float s : samples) {
        peak = std::max(peak, std::fabs(s));
    }
    return peak;
}
}

TEST_CASE("audio below the ceiling is only delayed") {
    BusLimiter limiter;
    limiter.init(0.9f, 48000);
    const size_t latency = limiter.latency_frames();
    std::vector<float> samples(2000 * 2);
    for (size_t i = 0; i < samples.size(); ++i) {
        samples[i] = 0.8f * std::sin(float(i) * 0.05f);
    }
    const std::vector<float> input = samples;
    limiter.process(samples.data(), 2000);
    for (size_t i = latency * 2; i < samples.size(); ++i) {
        REQUIRE(samples[i] == doctest::Approx(input[i - latency * 2]));
    }
}

TEST_CASE("a loud burst stays under the ceiling and the gain recovers") {
    BusLimiter limiter;
    limiter.init(0.9f, 48000);
    std::vector<float> burst(4000 * 2, 0.1f);
    for (size_t frame = 1000; frame < 1100; ++frame) {
        burst[frame * 2] = 6.0f;
    }
    limiter.process(burst.data(), 4000);
    CHECK(peak_of(burst) <= 0.9f);
    CHECK(burst[(1000 + limiter.latency_frames()) * 2] == doctest::Approx(0.9f));
    // Both channels share one gain.
    CHECK(burst[(1000 + limiter.latency_frames()) * 2 + 1] == doctest::Approx(0.1f * 0.15f));

    std::vector<float> quiet(48000 * 3 * 2, 0.5f);
    limiter.process(quiet.data(), 48000 * 3);
    CHECK(quiet.back() == doctest::Approx(0.5f));
}
