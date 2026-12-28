#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kfx::audio {

// Stereo-linked look-ahead peak limiter: the gain is already down when a peak leaves the delay line,
// and audio below the ceiling passes through unchanged. process() never allocates.
class BusLimiter {
public:
    void init(float ceiling, uint32_t sample_rate);
    void process(float * interleaved, size_t frames);
    size_t latency_frames() const { return lookahead_; }

private:
    struct Required {
        uint64_t frame;
        float gain;
    };

    float ceiling_ = 1.0f;
    double release_ = 0.0;
    double held_ = 1.0;
    double history_sum_ = 0.0;
    size_t lookahead_ = 0;
    size_t position_ = 0;
    uint64_t frame_ = 0;
    std::vector<float> delay_; // interleaved stereo
    std::vector<double> history_; // held gains, averaged to ramp the attack
    std::vector<Required> window_; // ring holding the sliding minimum of required gain
    size_t window_head_ = 0;
    size_t window_count_ = 0;
};

} // namespace kfx::audio
