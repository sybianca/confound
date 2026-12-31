// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include "NoteEventBuffer.h"

#include <cstdio>
#include <memory>
#include <random>
#include <vector>

using namespace confound;

extern bool gCounting; // tests/Allocations.cpp
extern int gAllocations;

static int gFailures = 0, gChecks = 0;
#define CHECK(x) do { ++gChecks; if (! (x)) { ++gFailures; std::printf ("FAILED line %d: %s\n", __LINE__, #x); } } while (false)

namespace
{
constexpr double kRate = 48000.0;
constexpr int kBeat = 24000; // 120 BPM
constexpr int kBar = 4 * kBeat;
constexpr int kSmooth = 96;  // 2 ms

Settings asPlayed()
{
    Settings s;
    s[Param::grid] = 0;
    return s;
}

struct Event { int at, note; bool down; };

std::vector<float> noise (int n)
{
    std::mt19937 random (7);
    std::uniform_real_distribution<float> d (-0.5f, 0.5f);
    std::vector<float> x (static_cast<std::size_t> (n));
    for (auto& v : x) v = d (random);
    return x;
}

std::vector<float> run (const std::vector<float>& in, const std::vector<Event>& events, Settings s = asPlayed(), int block = 256,
                        double rate = kRate, double bpm = 120.0, double beats = 4.0, double from = 0.0)
{
    auto engine = std::make_unique<Engine>();
    engine->prepare (rate);
    auto left = in, right = in;
    std::vector<NoteEvent> now;
    now.reserve (64);
    for (int at = 0; at < static_cast<int> (in.size()); at += block)
    {
        const int n = std::min (block, static_cast<int> (in.size()) - at);
        now.clear();
        for (const auto& e : events)
            if (e.at >= at && e.at < at + n) now.push_back ({ e.at - at, e.note, e.down });
        Transport t { true, true, bpm, from + at * bpm / (60.0 * rate), 0.0, beats };
        t.barStart = std::floor (t.beat / beats) * beats;
        float* channels[] { left.data() + at, right.data() + at };
        gCounting = true;
        engine->process (channels, 2, n, s, t, now);
        gCounting = false;
    }
    CHECK (left == right);
    return left;
}

bool same (const std::vector<float>& a, int i, const std::vector<float>& b, int j, int n)
{
    for (int k = 0; k < n; ++k)
        if (std::abs (a[static_cast<std::size_t> (i + k)] - b[static_cast<std::size_t> (j + k)]) > 1.0e-6f) return false;
    return true;
}
double rms (const std::vector<float>& x, int from, int n)
{
    double sum = 0;
    for (int i = from; i < from + n; ++i) sum += static_cast<double> (x[static_cast<std::size_t> (i)]) * static_cast<double> (x[static_cast<std::size_t> (i)]);
    return std::sqrt (sum / n);
}
} // namespace

