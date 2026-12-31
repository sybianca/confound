// SPDX-License-Identifier: AGPL-3.0-only
// The sixty keys: a row per repeat rate, a column per cut. Held with the mouse, they play like notes.
#pragma once

#include "Model.h"
#include "Text.h"

namespace confound::ui
{

class Pads final : public juce::Component
{
public:
    static constexpr int kPadHeight = 40, kGap = 6, kFirst = 56, kShapes = 640; // from the left edge

    Pads (Model& m, Help& h) : model_ (m), help_ (h) { setTitle ("Keys"); }
    ~Pads() override { model_.pad = -1; }

    void refresh()
    {
        const int note = model_.engine.scope.note.load(), waiting = model_.engine.scope.waiting.load(), root = model_.settings().rootNote();
        if (note == note_ && waiting == waiting_ && root == root_)
            return;
        note_ = note;
        waiting_ = waiting;
        root_ = root;
        repaint();
    }
    static juce::Rectangle<int> bounds (int row, int column)
    {
        const bool shape = column >= kPositions;
        const int width = shape ? 74 : 65, x = shape ? kShapes + (column - kPositions) * (width + 5) : kFirst + column * (width + 6);
        return { x, row * (kPadHeight + kGap), width, kPadHeight };
    }
    void paint (juce::Graphics& g) override
    {
        for (int row = 0; row < kRates; ++row)
        {
            g.setColour (theme::kText);
            g.setFont (font (15.0f, true));
            g.drawText (kRateNames[static_cast<std::size_t> (row)], 0, row * (kPadHeight + kGap), 50, kPadHeight, juce::Justification::centredLeft);
            for (int column = 0; column < kColumns; ++column)
            {
                const int key = row * kColumns + column;
                const bool on = root_ + key == note_, hot = key == hover_;
                const auto r = bounds (row, column);
                const auto box = r.toFloat().reduced (0.5f);
                g.setColour (on ? theme::kEffect : hot ? theme::kFaceHot : theme::kFace);
                g.fillRoundedRectangle (box, 4.0f);
                if (! on)
                {
                    g.setColour (root_ + key == waiting_ ? theme::kEffect : hot ? theme::kOutline : theme::kTrack);
                    g.drawRoundedRectangle (box, 4.0f, 1.0f);
                }
                g.setColour (on ? theme::kDark : theme::kText);
                g.setFont (font (13.0f, true));
                g.drawText (kColumnNames[static_cast<std::size_t> (column)], r.reduced (6, 3).removeFromTop (18), juce::Justification::centredLeft);
                g.setColour (on ? theme::kDark : theme::kSecondary);
                g.setFont (font (12.0f));
                g.drawText (noteName (root_ + key), r.reduced (6, 3).removeFromBottom (16), juce::Justification::centredLeft);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { hover (keyAt (e)); }
    void mouseExit (const juce::MouseEvent&) override { hover (-1); }
    void mouseDown (const juce::MouseEvent& e) override { play (keyAt (e)); }
    void mouseDrag (const juce::MouseEvent& e) override { play (keyAt (e)); } // slide from pad to pad
    void mouseUp (const juce::MouseEvent&) override { play (-1); }

private:
    static int keyAt (const juce::MouseEvent& e)
    {
        for (int key = 0; key < kKeys; ++key)
            if (bounds (key / kColumns, key % kColumns).contains (e.getPosition()))
                return key;
        return -1;
    }
    void play (int key)
    {
        model_.pad = key < 0 ? -1 : model_.settings().rootNote() + key;
        hover (key);
    }
    void hover (int key)
    {
        if (key == hover_)
            return;
        hover_ = key;
        repaint();
        const auto g = key < 0 ? std::nullopt : gestureFor (key, 0);
        if (! g)
            return help_.show ({}, {});
        const char* text = "Repeats the slice taken at this place of the bar, as it was last played.";
        if (g->shape == Shape::lowPass) text = "Repeats beat 1 while a low-pass closes.";
        if (g->shape == Shape::highPass) text = "Repeats beat 1 while a high-pass rises.";
        if (g->shape == Shape::gate) text = "Repeats beat 1 and shortens every repeat.";
        if (g->shape == Shape::fade) text = "Repeats beat 1 while the level falls.";
        help_.show (gestureText (*g), text);
    }

    Model& model_;
    Help& help_;
    int note_ = -1, waiting_ = -1, root_ = 48, hover_ = -1;
};

} // namespace confound::ui
