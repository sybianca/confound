// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"

namespace confound
{
namespace
{
double wrap (double x, double period) noexcept
{
    const double r = std::fmod (x, period);
    return r < 0.0 ? r + period : r;
}
// Going back to the start of a loop of whole bars: every place of the bar still follows the one before
bool returnsToLoopStart (const Transport& t, double expectedBeat, double tolerance) noexcept
{
    const double length = t.loopEnd - t.loopStart, bars = length / t.beatsPerBar;
    if (! t.looping || ! (length > tolerance) || std::abs (bars - std::round (bars)) * t.beatsPerBar > tolerance)
        return false;
    return expectedBeat >= t.loopEnd - tolerance && t.beat >= t.loopStart - tolerance
        && std::abs (expectedBeat - length - t.beat) <= tolerance;
}
float fromDb (float db) noexcept { return std::pow (10.0f, db / 20.0f); }
double gridBeats (const Settings& s) noexcept
{
    static constexpr std::array<double, 5> steps { 0.0, 0.125, 0.25, 0.5, 1.0 };
    return steps[static_cast<std::size_t> (s.step (Param::grid))];
}
} // namespace

void Engine::prepare (double sampleRate)
{
    sampleRate_ = sampleRate;
    history_.prepare (static_cast<int> (kMaxBarSeconds * sampleRate));
    const double longest = 60.0 / kMinBpm * 1.5; // a dotted quarter
    for (auto& v : voices_)
        v.prepare (sampleRate, static_cast<int> ((longest + 0.05) * sampleRate));
    heldCount_ = 0;
    current_ = waiting_ = -1;
    wait_ = Wait::none;
    historyStart_ = 0;
    inBar_ = songBeat_ = 0.0;
    playing_ = settled_ = false;
    bin_ = -1;
    for (int i = 0; i < Scope::kBins; ++i)
        for (auto* lane : { &scope.in, &scope.out, &scope.wet })
            (*lane)[static_cast<std::size_t> (i)].store (0.0f, std::memory_order_relaxed);
    scope.note.store (-1, std::memory_order_relaxed);
}

int Engine::fadeSamples (const Settings& s) const noexcept
{
    return std::max (1, static_cast<int> (s[Param::smooth] * 0.001f * static_cast<float> (sampleRate_)));
}

void Engine::releaseVoices (const Settings& s) noexcept
{
    for (auto& v : voices_)
        if (v.active())
            v.release (fadeSamples (s));
}

void Engine::releaseAll (const Settings& s) noexcept
{
    heldCount_ = 0;
    current_ = waiting_ = -1;
    wait_ = Wait::none;
    releaseVoices (s);
}

void Engine::start (int note, int late, const Settings& s) noexcept
{
    const auto gesture = gestureFor (note, s.rootNote());
    if (! gesture)
        return;
    static constexpr std::array<double, 3> feel { 1.0, 2.0 / 3.0, 1.5 };
    const double slice = kRateBeats[static_cast<std::size_t> (gesture->row)] * feel[static_cast<std::size_t> (s.step (Param::feel))];
    const std::array<double, 5> sweeps { 1.0, 2.0, beatsPerBar_, 2.0 * beatsPerBar_, 4.0 * beatsPerBar_ };

    // The last time this place of the bar went by, counted from the moment the key stands for
    double ago = wrap (inBar_ - late / samplesPerBeat_ - gesture->beat, beatsPerBar_);
    if (ago > beatsPerBar_ - kEarlyBeats)
        ago = 0.0;
    const auto now = history_.written();
    startLine_ = now - late;
    auto source = now - late - std::llround (ago * samplesPerBeat_);
    if (source < historyStart_ || now - source > history_.size() - 8)
    {
        source = now; // never heard yet: repeat what comes instead of a silence
        late = 0;
        ago = 0.0;
    }

    releaseVoices (s);
    auto* voice = &voices_[0];
    for (auto& v : voices_)
        if (! v.active() || (voice->active() && v.level() < voice->level()))
            voice = &v;
    voice->start (history_, source, late, slice * samplesPerBeat_, sweeps[static_cast<std::size_t> (s.step (Param::length))] * samplesPerBeat_,
                  gesture->shape, fadeSamples (s));
    current_ = note;
    waiting_ = -1;
    wait_ = Wait::none;
    scope.sliceStart.store (static_cast<float> (wrap (inBar_ - late / samplesPerBeat_ - ago, beatsPerBar_) / beatsPerBar_), std::memory_order_relaxed);
    scope.sliceLength.store (static_cast<float> (slice / beatsPerBar_), std::memory_order_relaxed);
}

Engine::Line Engine::nearest (double step) const noexcept
{
    const double past = step > 0.0 ? wrap (inBar_, step) : 0.0;
    if (past <= step * kLateGrid)
        return { static_cast<int> (std::lround (past * samplesPerBeat_)), 0 };
    return { 0, std::llround ((step - past) * samplesPerBeat_) };
}

void Engine::press (int note, const Settings& s) noexcept
{
    const auto line = nearest (gridBeats (s));
    if (line.wait == 0)
        return start (note, line.late, s);
    waiting_ = note; // what is heard goes on until then
    wait_ = Wait::start;
    due_ = history_.written() + line.wait;
}

// The end goes to the grid as well, one step after the start at least: a short tap is heard, and keys played in a row leave no hole
void Engine::letGo (const Settings& s) noexcept
{
    const double step = gridBeats (s);
    if (step <= 0.0)
        return finish (0, s);
    const auto now = history_.written();
    const auto line = nearest (step);
    const auto stepSamples = std::llround (step * samplesPerBeat_);
    auto end = now - line.late + line.wait;
    if (end < startLine_ + stepSamples / 2)
        end = startLine_ + stepSamples;
    if (end <= now)
        return finish (static_cast<int> (now - end), s);
    wait_ = Wait::release;
    due_ = end;
}

void Engine::finish (int late, const Settings& s) noexcept
{
    while (heldCount_ > 0 && ! gestureFor (held_[static_cast<std::size_t> (heldCount_ - 1)], s.rootNote()))
        --heldCount_;
    if (heldCount_ == 0)
        return releaseAll (s);
    start (held_[static_cast<std::size_t> (heldCount_ - 1)], late, s); // the key held before takes over again
}

void Engine::key (const NoteEvent& e, const Settings& s) noexcept
{
    if (e.note < 0)
        return releaseAll (s);
    const auto end = held_.begin() + heldCount_;
    const auto found = std::find (held_.begin(), end, e.note);
    if (found != end)
    {
        std::copy (found + 1, end, found);
        --heldCount_;
    }
    if (e.down)
    {
        if (! gestureFor (e.note, s.rootNote()) || heldCount_ >= static_cast<int> (held_.size()))
            return;
        held_[static_cast<std::size_t> (heldCount_++)] = e.note;
        return press (e.note, s);
    }
    if (e.note == current_ && wait_ == Wait::none) // else another key is about to start, or this one has yet to
        letGo (s);
}

void Engine::publish (int bin) noexcept
{
    const auto i = static_cast<std::size_t> (bin);
    scope.in[i].store (binIn_, std::memory_order_relaxed);
    scope.out[i].store (binOut_, std::memory_order_relaxed);
    scope.wet[i].store (binWet_, std::memory_order_relaxed);
}

void Engine::process (float* const* audio, int channels, int samples, const Settings& s, const Transport& t, std::span<const NoteEvent> events) noexcept
{
    samplesPerBeat_ = sampleRate_ * 60.0 / std::clamp (t.known ? t.bpm : 120.0, kMinBpm, kMaxBpm);
    beatsPerBar_ = t.known ? std::clamp (t.beatsPerBar, 0.5, 16.0) : 4.0;
    const bool playing = t.known && t.playing;
    if (playing)
    {
        // Allow for rounding and the difference between the two block tempos during a ramp.
        const double tolerance = 2.0 * t.bpm / (60.0 * sampleRate_) + std::abs (t.bpm - previousBpm_) * blockMinutes_;
        if (! playing_ || (std::abs (t.beat - expectedBeat_) > tolerance && ! returnsToLoopStart (t, expectedBeat_, tolerance)))
            historyStart_ = history_.written(); // the bar before is another place of the song
        blockMinutes_ = samples / (60.0 * sampleRate_);
        expectedBeat_ = t.beat + t.bpm * blockMinutes_;
        previousBpm_ = t.bpm;
        songBeat_ = t.beat - t.barStart;
    }
    else if (playing_)
        releaseAll (s);
    playing_ = playing;
    inBar_ = wrap (songBeat_, beatsPerBar_);

    const float mix = s[Param::mix] * 0.01f, gain = fromDb (s[Param::output]), bypass = s[Param::bypass] > 0.5f ? 1.0f : 0.0f;
    const ShapeSettings shape { s[Param::depth] * 0.01f, fromDb (s[Param::resonance]), s[Param::gate] * 0.01f, s[Param::fade] };
    if (! settled_)
    {
        mix_ = mix;
        gain_ = gain;
        bypass_ = bypass;
        shape_ = shape;
        settled_ = true;
    }
    const float settle = 1.0f - std::exp (-1000.0f / (kSettleMs * static_cast<float> (sampleRate_)));
    const auto follow = [settle] (float& value, float target) {
        value = std::abs (target - value) < 1.0e-5f ? target : value + (target - value) * settle;
    };

    std::size_t nextEvent = 0;
    float peak = scope.peak.load (std::memory_order_relaxed);
    for (int i = 0; i < samples; ++i)
    {
        while (nextEvent < events.size() && events[nextEvent].offset <= i)
            key (events[nextEvent++], s);
        if (wait_ != Wait::none && history_.written() >= due_)
        {
            if (wait_ == Wait::release)
            {
                wait_ = Wait::none;
                finish (0, s);
            }
            else
            {
                const int note = waiting_;
                const auto heldEnd = held_.begin() + heldCount_;
                if (gestureFor (note, s.rootNote()))
                {
                    start (note, 0, s);
                    if (std::find (held_.begin(), heldEnd, note) == heldEnd)
                        letGo (s); // already up: it lasts one step
                }
                else
                {
                    waiting_ = -1;
                    wait_ = Wait::none;
                    if (std::find (held_.begin(), heldEnd, current_) == heldEnd)
                        finish (0, s);
                }
            }
        }

        follow (mix_, mix);
        follow (gain_, gain);
        follow (bypass_, bypass);
        follow (shape_.depth, shape.depth);
        follow (shape_.resonance, shape.resonance);
        follow (shape_.gate, shape.gate);
        follow (shape_.fadeDb, shape.fadeDb);

        const std::array<float, 2> dry { audio[0][i], audio[channels > 1 ? 1 : 0][i] };
        history_.push (dry[0], dry[1]);
        std::array<float, 2> wet {};
        float cover = 0.0f;
        for (auto& v : voices_)
            if (v.active())
                cover += v.next (history_, shape_, wet);
        cover = std::min (cover, 1.0f);

        std::array<float, 2> out = dry;
        for (std::size_t c = 0; c < 2; ++c)
        {
            const float mixed = (dry[c] + (wet[c] - dry[c] * cover) * mix_) * gain_;
            out[c] = mixed + (dry[c] - mixed) * bypass_;
        }
        for (int c = 0; c < std::min (channels, 2); ++c)
            audio[c][i] = out[static_cast<std::size_t> (c)];

        const int bin = std::min (Scope::kBins - 1, static_cast<int> (inBar_ / beatsPerBar_ * Scope::kBins));
        if (bin != bin_)
        {
            if (bin_ >= 0)
                publish (bin_);
            bin_ = bin;
            binIn_ = binOut_ = binWet_ = 0.0f;
        }
        const float outPeak = std::max (std::abs (out[0]), std::abs (out[1]));
        binIn_ = std::max (binIn_, std::max (std::abs (dry[0]), std::abs (dry[1])));
        binOut_ = std::max (binOut_, outPeak);
        binWet_ = std::max (binWet_, cover * mix_ * (1.0f - bypass_));
        peak = std::max (peak, outPeak);

        songBeat_ += 1.0 / samplesPerBeat_;
        inBar_ += 1.0 / samplesPerBeat_;
        if (inBar_ >= beatsPerBar_)
            inBar_ -= beatsPerBar_;
    }
    if (bin_ >= 0)
        publish (bin_);
    scope.phase.store (static_cast<float> (inBar_ / beatsPerBar_), std::memory_order_relaxed);
    scope.beats.store (static_cast<float> (beatsPerBar_), std::memory_order_relaxed);
    scope.note.store (current_, std::memory_order_relaxed);
    scope.waiting.store (waiting_, std::memory_order_relaxed);
    scope.peak.store (peak, std::memory_order_relaxed);
}

} // namespace confound
