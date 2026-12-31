// SPDX-License-Identifier: AGPL-3.0-only
// One bar, twice: what comes in, with the slice that is taken, and what goes out, blue where it is cut.
#pragma once

#include "Model.h"
#include "Text.h"

namespace confound::ui
{

class Graph final : public juce::Component
{
public:
    explicit Graph (Model& m) : model_ (m)
    {
        setOpaque (true);
        setInterceptsMouseClicks (false, false);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& scope = model_.engine.scope;
        constexpr float left = 24.0f, right = 976.0f, width = right - left;
        constexpr float inBase = 100.0f, inTop = 36.0f, outBase = 184.0f, outTop = 120.0f;
        const float phase = scope.phase.load(), beats = scope.beats.load();
        const int note = scope.note.load();
        const auto gesture = gestureFor (note, model_.settings().rootNote());
        g.fillAll (theme::kGraph);

        g.setFont (font (12.0f));
        for (int half = 0; half <= static_cast<int> (beats * 2.0f); ++half)
        {
            const float x = left + width * 0.5f * static_cast<float> (half) / beats;
            if (x > right + 0.5f)
                break;
            g.setColour (theme::kGridLine);
            g.fillRect (x, inTop, 1.0f, outBase - inTop);
            if (0.5f * static_cast<float> (half) >= beats)
                break;
            g.setColour (theme::kSecondary);
            g.drawText (half % 2 == 0 ? juce::String (half / 2 + 1) : juce::String (half / 2 + 1) + ".5",
                        juce::Rectangle<float> (x, 190.0f, 40.0f, 18.0f), juce::Justification::centredLeft);
        }

        const float sliceStart = scope.sliceStart.load(), sliceLength = scope.sliceLength.load();
        const auto inSlice = [&] (float t) { return gesture && (juce::isPositiveAndBelow (t - sliceStart, sliceLength) || t + 1.0f - sliceStart < sliceLength); };
        if (gesture)
        {
            g.setColour (theme::kEffect.withAlpha (0.16f));
            const float x = left + width * sliceStart, w = juce::jmax (3.0f, width * sliceLength);
            g.fillRect (x, inTop, juce::jmin (w, right - x), inBase - inTop);
            if (x + w > right)
                g.fillRect (left, inTop, x + w - right, inBase - inTop);
        }
        const auto height = [] (float peak, float room) { return juce::jlimit (0.0f, 1.0f, std::sqrt (juce::jmax (0.0f, peak))) * room; };
        for (int i = 0; i < Scope::kBins; ++i)
        {
            const auto k = static_cast<std::size_t> (i);
            const float t = (static_cast<float> (i) + 0.5f) / Scope::kBins, x = left + 1.0f + 4.0f * static_cast<float> (i);
            const float age = t <= phase ? 1.0f : 0.38f; // ahead of the playhead: the bar before
            const float in = height (scope.in[k].load(), inBase - inTop), out = height (scope.out[k].load(), outBase - outTop);
            g.setColour ((inSlice (t) ? theme::kEffect : theme::kText).withAlpha (inSlice (t) ? 1.0f : 0.75f * age));
            g.fillRect (x, inBase - in, 2.0f, in);
            g.setColour (theme::kText.interpolatedWith (theme::kEffect, scope.wet[k].load()).withAlpha (age));
            g.fillRect (x, outBase - out, 2.0f, out);
        }
        g.setColour (theme::kBaseline);
        g.fillRect (left, inBase, width, 1.0f);
        g.fillRect (left, outBase, width, 1.0f);
        g.setColour (theme::kText);
        g.fillRect (left + width * phase - 1.0f, inTop, 2.0f, outBase - inTop + 1.0f);

        g.setFont (font (13.0f));
        g.drawText ("Input", 24, 10, 100, 18, juce::Justification::centredLeft);
        g.drawText ("Output", 24, 102, 100, 17, juce::Justification::centredLeft);
        g.setColour (gesture ? theme::kEffect : theme::kSecondary);
        g.drawText (gesture ? noteName (note) + "   " + gestureText (*gesture) : juce::String ("Hold a key or a pad"), 476, 10, 500, 18, juce::Justification::centredRight);
    }

private:
    Model& model_;
};

} // namespace confound::ui
