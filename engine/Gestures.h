// SPDX-License-Identifier: AGPL-3.0-only
// Which key does what: five octaves, one repeat rate each, and the same twelve cuts in every octave.
#pragma once

#include <array>
#include <optional>

namespace confound
{

enum class Shape { none, lowPass, highPass, gate, fade };

inline constexpr int kRates = 5;
inline constexpr int kColumns = 12;
inline constexpr int kPositions = 8; // the first columns: every half beat of a 4/4 bar
inline constexpr int kKeys = kRates * kColumns;

// Repeat length of each row, in quarter notes: 1/4, 1/8, 1/16, 1/32, 1/64
inline constexpr std::array<double, kRates> kRateBeats { 1.0, 0.5, 0.25, 0.125, 0.0625 };

struct Gesture
{
    int row = 0, column = 0;
    double beat = 0.0; // where the slice is taken, in quarter notes from the bar line
    Shape shape = Shape::none;
};

constexpr std::optional<Gesture> gestureFor (int note, int root) noexcept
{
    const int key = note - root;
    if (key < 0 || key >= kKeys)
        return std::nullopt;
    Gesture g { key / kColumns, key % kColumns, 0.0, Shape::none };
    if (g.column < kPositions)
        g.beat = 0.5 * g.column;
    else
        g.shape = static_cast<Shape> (g.column - kPositions + 1);
    return g;
}

} // namespace confound
