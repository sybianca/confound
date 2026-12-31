// SPDX-License-Identifier: AGPL-3.0-only
// Colours, fonts and words. Palette and sizes from Confine, ui/Theme.h.
#pragma once

#include "ConfoundFontData.h"
#include "Settings.h"
#include "Gestures.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace confound::ui
{
namespace theme
{
inline const juce::Colour kBackground { 0xff2a2d2f }, kGraph { 0xff191b1d }, kHelp { 0xff222527 };
inline const juce::Colour kText { 0xffecedea }, kSecondary { 0xffa9afb2 }, kMuted { 0xffb4b9bb }, kHelpText { 0xffc3c7c8 };
inline const juce::Colour kEffect { 0xff93cbea }, kDark { 0xff222527 };
inline const juce::Colour kFace { 0xff3a3f42 }, kFaceHot { 0xff4a5054 }, kTrack { 0xff50565a }, kOutline { 0xff6a7276 };
inline const juce::Colour kGridLine { 0xff2e3235 }, kBaseline { 0xff5a6165 };
} // namespace theme

inline juce::Font font (float px, bool bold = false)
{
    static const auto regular = juce::Typeface::createSystemTypefaceFor (fontdata::IBMPlexSansRegular_ttf, fontdata::IBMPlexSansRegular_ttfSize);
    static const auto semi = juce::Typeface::createSystemTypefaceFor (fontdata::IBMPlexSansSemiBold_ttf, fontdata::IBMPlexSansSemiBold_ttfSize);
    return juce::Font (juce::FontOptions (bold ? semi : regular).withPointHeight (px));
}

inline juce::String valueText (Param p, float v)
{
    const auto& s = spec (p);
    if (s.stepped())
        return s.choices[static_cast<std::size_t> (juce::roundToInt (v))];
    const float rounded = std::abs (v) < 0.05f ? 0.0f : v;
    const auto number = s.decimals > 0 ? juce::String (rounded, s.decimals) : juce::String (juce::roundToInt (rounded));
    return number.replace ("-", juce::String::fromUTF8 ("\xe2\x88\x92")) + " " + s.unit;
}

inline const char* helpText (Param p)
{
    switch (p)
    {
        case Param::feel: return "Length of every repeat: straight, triplet or dotted.";
        case Param::grid: return "Cuts start and stop on the nearest grid line: early keys wait, late ones catch up. Off follows your notes.";
        case Param::root: return "First key of the five octaves. C2 is MIDI note 48.";
        case Param::length: return "Time the low-pass, high-pass and fade take to reach their end.";
        case Param::depth: return "How far the filters travel. 100 % closes them completely.";
        case Param::resonance: return "Peak at the cutoff of the low-pass and high-pass.";
        case Param::gate: return "Part of each repeat that is heard on the gate key.";
        case Param::fade: return "Level at the end of the fade key.";
        case Param::smooth: return "Crossfade between repeats and at both ends of a cut. Lower is harder.";
        case Param::mix: return "Balance between the direct sound and the cut, while a key is held.";
        case Param::output: return "Level of the plug-in.";
        case Param::bypass: case Param::count: break;
    }
    return "";
}

inline constexpr std::array<const char*, kRates> kRateNames { "1/4", "1/8", "1/16", "1/32", "1/64" };
inline constexpr std::array<const char*, kColumns> kColumnNames { "1", "1.5", "2", "2.5", "3", "3.5", "4", "4.5", "Low-pass", "High-pass", "Gate", "Fade" };

inline juce::String noteName (int note) { return juce::MidiMessage::getMidiNoteName (note, true, true, 3); }

inline juce::String gestureText (const Gesture& g)
{
    const juce::String rate = kRateNames[static_cast<std::size_t> (g.row)], column = kColumnNames[static_cast<std::size_t> (g.column)];
    return rate + (g.shape == Shape::none ? " from beat " + column : " " + column.toLowerCase());
}

struct Help // whoever is under the mouse says what it does
{
    std::function<void (juce::String name, juce::String text)> show;
};
} // namespace confound::ui
