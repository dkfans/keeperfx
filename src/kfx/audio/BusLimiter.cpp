#include "BusLimiter.h"
#include <algorithm>
#include <cmath>

namespace kfx::audio {

namespace {
constexpr double kLookaheadSeconds = 0.002;
constexpr double kReleaseSeconds = 0.25;
}

void BusLimiter::init(float ceiling, uint32_t sample_rate) {
    ceiling_ = ceiling;
    lookahead_ = std::max<size_t>(1, static_cast<size_t>(sample_rate * kLookaheadSeconds));
    release_ = 1.0 - std::exp(-1.0 / (sample_rate * kReleaseSeconds));
    held_ = 1.0;
    history_sum_ = static_cast<double>(lookahead_);
    position_ = 0;
    frame_ = 0;
    delay_.assign(lookahead_ * 2, 0.0f);
    history_.assign(lookahead_, 1.0);
    window_.assign(lookahead_ + 1, Required{0, 1.0f});
    window_head_ = 0;
    window_count_ = 0;
}

void BusLimiter::process(float * interleaved, size_t frames) {
    if (lookahead_ == 0) {
        return;
    }
    const size_t window_size = window_.size();
    for (size_t i = 0; i < frames; ++i, ++frame_) {
        const float left = interleaved[i * 2];
        const float right = interleaved[i * 2 + 1];
        const float peak = std::max(std::fabs(left), std::fabs(right));
        const float required = (peak > ceiling_) ? ceiling_ / peak : 1.0f;

        while (window_count_ > 0 && window_[window_head_].frame + lookahead_ < frame_) {
            window_head_ = (window_head_ + 1) % window_size;
            --window_count_;
        }
        while (window_count_ > 0 && window_[(window_head_ + window_count_ - 1) % window_size].gain >= required) {
            --window_count_;
        }
        window_[(window_head_ + window_count_) % window_size] = Required{frame_, required};
        ++window_count_;

        double recovered = held_ + (1.0 - held_) * release_;
        if (recovered > 0.99999) {
            recovered = 1.0;
        }
        held_ = std::min<double>(window_[window_head_].gain, recovered);
        history_sum_ += held_ - history_[position_];
        history_[position_] = held_;
        const float gain = static_cast<float>(history_sum_ / lookahead_);

        float * delayed = &delay_[position_ * 2];
        interleaved[i * 2] = std::clamp(delayed[0] * gain, -ceiling_, ceiling_);
        interleaved[i * 2 + 1] = std::clamp(delayed[1] * gain, -ceiling_, ceiling_);
        delayed[0] = left;
        delayed[1] = right;
        position_ = (position_ + 1) % lookahead_;
    }
}

} // namespace kfx::audio
