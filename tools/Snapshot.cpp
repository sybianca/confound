// SPDX-License-Identifier: AGPL-3.0-only
// Draws the window in the middle of the demonstration: confound-snapshot <file.png> [beats]
#include "Demo.h"
#include "Editor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    const juce::ScopedJuceInitialiser_GUI gui;
    const std::unique_ptr<juce::AudioProcessor> processor (createPluginFilter());
    auto& model = dynamic_cast<confound::Model&> (*processor);
    model.engine.prepare (confound::demo::kRate);
    auto x = confound::demo::beat (8);
    x.resize (static_cast<std::size_t> (juce::String (argc > 2 ? argv[2] : "15.2").getDoubleValue() * confound::demo::kRate * 60.0 / confound::demo::kBpm));
    confound::demo::play (model.engine, x, model.settings());
    const auto view = confound::ui::makeView (model, false);
    const auto image = view->createComponentSnapshot (view->getLocalBounds(), true, 2.0f);
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    return stream.openedOk() && juce::PNGImageFormat().writeImageToStream (image, stream) ? 0 : 1;
}
