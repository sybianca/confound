// SPDX-License-Identifier: AGPL-3.0-only
// What the window draws: one bar of peaks, in and out. Written by the audio thread, read at any time.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace confound
{

struct Scope
{
    static constexpr int kBins = 238;
    std::array<std::atomic<float>, kBins> in {}, out {}, wet {};
    std::atomic<float> phase { 0.0f };       // place in the bar, 0..1
    std::atomic<float> beats { 4.0f };       // quarter notes in a bar
    std::atomic<float> sliceStart { 0.0f };  // place of the slice in the bar, 0..1
    std::atomic<float> sliceLength { 0.0f }; // same unit
    std::atomic<int> note { -1 };            // the gesture heard, or -1
    std::atomic<int> waiting { -1 };         // the key that starts at the next grid line, or -1
    std::atomic<float> peak { 0.0f };        // loudest output sample since the last read
    static_assert (std::atomic<float>::is_always_lock_free);
};

} // namespace confound
