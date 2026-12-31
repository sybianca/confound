// SPDX-License-Identifier: AGPL-3.0-only
// One gesture being heard: a slice repeated without drift, then shaped.
// The first pass is read from the history while it is copied, so a slice may still be happening.
#pragma once

#include "Gestures.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace confound
{

// Circular memory of the input, addressed by the absolute index of a sample.
class History
{
public:
    void prepare (int samples)
    {
        size_ = samples;
        for (auto& c : data_)
            c.assign (static_cast<std::size_t> (samples), 0.0f);
        written_ = 0;
    }
    void push (float left, float right) noexcept
    {
        const auto i = static_cast<std::size_t> (written_ % size_);
        data_[0][i] = left;
        data_[1][i] = right;
        ++written_;
    }
    float read (std::size_t channel, std::int64_t index) const noexcept
    {
        return data_[channel][static_cast<std::size_t> (index % size_)];
    }
    std::int64_t written() const noexcept { return written_; }
    int size() const noexcept { return size_; }

private:
    std::array<std::vector<float>, 2> data_;
    std::int64_t written_ = 0;
    int size_ = 1;
};

struct ShapeSettings
{
    float depth, resonance, gate, fadeDb; // 0..1, linear gain at the cutoff, 0..1, dB
};

class Voice
{
public:
    static constexpr double kLowestHz = 15.0, kHighestHz = 20000.0;

    void prepare (double sampleRate, int maxSlice)
    {
        sampleRate_ = sampleRate;
        for (auto& c : slice_)
            c.assign (static_cast<std::size_t> (maxSlice), 0.0f);
        level_ = target_ = 0.0f;
    }

    // `source` is the absolute index of the first sample; `elapsed` samples of the gesture are already past.
    void start (const History& history, std::int64_t source, int elapsed, double length, double sweep, Shape shape, int fadeSamples) noexcept
    {
        const auto capacity = static_cast<double> (slice_[0].size());
        smooth_ = fadeSamples;
        length_ = std::clamp (length, 8.0, capacity - smooth_ - 4.0);
        smooth_ = std::max (1, std::min (smooth_, static_cast<int> (length_ / 4.0)));
        sweep_ = std::max (1.0, sweep);
        source_ = source;
        shape_ = shape;
        now_ = elapsed;
        const auto boundary = [this] (std::int64_t r) { return std::llround (length_ * static_cast<double> (r)); };
        repeat_ = static_cast<std::int64_t> (static_cast<double> (elapsed) / length_);
        while (boundary (repeat_ + 1) <= now_)
            ++repeat_;
        while (repeat_ > 0 && boundary (repeat_) > now_)
            --repeat_;
        repeatStart_ = boundary (repeat_);
        nextStart_ = boundary (repeat_ + 1);
        previousLength_ = repeat_ > 0 ? static_cast<int> (repeatStart_ - boundary (repeat_ - 1)) : 0;
        filled_ = 0;
        while (filled_ < elapsed && filled_ < needed())
            record (history);
        level_ = 0.0f;
        for (auto& s : state_)
            s = {};
        fadeGain_ = 1.0f;
        fadeStep_ = 0.0f;
        fresh_ = true;
        rampTo (1.0f, smooth_);
    }
    void release (int fadeSamples) noexcept { rampTo (0.0f, fadeSamples); }

    bool active() const noexcept { return level_ > 0.0f || target_ > 0.0f; }
    float level() const noexcept { return level_; }

    // Adds one sample to `out` and returns how much this voice hides the direct sound.
    float next (const History& history, const ShapeSettings& s, std::array<float, 2>& out) noexcept
    {
        if (now_ >= nextStart_)
        {
            ++repeat_;
            previousLength_ = static_cast<int> (nextStart_ - repeatStart_);
            repeatStart_ = nextStart_;
            nextStart_ = std::llround (length_ * static_cast<double> (repeat_ + 1));
        }
        if (filled_ < needed())
            record (history);
        if (fresh_ || now_ % kControlSamples == 0)
            control (s);

        const int i = static_cast<int> (now_ - repeatStart_);
        const bool gated = shape_ == Shape::gate && s.gate < 0.999f;
        float gain = 1.0f, tail = 0.0f;
        if (gated)
        {
            const float left = static_cast<float> (length_) * s.gate - static_cast<float> (i);
            const auto edge = static_cast<float> (smooth_);
            gain = std::clamp (left / edge, 0.0f, 1.0f);
            if (repeat_ > 0)
                gain = std::min (gain, std::min (1.0f, static_cast<float> (i + 1) / edge));
        }
        else if (repeat_ > 0 && i < smooth_)
        {
            gain = static_cast<float> (i + 1) / static_cast<float> (smooth_ + 1);
            tail = 1.0f - gain; // what follows the slice carries on under the new repeat: no hole, no click
        }

        level_ = level_ < target_ ? std::min (target_, level_ + step_) : std::max (target_, level_ - step_);
        for (std::size_t c = 0; c < 2; ++c)
        {
            float x = slice_[c][static_cast<std::size_t> (i)] * gain;
            if (tail > 0.0f)
                x += slice_[c][static_cast<std::size_t> (previousLength_ + i)] * tail;
            out[c] += filter (x, state_[c]) * fadeGain_ * level_;
        }
        fadeGain_ += fadeStep_;
        ++now_;
        return level_;
    }

private:
    static constexpr int kControlSamples = 16;
    struct FilterState { double low = 0.0, band = 0.0; };

    int needed() const noexcept { return static_cast<int> (length_) + smooth_ + 2; }
    void rampTo (float target, int samples) noexcept
    {
        target_ = target;
        step_ = 1.0f / static_cast<float> (std::max (1, samples));
    }
    void record (const History& history) noexcept
    {
        const auto i = static_cast<std::size_t> (filled_);
        slice_[0][i] = history.read (0, source_ + filled_);
        slice_[1][i] = history.read (1, source_ + filled_);
        ++filled_;
    }
    void control (const ShapeSettings& s) noexcept
    {
        const double t = std::min (1.0, static_cast<double> (now_) / sweep_);
        const double ratio = std::pow (kHighestHz / kLowestHz, t * static_cast<double> (s.depth));
        if (shape_ == Shape::fade)
        {
            const double ahead = std::min (1.0, static_cast<double> (now_ + kControlSamples) / sweep_);
            const auto gainAt = [&s] (double x) { return static_cast<float> (std::pow (10.0, x * static_cast<double> (s.fadeDb) / 20.0)); };
            if (fresh_)
                fadeGain_ = gainAt (t);
            const auto left = static_cast<float> (kControlSamples - now_ % kControlSamples);
            fadeStep_ = (gainAt (ahead) - fadeGain_) / left;
        }
        else if (shape_ == Shape::lowPass || shape_ == Shape::highPass)
        {
            const double hz = shape_ == Shape::lowPass ? kHighestHz / ratio : kLowestHz * ratio;
            g_ = std::tan (3.14159265358979323846 * std::min (hz / sampleRate_, 0.45));
            k_ = 1.0 / static_cast<double> (s.resonance);
        }
        fresh_ = false;
    }
    // Trapezoidal state variable filter, 12 dB per octave
    float filter (float x, FilterState& f) const noexcept
    {
        if (shape_ != Shape::lowPass && shape_ != Shape::highPass)
            return x;
        const double a = 1.0 / (1.0 + g_ * (g_ + k_));
        const double high = (static_cast<double> (x) - (g_ + k_) * f.band - f.low) * a;
        const double band = g_ * high + f.band;
        const double low = g_ * band + f.low;
        f.band = g_ * high + band;
        f.low = g_ * band + low;
        return static_cast<float> (shape_ == Shape::lowPass ? low : high);
    }

    std::array<std::vector<float>, 2> slice_;
    std::array<FilterState, 2> state_;
    double sampleRate_ = 48000.0, length_ = 1.0, sweep_ = 1.0, g_ = 0.0, k_ = 1.0;
    std::int64_t source_ = 0, now_ = 0, repeat_ = 0, repeatStart_ = 0, nextStart_ = 0;
    int filled_ = 0, smooth_ = 1, previousLength_ = 0;
    float level_ = 0.0f, target_ = 0.0f, step_ = 1.0f, fadeGain_ = 1.0f, fadeStep_ = 0.0f;
    Shape shape_ = Shape::none;
    bool fresh_ = true;
};

} // namespace confound
