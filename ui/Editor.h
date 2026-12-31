// SPDX-License-Identifier: AGPL-3.0-only
// The window, 1000 x 752 at 100 % as in Confine, scaled as a whole.
#pragma once

#include "Model.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace confound::ui
{

std::unique_ptr<juce::Component> makeView (Model&, bool animated = true); // also drawn by tools/Snapshot.cpp

class Editor final : public juce::AudioProcessorEditor
{
public:
    Editor (juce::AudioProcessor&, Model&);
    void resized() override;

private:
    std::unique_ptr<juce::Component> view_;
};

} // namespace confound::ui
