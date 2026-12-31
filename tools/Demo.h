// SPDX-License-Identifier: AGPL-3.0-only
// A synthetic beat and the notes that cut it, for the listening file and the picture of the window.
#pragma once

#include "Engine.h"

#include <random>
#include <vector>

namespace confound::demo
{
inline constexpr double kRate = 48000.0, kBpm = 126.0;

struct Note { double beat, length; int note; };

// Eight bars: two dry, then jumps, rolls that tighten, and the four shapes
inline std::vector<Note> notes()
{
    return {
        { 8, 0.5, 64 }, { 8.5, 0.5, 60 }, { 10, 0.5, 62 }, { 11, 0.5, 72 }, { 11.5, 0.5, 84 },
        { 12, 1, 54 }, { 14, 1, 66 }, { 15, 0.5, 78 }, { 15.5, 0.25, 90 }, { 15.75, 0.25, 102 },
        { 16, 4, 82 }, { 20, 4, 68 }, { 24, 4, 81 }, { 28, 2, 60 }, { 30, 1, 72 }, { 31, 0.5, 84 }, { 31.5, 0.5, 96 },
    };
}

inline std::vector<float> beat (int bars)
{
    const double perBeat = kRate * 60.0 / kBpm;
    std::vector<float> x (static_cast<std::size_t> (bars * 4 * perBeat));
    std::mt19937 random (3);
    std::uniform_real_distribution<double> white (-1.0, 1.0);
    const auto add = [&] (double at, double seconds, auto&& f) {
        const auto start = static_cast<std::size_t> (at * perBeat);
        for (std::size_t i = 0; i < static_cast<std::size_t> (seconds * kRate) && start + i < x.size(); ++i)
            x[start + i] += static_cast<float> (f (static_cast<double> (i) / kRate));
    };
    constexpr double tau = 6.283185307179586;
    for (int b = 0; b < bars * 4; ++b)
    {
        add (b, 0.3, [] (double t) { return 0.7 * std::exp (-t * 14) * std::sin (tau * (48 * t + 5.0 * (1 - std::exp (-t * 35)))); });
        if (b % 2 == 1)
            add (b, 0.2, [&] (double t) { return std::exp (-t * 24) * (0.22 * white (random) + 0.2 * std::sin (tau * 190 * t)); });
        for (double h : { 0.0, 0.25, 0.5, 0.75 })
            add (b + h, 0.05, [&] (double t) { return (h == 0.5 ? 0.16 : 0.07) * std::exp (-t * 90) * white (random); });
        constexpr std::array<double, 8> line { 55, 55, 82.4, 110, 65.4, 65.4, 98, 130.8 };
        for (int e = 0; e < 2; ++e)
            add (b + 0.5 * e, 0.2, [&] (double t) {
                double s = 0;
                for (int k = 1; k < 9; ++k) s += std::sin (tau * line[static_cast<std::size_t> ((2 * b + e) % 8)] * 2 * k * t) / k * std::exp (-t * 3 * k);
                return 0.12 * s * std::min (1.0, (0.2 - t) * 50);
            });
    }
    for (auto& v : x)
        v *= 0.7f;
    return x;
}

// Runs `x` through the engine up to its end
inline void play (Engine& engine, std::vector<float>& x, const Settings& s, int block = 256)
{
    const double perBeat = kRate * 60.0 / kBpm;
    for (int at = 0; at < static_cast<int> (x.size()); at += block)
    {
        const int n = std::min (block, static_cast<int> (x.size()) - at);
        std::vector<NoteEvent> events;
        for (const auto& note : notes())
            for (bool down : { false, true })
            {
                const int when = static_cast<int> (std::lround ((note.beat + (down ? 0.0 : note.length)) * perBeat)) - at;
                if (when >= 0 && when < n) events.push_back ({ when, note.note, down });
            }
        std::stable_sort (events.begin(), events.end(), [] (auto& a, auto& b) { return a.offset < b.offset || (a.offset == b.offset && ! a.down && b.down); });
        const double beat = at / perBeat;
        float* channels[] { x.data() + at };
        engine.process (channels, 1, n, s, { true, true, kBpm, beat, std::floor (beat / 4.0) * 4.0, 4.0 }, events);
    }
}
} // namespace confound::demo
