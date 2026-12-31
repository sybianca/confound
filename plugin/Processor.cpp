// SPDX-License-Identifier: AGPL-3.0-only
#include "Model.h"
#include "Editor.h"
#include "NoteEventBuffer.h"
#include "Text.h"

#include <clap-juce-extensions/clap-juce-extensions.h>

namespace confound
{
namespace
{
class Processor final : public juce::AudioProcessor, public clap_juce_extensions::clap_properties, public Model
{
public:
    Processor()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo()).withOutput ("Output", juce::AudioChannelSet::stereo()))
    {
        for (std::size_t i = 0; i < kParams; ++i)
        {
            const auto p = static_cast<Param> (i);
            const auto& s = kSpecs[i];
            const juce::ParameterID id { s.id, 1 };
            if (p == Param::bypass)
                controls_[i] = new juce::AudioParameterBool (id, s.name, false);
            else if (s.stepped())
            {
                juce::StringArray names;
                for (const char* c : s.choices)
                    if (c != nullptr)
                        names.add (c);
                controls_[i] = new juce::AudioParameterChoice (id, s.name, names, static_cast<int> (s.initial));
            }
            else
            {
                juce::NormalisableRange<float> range (s.min, s.max);
                if (p == Param::smooth)
                    range.setSkewForCentre (2.0f);
                controls_[i] = new juce::AudioParameterFloat (id, s.name, range, s.initial,
                    juce::AudioParameterFloatAttributes().withLabel (s.unit).withStringFromValueFunction (
                        [decimals = s.decimals] (float v, int) { return juce::String (v, decimals); }));
            }
            addParameter (controls_[i]);
        }
    }

    bool isBusesLayoutSupported (const BusesLayout& b) const override
    {
        const auto main = b.getMainOutputChannelSet();
        return main == b.getMainInputChannelSet() && (main == juce::AudioChannelSet::mono() || main == juce::AudioChannelSet::stereo());
    }
    void prepareToPlay (double rate, int) override
    {
        engine.prepare (rate);
        padDown_ = -1;
    }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        const juce::ScopedNoDenormals guard;
        events_.clear();
        if (const int now = pad.load(); now != padDown_)
        {
            if (padDown_ >= 0)
                events_.add (0, padDown_, false);
            if (now >= 0)
                events_.add (0, now, true);
            padDown_ = now;
        }
        for (const auto m : midi)
        {
            if (m.numBytes < 2)
                continue;
            const int kind = m.data[0] & 0xf0, first = m.data[1], second = m.numBytes > 2 ? m.data[2] : 0;
            if (kind == 0x90 && second > 0)
                events_.add (m.samplePosition, first, true);
            else if (kind == 0x80 || kind == 0x90)
                events_.add (m.samplePosition, first, false);
            else if (kind == 0xb0 && (first == 120 || first == 123))
                events_.add (m.samplePosition, -1, false);
        }
        midi.clear();

        Transport t;
        if (auto* head = getPlayHead())
            if (const auto position = head->getPosition())
            {
                const auto bpm = position->getBpm();
                const auto beat = position->getPpqPosition();
                if (const auto signature = position->getTimeSignature(); signature && signature->numerator > 0 && signature->denominator > 0)
                    t.beatsPerBar = 4.0 * signature->numerator / signature->denominator;
                t.known = bpm && *bpm > 0.0;
                t.bpm = bpm.orFallback (120.0);
                t.playing = position->getIsPlaying() && beat;
                t.beat = beat.orFallback (0.0);
                t.barStart = position->getPpqPositionOfLastBarStart().orFallback (std::floor (t.beat / t.beatsPerBar) * t.beatsPerBar);
                if (const auto loop = position->getLoopPoints(); loop && position->getIsLooping())
                {
                    t.looping = true;
                    t.loopStart = loop->ppqStart;
                    t.loopEnd = loop->ppqEnd;
                }
            }
        const int channels = juce::jmin (2, getMainBusNumOutputChannels(), buffer.getNumChannels());
        if (channels > 0)
            engine.process (buffer.getArrayOfWritePointers(), channels, buffer.getNumSamples(), settings(), t, events_.events());
    }

    juce::AudioProcessorParameter* getBypassParameter() const override
    {
        return is_clap ? nullptr : &control (Param::bypass); // REAPER rewrites a CLAP bypass when it loads a project (Convect, ADR 0005)
    }
    const juce::String getName() const override { return "Confound"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override { return new ui::Editor (*this, *this); }

    void getStateInformation (juce::MemoryBlock& data) override
    {
        juce::MemoryOutputStream stream (data, false);
        save().writeToStream (stream);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (data != nullptr && size > 0)
            restore (juce::ValueTree::readFromData (data, static_cast<std::size_t> (size)));
    }

private:
    NoteEventBuffer events_;
    int padDown_ = -1;
};
} // namespace
} // namespace confound

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new confound::Processor(); }