int main()
{
    const auto in = noise (4 * kBar);

    { // the map
        int count = 0;
        for (int n = 0; n < 128; ++n) count += gestureFor (n, 48).has_value();
        CHECK (count == 60);
        CHECK (gestureFor (48, 48)->row == 0 && gestureFor (48, 48)->beat == 0.0);
        CHECK (gestureFor (79, 48)->row == 2 && gestureFor (79, 48)->beat == 3.5);
        CHECK (gestureFor (92, 48)->row == 3 && gestureFor (92, 48)->shape == Shape::lowPass);
        CHECK (gestureFor (107, 48)->row == 4 && gestureFor (107, 48)->shape == Shape::fade);
    }
    CHECK (run (in, {}) == in); // no key, no change at all
    CHECK (run (in, { { 5000, 20, true } }) == in); // a key outside the map

    { // a 1/16 roll on the downbeat repeats what is being played
        const auto out = run (in, { { kBar, 72, true }, { 2 * kBar, 72, false } });
        const int len = kBeat / 4;
        CHECK (same (out, 0, in, 0, kBar + len));
        for (int r = 1; r < 16; ++r)
            CHECK (same (out, kBar + r * len + kSmooth, in, kBar + kSmooth, len - kSmooth));
        CHECK (same (out, 2 * kBar + kSmooth, in, 2 * kBar + kSmooth, kBar));
    }
    // jumps: every place of the bar, asked on beat 4 of the second bar, is its last passage
    for (int column = 0; column < kPositions; ++column)
    {
        const int at = kBar + 3 * kBeat, half = kBeat / 2;
        const int source = column <= 6 ? kBar + column * half : column * half;
        const auto out = run (in, { { at, 48 + column, true }, { 2 * kBar, 48 + column, false } });
        CHECK (same (out, at + kSmooth, in, source + kSmooth, kBeat - kSmooth));
    }
    { // one sample early on the bar line is still the downbeat to come; nothing recorded yet: repeat from now
        const auto early = run (in, { { kBar - 1, 60, true } });
        CHECK (same (early, kBar + kSmooth, in, kBar + kSmooth, 5000));
        const auto unheard = run (in, { { 0, 52, true } });
        CHECK (same (unheard, kBeat + kSmooth, in, kSmooth, kBeat - kSmooth));
    }
    { // the last key wins, and the key held before comes back
        const auto out = run (in, { { kBar, 60, true }, { kBar + kBeat, 84, true }, { kBar + 2 * kBeat, 84, false }, { kBar + 3 * kBeat, 60, false } });
        CHECK (same (out, kBar + kBeat + kBeat / 8 + kSmooth, in, kBar + kSmooth, kBeat / 8 - kSmooth));
        CHECK (same (out, kBar + 2 * kBeat + kBeat / 2 + kSmooth, in, kBar + kSmooth, kBeat / 2 - kSmooth));
        CHECK (same (out, kBar + 3 * kBeat + kSmooth, in, kBar + 3 * kBeat + kSmooth, kBeat));
    }
    { // changing First key can invalidate a previously held fallback
        Engine engine;
        engine.prepare (kRate);
        auto s = asPlayed();
        std::array<float, 2 * kSmooth> audio {};
        float* channels[] { audio.data() };
        const NoteEvent press[] { { 0, 60, true }, { 1, 48, true }, { 2, 61, true } };
        engine.process (channels, 1, 3, s, {}, press);
        s[Param::root] = 5;
        const NoteEvent release[] { { 0, 61, false } };
        engine.process (channels, 1, 1, s, {}, release);
        CHECK (engine.scope.note.load() == 60);
        const NoteEvent releaseRest[] { { 0, 60, false }, { 1, 48, false } };
        engine.process (channels, 1, static_cast<int> (audio.size()), s, {}, releaseRest);
        CHECK (engine.scope.note.load() == -1);
    }
    { // an invalidated quantized note must not keep an already released gesture playing
        Engine engine;
        engine.prepare (kRate);
        Settings s;
        std::vector<float> audio (kBeat);
        float* channels[] { audio.data() };
        const NoteEvent events[] { { 0, 60, true }, { 5000, 48, true }, { 5100, 60, false } };
        engine.process (channels, 1, 5200, s, {}, events);
        CHECK (engine.scope.waiting.load() == 48);
        s[Param::root] = 5;
        engine.process (channels, 1, 1000, s, {}, {});
        CHECK (engine.scope.waiting.load() == -1);
        CHECK (engine.scope.note.load() == -1);
    }
    { // PPQ jumps of a whole bar keep the same phase but invalidate the input history
        for (const double beat : { -3.0, 1.0, 5.0 })
        {
            Engine engine;
            engine.prepare (kRate);
            const auto s = asPlayed();
            std::vector<float> audio (kBeat, 0.25f);
            float* channels[] { audio.data() };
            Transport t { true, true, 120.0, 0.0, 0.0, 4.0 };
            engine.process (channels, 1, kBeat, s, t, {});
            t.beat = beat;
            t.barStart = beat - 1.0;
            std::fill (audio.begin(), audio.end(), 0.75f);
            const NoteEvent press[] { { 0, 48, true } };
            engine.process (channels, 1, 2 * kSmooth, s, t, press);
            CHECK (std::abs (audio[kSmooth] - (beat == 1.0 ? 0.25f : 0.75f)) < 1.0e-6f);
        }
    }
    { // a loop of whole bars is one long take: the last passage of a beat may be before the return
        // the key asks for beat 3 on the first beat after the jump
        const auto afterJump = [&] (double loopStart, double loopEnd, bool told, double landing, int block) {
            Engine engine;
            engine.prepare (kRate);
            auto audio = in;
            double beat = loopStart;
            const int jump = static_cast<int> (std::lround ((loopEnd - loopStart) * kBeat)), press = jump + 2 * block;
            for (int at = 0; at + block <= jump + 2 * kBeat; at += block)
            {
                Transport t { true, true, 120.0, beat, std::floor (beat / 4.0) * 4.0, 4.0, told, loopStart, loopEnd };
                const NoteEvent key { 0, 76, true }; // 1/16 from beat 3
                float* channels[] { audio.data() + at };
                engine.process (channels, 1, block, asPlayed(), t, { &key, at == (press + block - 1) / block * block ? 1u : 0u });
                beat += static_cast<double> (block) / kBeat;
                if (at < jump && at + block >= jump) // the host tells at the next block, wherever the return falls
                    beat = landing + static_cast<double> (at + block - jump) / kBeat;
            }
            const int from = (press + block - 1) / block * block, source = jump - 2 * kBeat;
            return same (audio, from + kSmooth, in, source + kSmooth, kBeat / 4 - kSmooth);
        };
        for (int block : { 64, 480, 1000 }) // 1000: the return falls inside a block
        {
            CHECK (afterJump (4.0, 8.0, true, 4.0, block));   // one bar
            CHECK (afterJump (4.0, 12.0, true, 4.0, block));  // two bars
            CHECK (! afterJump (4.0, 8.0, false, 4.0, block)); // the same jump, but nobody said it was a loop
            CHECK (! afterJump (4.0, 8.0, true, 0.0, block));  // moved elsewhere while looping
            CHECK (! afterJump (4.0, 8.0, true, 8.0 + 8.0, block));
        }
        CHECK (! afterJump (4.0, 7.0, true, 4.0, 480)); // three beats: places of the bar no longer follow each other
    }
    { // a full MIDI block still plays, but overflow releases every held key
        Engine engine;
        engine.prepare (kRate);
        const auto s = asPlayed();
        NoteEventBuffer events;
        events.add (0, 48, true);
        for (std::size_t i = 1; i < NoteEventBuffer::capacity; ++i)
            events.add (1, 0, true);
        std::array<float, 2 * kSmooth> audio {};
        float* channels[] { audio.data() };
        engine.process (channels, 1, 2, s, {}, events.events());
        CHECK (engine.scope.note.load() == 48);

        events.add (2, 48, false); // first event past capacity
        events.add (3, 60, true);  // the remainder of this block is dropped
        CHECK (events.events().back().offset == 2);
        engine.process (channels, 1, static_cast<int> (audio.size()), s, {}, events.events());
        CHECK (engine.scope.note.load() == -1);
        events.clear();
        events.add (0, 60, true);
        engine.process (channels, 1, 1, s, {}, events.events());
        CHECK (engine.scope.note.load() == 60);
    }
    { // quantized to 1/16, the default
        const Settings s;
        const int step = kBeat / 4;
        const auto cut = [&] (const std::vector<float>& out, int from, int to, int source, int len) { // repeats `source`, and only there
            bool ok = same (out, 0, in, 0, from);
            for (int at = from; at < to; at += len) ok = ok && same (out, at + kSmooth, in, source + kSmooth, len - kSmooth);
            return ok && same (out, to + kSmooth, in, to + kSmooth, kBeat);
        };
        const int a = kBar + kBeat;
        for (int shift : { -2600, -900, -1, 0 }) // early keys wait, whatever the moment they are let go
            for (int back : { -2600, -1, 0, 900, 3000 })
            {
                const auto out = run (in, { { a + shift, 72, true }, { a + kBeat + back, 72, false } }, s);
                CHECK (same (out, 0, in, 0, a));
                for (int r = 0; r < 4; ++r) CHECK (same (out, a + r * step + kSmooth, in, kBar + kSmooth, step - kSmooth));
                const int end = a + kBeat + std::max (0, back); // let go late: the direct sound comes back then
                CHECK (same (out, end + kSmooth, in, end + kSmooth, kBeat));
            }
        { // a late one plays at once, where it would have been: same sound as on time from there on, 1/64 included
            for (int note : { 72, 96, 82 })
            {
                const auto onTime = run (in, { { a, note, true }, { a + kBeat, note, false } }, s);
                for (int late : { 1, 900, 3000 })
                {
                    const auto out = run (in, { { a + late, note, true }, { a + kBeat + late, note, false } }, s);
                    CHECK (same (out, 0, in, 0, a + late));
                    CHECK (same (out, a + late + kSmooth, onTime, a + late + kSmooth, kBeat - late - kSmooth));
                }
            }
        }
        for (int down : { -2000, -300, 0 }) // a tap lasts one step
            CHECK (cut (run (in, { { a + down, 72, true }, { a + down + 200, 72, false } }, s), a, a + step, kBar, step));
        { // sloppy hands, a hole between the keys: the cut is seamless and in time
            const auto out = run (in, { { a - 700, 72, true }, { a + kBeat - 1500, 72, false }, { a + kBeat - 600, 84, true }, { a + 2 * kBeat + 400, 84, false } }, s);
            const auto exact = run (in, { { a, 72, true }, { a + kBeat, 72, false }, { a + kBeat, 84, true }, { a + 2 * kBeat, 84, false } }, asPlayed());
            CHECK (same (out, 0, exact, 0, a + 2 * kBeat));
            CHECK (same (out, a + 2 * kBeat + 400 + kSmooth, in, a + 2 * kBeat + 400 + kSmooth, kBeat));
        }
        { // a tap over a held key: one step, then the held key again
            const auto out = run (in, { { a, 60, true }, { a + kBeat - 500, 84, true }, { a + kBeat - 100, 84, false } }, s);
            const auto exact = run (in, { { a, 60, true }, { a + kBeat, 84, true }, { a + kBeat + step, 84, false } }, asPlayed());
            CHECK (same (out, 0, exact, 0, 3 * kBar));
        }
        for (int block : { 1, 997 })
        {
            const std::vector<Event> events { { 30011, 63, true }, { 70001, 92, true }, { 70100, 92, false }, { 123456, 82, true }, { 170000, 63, false }, { 180000, 95, true }, { 190011, 82, false }, { 200001, 95, false } };
            CHECK (same (run (in, events, s, 256), 0, run (in, events, s, block), 0, static_cast<int> (in.size())));
        }
    }
    { // shapes
        const auto gate = run (in, { { kBar, 70, true } }); // 1/8, 51 %
        const int len = kBeat / 2;
        CHECK (rms (gate, kBar + len, len * 45 / 100) > 0.2);
        CHECK (rms (gate, kBar + len + len * 52 / 100, len * 47 / 100) == 0.0);
        const auto fade = run (in, { { kBar, 71, true } });
        const double ratio = 20.0 * std::log10 (rms (fade, 2 * kBar + kBeat, kBeat) / rms (in, kBar, len));
        CHECK (std::abs (ratio + 20.0) < 0.3);
        auto sine = in; // 1 kHz: a whole number of periods in every repeat
        for (std::size_t i = 0; i < sine.size(); ++i) sine[i] = 0.5f * static_cast<float> (std::sin (2.0 * 3.14159265358979 * 1000.0 * static_cast<double> (i) / kRate));
        const auto low = run (sine, { { kBar, 68, true } }), high = run (sine, { { kBar, 69, true } });
        const auto level = [&] (const std::vector<float>& x, int at) { return 20.0 * std::log10 (rms (x, at, len) / rms (sine, 0, len)); };
        CHECK (std::abs (level (low, kBar)) < 0.3 && std::abs (level (high, kBar)) < 0.3); // open at first
        CHECK (level (low, 2 * kBar + len) < -65.0);   // 15 Hz, 12 dB per octave: -73 dB
        CHECK (level (high, 2 * kBar + len) < -50.0);  // 20 kHz: at least -52 dB
    }
    { // the size of the blocks changes nothing
        const std::vector<Event> events { { 30011, 63, true }, { 70001, 92, true }, { 99999, 92, false }, { 120000, 82, true }, { 170000, 63, false }, { 180000, 95, true } };
        const auto a = run (in, events, asPlayed(), 64), b = run (in, events, asPlayed(), 997), c = run (in, events, asPlayed(), 1);
        CHECK (same (a, 0, b, 0, static_cast<int> (in.size())));
        CHECK (same (a, 0, c, 0, static_cast<int> (in.size())));
    }
    { // triplets that do not fall on samples never drift
        auto s = asPlayed();
        s[Param::feel] = 1;
        const double bpm = 133.7, len = kRate * 60.0 / bpm * 0.0625 * 2.0 / 3.0;
        const auto out = run (in, { { 0, 96, true } }, s, 256, kRate, bpm);
        for (int r : { 1, 50, 400 })
            CHECK (same (out, static_cast<int> (std::llround (r * len)) + kSmooth, in, kSmooth, 400 - kSmooth));
    }
    // every key, common rates, extreme tempi and settings, several metres: finite and bounded
    for (double rate : { 44100.0, 96000.0, 192000.0 })
        for (double bpm : { 20.0, 174.0, 999.0 })
            for (int row = 0; row < kRates; ++row)
            {
                auto s = asPlayed();
                s[Param::feel] = 2;
                s[Param::resonance] = 18;
                s[Param::smooth] = 10;
                std::vector<Event> events;
                for (int k = 0; k < kColumns; ++k) events.push_back ({ 9000 + k * 7001, 48 + row * 12 + k, true });
                const auto out = run (noise (120000), events, s, 480, rate, bpm, bpm > 200 ? 3.5 : 3.0, -2.0);
                float peak = 0;
                bool finite = true;
                for (float x : out) { finite = finite && std::isfinite (x); peak = std::max (peak, std::abs (x)); }
                CHECK (finite);
                CHECK (peak < 8.0f);
            }
    { // Mix at zero and bypass are the direct sound
        auto s = asPlayed();
        s[Param::mix] = 0;
        CHECK (same (run (in, { { 100, 60, true } }, s), 0, in, 0, kBar));
        auto b = asPlayed();
        b[Param::bypass] = 1;
        CHECK (same (run (in, { { 100, 60, true } }, b), 0, in, 0, kBar));
    }
    CHECK (gAllocations == 0);
    std::printf ("%d checks, %d failed\n", gChecks, gFailures);
    return gFailures != 0;
}
