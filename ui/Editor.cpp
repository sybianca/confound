// SPDX-License-Identifier: AGPL-3.0-only
#include "Editor.h"
#include "Graph.h"
#include "Knob.h"
#include "Pads.h"

namespace confound::ui
{
namespace
{
constexpr int kWidth = 1000, kHeight = 752;

// Header button: a small drawing or a few letters
class Button final : public juce::Button
{
public:
    enum class Icon { previous, next, undo, redo, text };
    Button (const juce::String& name, Icon icon, std::function<void()> action) : juce::Button (name), icon_ (icon)
    {
        setTitle (name);
        setMouseClickGrabsKeyboardFocus (false);
        onClick = std::move (action);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto box = getLocalBounds().toFloat();
        const bool on = getToggleState();
        if (icon_ == Icon::text)
        {
            g.setColour (on ? theme::kText : over ? theme::kFace : theme::kHelp);
            g.fillRoundedRectangle (box.reduced (0.5f), 4.0f);
            g.setColour (theme::kTrack);
            g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);
            g.setColour (on ? theme::kDark : theme::kMuted);
            g.setFont (font (13.0f, true));
            g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred);
            return;
        }
        g.setColour ((over ? theme::kText : theme::kMuted).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
        juce::Path p;
        if (icon_ == Icon::previous || icon_ == Icon::next)
        {
            p.startNewSubPath (10.0f, 3.0f);
            p.lineTo (5.0f, 8.0f);
            p.lineTo (10.0f, 13.0f);
        }
        else
        {
            p.startNewSubPath (6.0f, 3.0f);
            p.lineTo (3.0f, 6.0f);
            p.lineTo (6.0f, 9.0f);
            p.startNewSubPath (3.0f, 6.0f);
            p.lineTo (9.5f, 6.0f);
            p.cubicTo (14.0f, 6.0f, 14.0f, 13.0f, 9.5f, 13.0f);
            p.lineTo (7.0f, 13.0f);
        }
        if (icon_ == Icon::next || icon_ == Icon::redo)
            p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f).translated (16.0f, 0.0f));
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (box.getCentreX() - 8.0f, box.getCentreY() - 8.0f));
    }

private:
    Icon icon_;
};

class View final : public juce::Component, private juce::Timer
{
public:
    View (Model& m, bool animated) : model_ (m), graph_ (m), pads_ (m, help_)
    {
        help_.show = [this] (juce::String name, juce::String text) {
            helpName_ = std::move (name);
            helpBody_ = std::move (text);
            repaint (kHelpBar);
        };
        setOpaque (true);
        setSize (kWidth, kHeight);
        addAndMakeVisible (graph_);
        graph_.setBounds (0, 48, kWidth, 216);
        addAndMakeVisible (pads_);
        pads_.setBounds (24, 308, 952, 224);

        const int count = static_cast<int> (presets().size());
        button ("Previous preset", Button::Icon::previous, { 344, 8, 32, 32 }, [this, count] { model_.load ((model_.preset() + count - 1) % count); });
        name_ = button ("Preset", Button::Icon::text, { 380, 8, 240, 32 }, [this] { menu(); });
        button ("Next preset", Button::Icon::next, { 624, 8, 32, 32 }, [this, count] { model_.load ((model_.preset() + 1) % count); });
        undo_ = button ("Undo", Button::Icon::undo, { 822, 8, 32, 32 }, [this] { model_.undo(); });
        redo_ = button ("Redo", Button::Icon::redo, { 866, 8, 32, 32 }, [this] { model_.redo(); });
        a_ = button ("A", Button::Icon::text, { 910, 8, 33, 32 }, [this] { model_.select (false); });
        b_ = button ("B", Button::Icon::text, { 943, 8, 33, 32 }, [this] { model_.select (true); });

        using P = Param;
        constexpr std::array row1 { P::feel, P::grid, P::root, P::length, P::depth, P::resonance };
        constexpr std::array row2 { P::gate, P::fade, P::smooth, P::mix, P::output };
        constexpr std::array cells { 24, 180, 336, 508, 664, 820 };
        for (std::size_t i = 0; i < row1.size(); ++i)
            knob (row1[i], cells[i], 580);
        for (std::size_t i = 0; i < row2.size(); ++i)
            knob (row2[i], cells[i], 664);
        refresh();
        if (animated)
            startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::kBackground);
        g.setColour (theme::kText);
        g.setFont (font (17.0f, true));
        g.drawText ("Confound", 24, 0, 200, 48, juce::Justification::centredLeft);
        group (g, 24, 616, 276, "Beat of the bar");
        group (g, 664, 312, 276, "Shaped, from beat 1");
        group (g, 24, 468, 548, "Timing");
        group (g, 508, 468, 548, "Sweep");
        group (g, 24, 468, 632, "Cut");
        group (g, 508, 468, 632, "Level");

