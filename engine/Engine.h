// SPDX-License-Identifier: AGPL-3.0-only
// Repeats and jumps driven by notes. No JUCE here; prepare() reserves everything.
#pragma once

#include "Scope.h"
#include "Settings.h"
#include "Voice.h"

#include <span>

namespace confound
{

struct Transport
{
    bool known = false, playing = false; // when not playing, the bar runs on its own
    double bpm = 120.0, beat = 0.0, barStart = 0.0, beatsPerBar = 4.0; // in quarter notes, at the first sample
    bool looping = false;
    double loopStart = 0.0, loopEnd = 0.0; // in quarter notes, when looping
};

struct NoteEvent
{
    int offset;   // sample of the block, in rising order
    int note;     // -1 releases every key
    bool down;
};

class Engine
{
public:
    void prepare (double sampleRate);
    // One or two channels, processed in place
    void process (float* const* audio, int channels, int samples, const Settings&, const Transport&, std::span<const NoteEvent>) noexcept;

    Scope scope;

private:
    static constexpr double kMinBpm = 30.0, kMaxBpm = 400.0;
    static constexpr double kMaxBarSeconds = 14.0;
    static constexpr double kEarlyBeats = 0.06; // a key this early still means the place that comes, not the bar before
    static constexpr double kLateGrid = 0.55;   // a key in this first part of a step belongs to the line behind it; past the middle, so that half steps never hesitate
    static constexpr float kSettleMs = 20.0f;

    void key (const NoteEvent&, const Settings&) noexcept;
    enum class Wait { none, start, release };
    struct Line { int late; std::int64_t wait; }; // samples since the line behind, or until the one ahead
    Line nearest (double step) const noexcept;
    void press (int note, const Settings&) noexcept;
    void letGo (const Settings&) noexcept;
    void finish (int late, const Settings&) noexcept;
    void start (int note, int late, const Settings&) noexcept;
    void releaseVoices (const Settings&) noexcept;
    void releaseAll (const Settings&) noexcept;
    int fadeSamples (const Settings&) const noexcept;
    void publish (int bin) noexcept;

    History history_;
    std::array<Voice, 3> voices_;
    std::array<int, 128> held_ {};
    int heldCount_ = 0, current_ = -1, waiting_ = -1; // `waiting_` is the key of Wait::start
    Wait wait_ = Wait::none;
    std::int64_t due_ = 0, historyStart_ = 0, startLine_ = 0; // `startLine_`: where the gesture heard began
    double sampleRate_ = 48000.0, samplesPerBeat_ = 24000.0, inBar_ = 0.0, songBeat_ = 0.0, beatsPerBar_ = 4.0;
    double expectedBeat_ = 0.0, previousBpm_ = 120.0, blockMinutes_ = 0.0;
    bool playing_ = false, settled_ = false;
    float mix_ = 1.0f, gain_ = 1.0f, bypass_ = 0.0f;
    ShapeSettings shape_ {};
    int bin_ = -1;
    float binIn_ = 0.0f, binOut_ = 0.0f, binWet_ = 0.0f;
};

} // namespace confound
