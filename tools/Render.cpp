// SPDX-License-Identifier: AGPL-3.0-only
// Writes the demonstration before and after: confound-render <folder>
#include "Demo.h"

#include <cstdio>
#include <memory>
#include <string>

static bool write (const std::string& path, const std::vector<float>& x)
{
    std::FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return false;
    const auto u32 = [f] (std::uint32_t v) { for (int i = 0; i < 4; ++i) std::fputc (static_cast<int> (v >> (8 * i) & 255u), f); };
    const auto u16 = [f] (unsigned v) { std::fputc (static_cast<int> (v & 255u), f); std::fputc (static_cast<int> (v >> 8 & 255u), f); };
    const auto bytes = static_cast<std::uint32_t> (x.size() * 2);
    std::fputs ("RIFF", f); u32 (36 + bytes); std::fputs ("WAVEfmt ", f); u32 (16); u16 (1); u16 (1);
    u32 (48000); u32 (96000); u16 (2); u16 (16); std::fputs ("data", f); u32 (bytes);
    for (float v : x) u16 (static_cast<unsigned> (static_cast<int> (std::lround (std::clamp (v, -1.0f, 1.0f) * 32767.0f))) & 0xffffu);
    return std::fclose (f) == 0;
}

int main (int argc, char** argv)
{
    const std::string folder = argc > 1 ? argv[1] : ".";
    auto x = confound::demo::beat (9);
    bool ok = write (folder + "/demo-dry.wav", x);
    auto engine = std::make_unique<confound::Engine>();
    engine->prepare (confound::demo::kRate);
    confound::demo::play (*engine, x, {});
    ok = write (folder + "/demo-confound.wav", x) && ok;
    float peak = 0;
    for (float v : x) peak = std::max (peak, std::abs (v));
    std::printf ("%s, peak %.2f\n", ok ? "written" : "cannot write", static_cast<double> (peak));
    return ok ? 0 : 1;
}