        g.setColour (theme::kText);
        g.setFont (font (13.0f, true));
        g.drawText ("Peak", kMeter.withHeight (18), juce::Justification::centredLeft);
        g.setColour (theme::kTrack);
        g.fillRect (kMeter.getX(), kMeter.getY() + 24, 96, 6);
        const float db = juce::Decibels::gainToDecibels (peak_, -60.0f);
        g.setColour (theme::kText);
        g.fillRect (static_cast<float> (kMeter.getX()), static_cast<float> (kMeter.getY() + 24), 96.0f * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f), 6.0f);
        g.setFont (font (13.0f));
        g.drawText (db <= -60.0f ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92\xe2\x88\x9e dB")) : juce::String (juce::roundToInt (db)).replace ("-", juce::String::fromUTF8 ("\xe2\x88\x92")) + " dB",
                    kMeter.getX() + 104, kMeter.getY() + 18, 52, 18, juce::Justification::centredLeft);

        g.setColour (theme::kHelp);
        g.fillRect (kHelpBar);
        int x = 24;
        g.setColour (theme::kHelpText);
        if (helpName_.isNotEmpty())
        {
            g.setFont (font (14.0f, true));
            g.drawText (helpName_, x, kHelpBar.getY(), 300, kHelpBar.getHeight(), juce::Justification::centredLeft);
            x += juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), helpName_) + 12;
        }
        g.setFont (font (14.0f));
        g.drawText (helpName_.isEmpty() ? juce::String ("Send notes to the plug-in, or hold a pad. The last key wins, the one held before comes back.") : helpBody_,
                    x, kHelpBar.getY(), kWidth - x - 24, kHelpBar.getHeight(), juce::Justification::centredLeft);
    }

    void refresh()
    {
        for (auto* k : knobs_)
            k->refresh();
        pads_.refresh();
        graph_.repaint();
        name_->setButtonText (juce::String (presets()[static_cast<std::size_t> (model_.preset())].name) + (model_.edited() ? " *" : ""));
        undo_->setEnabled (model_.canUndo());
        redo_->setEnabled (model_.canRedo());
        a_->setToggleState (! model_.slotB(), juce::dontSendNotification);
        b_->setToggleState (model_.slotB(), juce::dontSendNotification);
        const float peak = juce::jmax (model_.engine.scope.peak.exchange (0.0f), peak_ * 0.9f);
        if (std::abs (peak - peak_) > 1.0e-5f)
        {
            peak_ = peak < 1.0e-4f ? 0.0f : peak;
            repaint (kMeter);
        }
    }

private:
    static inline const juce::Rectangle<int> kHelpBar { 0, 710, kWidth, 42 }, kMeter { 820, 664, 156, 36 };

    void timerCallback() override { refresh(); }
    Button* button (const juce::String& name, Button::Icon icon, juce::Rectangle<int> r, std::function<void()> action)
    {
        auto* b = buttons_.add (new Button (name, icon, [this, act = std::move (action)] {
            act();
            refresh();
        }));
        b->setBounds (r);
        addAndMakeVisible (b);
        return b;
    }
    void knob (Param p, int x, int y)
    {
        auto* k = knobs_.add (new Knob (model_, p, help_));
        k->setBounds (x, y, 152, 36);
        addAndMakeVisible (k);
    }
    void menu()
    {
        juce::PopupMenu m;
        for (std::size_t i = 0; i < presets().size(); ++i)
            m.addItem (static_cast<int> (i) + 1, presets()[i].name, true, static_cast<int> (i) == model_.preset());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name_), [safe = juce::Component::SafePointer<View> (this)] (int choice) {
            if (safe != nullptr && choice > 0)
                safe->model_.load (choice - 1);
        });
    }
    static void group (juce::Graphics& g, int x, int width, int y, const char* title)
    {
        g.setColour (theme::kTrack);
        g.fillRect (x, y, width, 1);
        g.setColour (theme::kSecondary);
        g.setFont (font (13.0f));
        g.drawText (title, x, y + 7, width, 17, juce::Justification::centredLeft);
    }

    Model& model_;
    Help help_;
    Graph graph_;
    Pads pads_;
    juce::OwnedArray<Knob> knobs_;
    juce::OwnedArray<Button> buttons_;
    Button *name_ = nullptr, *undo_ = nullptr, *redo_ = nullptr, *a_ = nullptr, *b_ = nullptr;
    juce::String helpName_, helpBody_;
    float peak_ = 0.0f;
};
} // namespace

std::unique_ptr<juce::Component> makeView (Model& m, bool animated) { return std::make_unique<View> (m, animated); }

Editor::Editor (juce::AudioProcessor& p, Model& m) : AudioProcessorEditor (p), view_ (makeView (m))
{
    addAndMakeVisible (*view_);
    setResizable (true, true);
    setResizeLimits (kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (kWidth) / kHeight);
    setSize (kWidth, kHeight);
}
void Editor::resized() { view_->setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / kWidth)); }

} // namespace confound::ui
