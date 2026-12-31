// SPDX-License-Identifier: AGPL-3.0-only
// The settings as the window sees them: gestures, undo, the A and B slots, presets, and keys played with the mouse.
#pragma once

#include "Engine.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace confound
{

struct Preset
{
    const char* name;
    std::initializer_list<std::pair<Param, float>> changes; // from the defaults
};

inline const std::array<Preset, 6>& presets()
{
    static const std::array<Preset, 6> list { {
        { "Clean cuts", {} },
        { "Triplet rolls", { { Param::feel, 1 }, { Param::gate, 66 }, { Param::smooth, 1 } } },
        { "As played", { { Param::grid, 0 } } },
        { "Long riser", { { Param::length, 3 }, { Param::resonance, 9 }, { Param::fade, -36 } } },
        { "Tight gate", { { Param::gate, 22 }, { Param::smooth, 0.5f }, { Param::length, 1 } } },
        { "Half closed", { { Param::depth, 55 }, { Param::resonance, 6 }, { Param::fade, -9 } } },
    } };
    return list;
}

class Model
{
public:
    Engine engine;
    std::atomic<int> pad { -1 }; // the key held with the mouse

    Settings settings() const
    {
        Settings s;
        for (std::size_t i = 0; i < kParams; ++i)
            s.values[i] = controls_[i]->convertFrom0to1 (controls_[i]->getValue());
        return s;
    }
    float get (Param p) const { return settings()[p]; }
    juce::RangedAudioParameter& control (Param p) const { return *controls_[static_cast<std::size_t> (p)]; }

    void begin (Param p)
    {
        if (open_++ == 0)
            before_ = settings();
        control (p).beginChangeGesture();
    }
    void set (Param p, float value)
    {
        const float v = control (p).convertTo0to1 (juce::jlimit (spec (p).min, spec (p).max, value));
        if (! juce::exactlyEqual (v, control (p).getValue()))
            control (p).setValueNotifyingHost (v);
    }
    void end (Param p)
    {
        control (p).endChangeGesture();
        if (--open_ == 0 && ! same (before_, settings()))
            remember (before_);
    }

    bool canUndo() const { return ! undo_.empty(); }
    bool canRedo() const { return ! redo_.empty(); }
    void undo() { travel (undo_, redo_); }
    void redo() { travel (redo_, undo_); }

    int preset() const { return preset_; }
    bool edited() const { return ! same (settings(), presetSettings (preset_)); }
    void load (int index)
    {
        const auto old = settings();
        const auto next = presetSettings (index);
        if (! same (old, next))
            remember (old);
        apply (next);
        preset_ = index;
    }

    bool slotB() const { return slotB_; }
    void select (bool b)
    {
        if (b == slotB_)
            return;
        const juce::ScopedLock lock (lock_);
        const auto old = settings();
        apply (other_);
        other_ = old;
        std::swap (preset_, otherPreset_);
        slotB_ = b;
        undo_.clear();
        redo_.clear();
    }

    juce::ValueTree save() const
    {
        const juce::ScopedLock lock (lock_);
        juce::ValueTree tree ("Confound");
        tree.setProperty ("version", 1, nullptr);
        tree.setProperty ("slotB", slotB_, nullptr);
        tree.appendChild (slot (settings(), preset_), nullptr);
        tree.appendChild (slot (other_, otherPreset_), nullptr);
        return tree;
    }
    void restore (const juce::ValueTree& tree)
    {
        if (! tree.hasType ("Confound") || tree.getNumChildren() < 2)
            return;
        const juce::ScopedLock lock (lock_);
        const auto current = tree.getChild (0), other = tree.getChild (1);
        slotB_ = tree["slotB"];
        preset_ = index (current);
        otherPreset_ = index (other);
        other_ = read (other);
        apply (read (current));
        undo_.clear();
        redo_.clear();
    }

protected:
    std::array<juce::RangedAudioParameter*, kParams> controls_ {};

private:
    // The host keeps settings between 0 and 1: a round trip moves the last digits
    bool same (const Settings& a, const Settings& b) const
    {
        for (std::size_t i = 0; i < kParams; ++i)
            if (static_cast<Param> (i) != Param::bypass
                && std::abs (controls_[i]->convertTo0to1 (a.values[i]) - controls_[i]->convertTo0to1 (b.values[i])) > 1.0e-5f)
                return false;
        return true;
    }
    static Settings presetSettings (int index)
    {
        Settings s;
        for (const auto& [p, v] : presets()[static_cast<std::size_t> (index)].changes)
            s[p] = v;
        return s;
    }
    static int index (const juce::ValueTree& t) { return juce::jlimit (0, static_cast<int> (presets().size()) - 1, static_cast<int> (t["preset"])); }
    static juce::ValueTree slot (const Settings& s, int preset)
    {
        juce::ValueTree t ("Slot");
        t.setProperty ("preset", preset, nullptr);
        for (std::size_t i = 0; i < kParams; ++i)
            t.setProperty (kSpecs[i].id, s.values[i], nullptr);
        return t;
    }
    static Settings read (const juce::ValueTree& t)
    {
        Settings s;
        for (std::size_t i = 0; i < kParams; ++i)
        {
            const float v = t.getProperty (kSpecs[i].id, kSpecs[i].initial);
            s.values[i] = std::isfinite (v) ? juce::jlimit (kSpecs[i].min, kSpecs[i].max, v) : kSpecs[i].initial;
        }
        return s;
    }
    void apply (const Settings& s)
    {
        for (std::size_t i = 0; i < kParams; ++i)
            if (static_cast<Param> (i) != Param::bypass || ! juce::exactlyEqual (s.values[i], controls_[i]->getValue()))
                set (static_cast<Param> (i), s.values[i]);
    }
    void remember (const Settings& s)
    {
        if (undo_.size() == 64)
            undo_.erase (undo_.begin());
        undo_.push_back (s);
        redo_.clear();
    }
    void travel (std::vector<Settings>& from, std::vector<Settings>& to)
    {
        if (from.empty() || open_ > 0)
            return;
        to.push_back (settings());
        const auto s = from.back();
        from.pop_back();
        apply (s);
    }

    juce::CriticalSection lock_; // the slots, against a session saved from another thread
    Settings before_, other_;
    std::vector<Settings> undo_, redo_;
    int open_ = 0, preset_ = 0, otherPreset_ = 0;
    bool slotB_ = false;
};

} // namespace confound
