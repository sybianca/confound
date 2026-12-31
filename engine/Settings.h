// SPDX-License-Identifier: AGPL-3.0-only
// The one table of settings: identifiers, ranges and defaults. The plug-in and its window read it.
#pragma once

#include <array>
#include <cstddef>

namespace confound
{

enum class Param { feel, grid, root, length, depth, resonance, gate, fade, smooth, mix, output, bypass, count };
inline constexpr std::size_t kParams = static_cast<std::size_t> (Param::count);

struct Spec
{
    const char* id;
    const char* name;
    const char* unit;
    float min, max, initial;
    int decimals;
    std::array<const char*, 6> choices {}; // names of a stepped setting, else empty

    constexpr bool stepped() const noexcept { return choices[0] != nullptr; }
};

inline constexpr std::array<Spec, kParams> kSpecs { {
    { "feel", "Feel", "", 0, 2, 0, 0, { "Straight", "Triplet", "Dotted" } },
    { "grid", "Quantize", "", 0, 4, 2, 0, { "Off", "1/32", "1/16", "1/8", "1/4" } },
    { "root", "First key", "", 0, 5, 4, 0, { "C-2", "C-1", "C0", "C1", "C2", "C3" } },
    { "length", "Length", "", 0, 4, 2, 0, { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars" } },
    { "depth", "Depth", "%", 0, 100, 100, 0 },
    { "resonance", "Resonance", "dB", 0, 18, 3.8f, 1 },
    { "gate", "Gate", "%", 5, 100, 51, 0 },
    { "fade", "Fade to", "dB", -60, 0, -20, 0 },
    { "smooth", "Smooth", "ms", 0.1f, 10, 2, 1 },
    { "mix", "Mix", "%", 0, 100, 100, 0 },
    { "output", "Output", "dB", -24, 12, 0, 1 },
    { "bypass", "Bypass", "", 0, 1, 0, 0, { "Off", "On" } },
} };

inline constexpr const Spec& spec (Param p) noexcept { return kSpecs[static_cast<std::size_t> (p)]; }

struct Settings
{
    std::array<float, kParams> values = [] {
        std::array<float, kParams> v {};
        for (std::size_t i = 0; i < kParams; ++i)
            v[i] = kSpecs[i].initial;
        return v;
    }();

    float& operator[] (Param p) noexcept { return values[static_cast<std::size_t> (p)]; }
    float operator[] (Param p) const noexcept { return values[static_cast<std::size_t> (p)]; }
    int step (Param p) const noexcept { return static_cast<int> ((*this)[p] + 0.5f); }
    int rootNote() const noexcept { return 12 * step (Param::root); }
};

} // namespace confound
