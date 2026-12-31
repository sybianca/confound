// SPDX-License-Identifier: AGPL-3.0-only
// The small knob of Confine: name and value beside the dial. Geometry from Confine, ui/Layout.h.
#pragma once

#include "Model.h"
#include "Text.h"

namespace confound::ui
{

class Knob final : public juce::Component
{
public:
    Knob (Model& m, Param p, Help& h) : model_ (m), param_ (p), help_ (h)
    {
        setTitle (spec (p).name);
        setWantsKeyboardFocus (true);
        setMouseClickGrabsKeyboardFocus (false); // the space bar stays with the host
        refresh();
    }
    void refresh()
    {
        const float v = model_.get (param_);
        if (juce::exactlyEqual (v, shown_))
            return;
        shown_ = v;
        setDescription (valueText (param_, v));
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const bool hot = isMouseOverOrDragging();
        constexpr float cx = 18.0f, cy = 18.0f, start = 1.25f * juce::MathConstants<float>::pi, sweep = 1.5f * juce::MathConstants<float>::pi;
        g.setColour (hot ? theme::kFaceHot : theme::kFace);
        g.fillEllipse (cx - 11.0f, cy - 11.0f, 22.0f, 22.0f);
        const float t = model_.control (param_).convertTo0to1 (shown_);
        const auto arc = [&] (float from, float to, juce::Colour c) {
            juce::Path path;
            path.addCentredArc (cx, cy, 15.0f, 15.0f, 0.0f, start + sweep * from, start + sweep * to, true);
            g.setColour (c);
            g.strokePath (path, juce::PathStrokeType (3.5f));
        };
        arc (0.0f, 1.0f, theme::kTrack);
        const float origin = param_ == Param::output ? model_.control (param_).convertTo0to1 (0.0f) : 0.0f;
        if (std::abs (t - origin) > 0.001f)
            arc (juce::jmin (origin, t), juce::jmax (origin, t), theme::kEffect);
        const float a = start + sweep * t, sx = std::sin (a), sy = -std::cos (a);
        g.setColour (theme::kText);
        g.drawLine (cx + 4.5f * sx, cy + 4.5f * sy, cx + 9.5f * sx, cy + 9.5f * sy, 2.5f);
        g.setFont (font (13.0f, true));
        g.setColour (hot ? juce::Colours::white : theme::kText);
        g.drawText (spec (param_).name, 42, 0, getWidth() - 42, 18, juce::Justification::centredLeft);
        g.setFont (font (13.0f));
        g.setColour (theme::kText);
        g.drawText (valueText (param_, shown_), 42, 18, getWidth() - 42, 18, juce::Justification::centredLeft);
        if (hasKeyboardFocus (false))
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 4.0f, 2.0f);
    }

    void mouseEnter (const juce::MouseEvent&) override
    {
        help_.show (spec (param_).name, helpText (param_));
        repaint();
    }
    void mouseExit (const juce::MouseEvent&) override
    {
        help_.show ({}, {});
        repaint();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        model_.begin (param_);
        value_ = model_.control (param_).convertTo0to1 (shown_);
        last_ = e.position;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto d = e.position - last_;
        last_ = e.position;
        const float travel = spec (param_).stepped() ? 30.0f * (spec (param_).max + 1.0f) : 200.0f;
        value_ = juce::jlimit (0.0f, 1.0f, value_ + (d.x - d.y) / travel * (e.mods.isShiftDown() ? 0.1f : 1.0f));
        move (value_);
    }
    void mouseUp (const juce::MouseEvent&) override { model_.end (param_); }
    void mouseDoubleClick (const juce::MouseEvent&) override { once (spec (param_).initial); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.mods.isAnyMouseButtonDown())
            return;
        wheel_ += (w.isReversed ? -w.deltaY : w.deltaY) * (e.mods.isShiftDown() ? 0.1f : 1.0f);
        const float step = spec (param_).stepped() ? 0.15f : 0.02f;
        if (const int steps = static_cast<int> (wheel_ / step); steps != 0)
        {
            wheel_ -= static_cast<float> (steps) * step;
            nudge (static_cast<float> (steps));
        }
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::rightKey))
            return nudge (1.0f), true;
        if (k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::leftKey))
            return nudge (-1.0f), true;
        return false;
    }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

private:
    void move (float normalised)
    {
        model_.set (param_, model_.control (param_).convertFrom0to1 (normalised));
        refresh();
    }
    void nudge (float steps)
    {
        const auto& s = spec (param_);
        if (s.stepped())
            return once (juce::jlimit (s.min, s.max, shown_ + (steps > 0.0f ? 1.0f : -1.0f)));
        const auto& c = model_.control (param_);
        once (c.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, c.convertTo0to1 (shown_) + 0.01f * steps)));
    }
    void once (float v)
    {
        model_.begin (param_);
        model_.set (param_, v);
        model_.end (param_);
        refresh();
    }

    Model& model_;
    Param param_;
    Help& help_;
    float shown_ = -1.0e9f, value_ = 0.0f, wheel_ = 0.0f;
    juce::Point<float> last_;
};

} // namespace confound::ui
