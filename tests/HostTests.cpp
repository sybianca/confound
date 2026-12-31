// SPDX-License-Identifier: AGPL-3.0-only
// Loads the built bundles as a host does, plays one key and listens: confound-host-tests <file> ...
#include <clap/clap.h>
#include <juce_audio_processors/juce_audio_processors.h>
#if JUCE_MAC
 #include <AudioToolbox/AudioToolbox.h>
#endif

#include <cstdio>
#include <random>

namespace
{
constexpr double kRate = 48000.0;
constexpr int kBlock = 480, kBeat = 24000, kDown = 4 * kBeat, kUp = 6 * kBeat, kTotal = 8 * kBeat, kBar = 4 * kBeat;
constexpr int kRepeat = kBeat / 4, kSmooth = 200;

// The key goes down on the second bar. Straight on, it asks for beat 1, which it is; in a loop of one bar, for
// beat 3, last heard before the return: the format has to pass the ends of the loop on.
struct Scene
{
    bool loop;
    int note() const { return loop ? 76 : 72; } // 1/16
    int source() const { return loop ? 2 * kBeat : kDown; }
    int song (int at) const { return loop ? at % kBar : at; }
};
constexpr Scene kScenes[] { { false }, { true } };

std::vector<float> noise()
{
    std::mt19937 random (11);
    std::uniform_real_distribution<float> d (-0.5f, 0.5f);
    std::vector<float> x (kTotal);
    for (auto& v : x) v = d (random);
    return x;
}

const char* judge (const std::vector<float>& in, const std::vector<float>& out, const Scene& scene)
{
    const auto same = [&] (int a, int b, int n) {
        for (int i = 0; i < n; ++i)
            if (std::abs (out[static_cast<std::size_t> (a + i)] - in[static_cast<std::size_t> (b + i)]) > 1.0e-5f) return false;
        return true;
    };
    if (! same (0, 0, kDown)) return "the sound changes before the key";
    for (int r = 1; r < 8; ++r)
        if (! same (kDown + r * kRepeat + kSmooth, scene.source() + kSmooth, kRepeat - kSmooth))
            return scene.loop ? "the key does not reach before the loop return" : "the key does not repeat the slice";
    if (! same (kUp + kSmooth, kUp + kSmooth, kTotal - kUp - kSmooth)) return "the sound does not come back";
    return nullptr;
}

struct Head final : juce::AudioPlayHead
{
    int at = 0;
    Scene scene { false };
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        const double beat = static_cast<double> (scene.song (at)) / kBeat;
        p.setBpm (120.0);
        p.setTimeSignature (TimeSignature { 4, 4 });
        p.setPpqPosition (beat);
        p.setPpqPositionOfLastBarStart (std::floor (beat / 4.0) * 4.0);
        p.setTimeInSamples (at);
        p.setTimeInSeconds (at / kRate);
        p.setIsPlaying (true);
        p.setIsLooping (scene.loop);
        if (scene.loop) p.setLoopPoints (LoopPoints { 0.0, 4.0 });
        return p;
    }
};

const char* throughJuce (const juce::String& path)
{
    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager (formats);
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* f : formats.getFormats())
        if (f->fileMightContainThisPluginType (path))
            f->findAllTypesForFile (found, path);
    if (found.isEmpty()) return "not found";
    juce::String error;
    const auto plugin = formats.createPluginInstance (*found[0], kRate, kBlock, error);
    if (plugin == nullptr) return "cannot be created";
    if (! plugin->acceptsMidi()) return "takes no notes";
    Head head;
    plugin->setPlayHead (&head);
    const char* problem = nullptr;
    for (const auto& scene : kScenes)
    {
        head.scene = scene;
        plugin->prepareToPlay (kRate, kBlock);
        const auto in = noise();
        auto out = in;
        for (int at = 0; at < kTotal; at += kBlock)
        {
            head.at = at;
            juce::AudioBuffer<float> buffer (juce::jmax (2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), kBlock);
            buffer.clear();
            for (int c = 0; c < 2; ++c) buffer.copyFrom (c, 0, in.data() + at, kBlock);
            juce::MidiBuffer midi;
            if (at == kDown) midi.addEvent (juce::MidiMessage::noteOn (1, scene.note(), 0.8f), 0);
            if (at == kUp) midi.addEvent (juce::MidiMessage::noteOff (1, scene.note()), 0);
            plugin->processBlock (buffer, midi);
            std::copy_n (buffer.getReadPointer (0), kBlock, out.data() + at);
        }
        plugin->releaseResources();
        if (problem == nullptr) problem = judge (in, out, scene);
    }
    plugin->setPlayHead (nullptr);
    return problem;
}

#if JUCE_MAC
const char* throughAudioUnit (const juce::String& path)
{
    const auto binary = juce::File (path).getChildFile ("Contents/MacOS/Confound");
    static juce::DynamicLibrary library;
    if (! library.open (binary.getFullPathName())) return "cannot open the AU bundle binary";
    const auto factory = reinterpret_cast<AudioComponentFactoryFunction> (library.getFunction ("ConfoundAUFactory"));
    if (factory == nullptr) return "has no AU factory";

    // Register the built binary for this process under a test subtype so an
    // installed copy of Confound cannot satisfy the lookup.
    const AudioComponentDescription desc { kAudioUnitType_MusicEffect,
        juce::ByteOrder::bigEndianInt ("CfTs"), juce::ByteOrder::bigEndianInt ("Cnfp"), kAudioComponentFlag_SandboxSafe, 0 };
    if (AudioComponentRegister (&desc, CFSTR ("Confine Project: Confound test"), 1, factory) == nullptr)
        return "cannot register the AU";
    return throughJuce ("AudioUnit:aumf,CfTs,Cnfp");
}
#endif

const char* throughClap (const juce::String& path)
{
    auto binary = juce::File (path);
    if (binary.isDirectory()) binary = binary.getChildFile ("Contents/MacOS").getChildFile (binary.getFileNameWithoutExtension());
    static juce::DynamicLibrary library;
    if (! library.open (binary.getFullPathName())) return "cannot be opened";
    const auto* entry = static_cast<const clap_plugin_entry*> (library.getFunction ("clap_entry"));
    if (entry == nullptr || ! entry->init (path.toRawUTF8())) return "has no entry";
    const auto* factory = static_cast<const clap_plugin_factory*> (entry->get_factory (CLAP_PLUGIN_FACTORY_ID));
    static const clap_host host { CLAP_VERSION, nullptr, "Confound tests", "", "", "1", [] (const clap_host*, const char*) -> const void* { return nullptr; },
                                  [] (const clap_host*) {}, [] (const clap_host*) {}, [] (const clap_host*) {} };
    const auto* plugin = factory->create_plugin (factory, &host, factory->get_plugin_descriptor (factory, 0)->id);
    if (plugin == nullptr || ! plugin->init (plugin)) return "cannot be created";
    const char* problem = nullptr;
    for (const auto& scene : kScenes)
    {
        if (! plugin->activate (plugin, kRate, 1, kBlock) || ! plugin->start_processing (plugin)) return "cannot be started";
        const auto in = noise();
        auto out = in;
        for (int at = 0; at < kTotal; at += kBlock)
        {
            std::vector<float> l (in.begin() + at, in.begin() + at + kBlock), r = l, ol (kBlock), orr (kBlock);
            float *ins[] { l.data(), r.data() }, *outs[] { ol.data(), orr.data() };
            clap_audio_buffer input { ins, nullptr, 2, 0, 0 }, output { outs, nullptr, 2, 0, 0 };
            clap_event_transport transport {};
            transport.header = { sizeof (transport), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_TRANSPORT, 0 };
            transport.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_HAS_TIME_SIGNATURE | CLAP_TRANSPORT_IS_PLAYING;
            if (scene.loop)
            {
                transport.flags |= CLAP_TRANSPORT_IS_LOOP_ACTIVE;
                transport.loop_end_beats = 4 * CLAP_BEATTIME_FACTOR;
            }
            transport.tempo = 120.0;
            transport.tsig_num = transport.tsig_denom = 4;
            transport.song_pos_beats = static_cast<clap_beattime> (static_cast<double> (scene.song (at)) / kBeat * CLAP_BEATTIME_FACTOR);
            transport.bar_number = scene.song (at) / kBar;
            transport.bar_start = static_cast<clap_beattime> (transport.bar_number) * 4 * CLAP_BEATTIME_FACTOR;
            clap_event_note note {};
            note.header = { sizeof (note), 0, CLAP_CORE_EVENT_SPACE_ID, static_cast<std::uint16_t> (at == kDown ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF), 0 };
            note.note_id = -1;
            note.key = scene.note();
            note.velocity = 0.8;
            clap_input_events events { &note, [] (const clap_input_events*) -> std::uint32_t { return 1; },
                                       [] (const clap_input_events* e, std::uint32_t) { return static_cast<const clap_event_header*> (e->ctx); } };
            if (at != kDown && at != kUp) events.size = [] (const clap_input_events*) -> std::uint32_t { return 0; };
            clap_output_events ignored { nullptr, [] (const clap_output_events*, const clap_event_header*) { return true; } };
            const clap_process process { at, kBlock, &transport, &input, &output, 1, 1, &events, &ignored };
            if (plugin->process (plugin, &process) == CLAP_PROCESS_ERROR) return "fails to process";
            std::copy (ol.begin(), ol.end(), out.begin() + at);
        }
        plugin->stop_processing (plugin);
        plugin->deactivate (plugin);
        if (problem == nullptr) problem = judge (in, out, scene);
    }
    plugin->destroy (plugin);
    entry->deinit();
    return problem;
}
} // namespace

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    int failed = argc < 2;
    for (int i = 1; i < argc; ++i)
    {
        const auto path = juce::String::fromUTF8 (argv[i]);
        const char* problem;
        if (path.endsWith (".clap"))
            problem = throughClap (path);
#if JUCE_MAC
        else if (path.endsWith (".component"))
            problem = throughAudioUnit (path);
#endif
        else
            problem = throughJuce (path);
        std::printf ("%s: %s\n", juce::File (path).getFileName().toRawUTF8(), problem == nullptr ? "plays" : problem);
        failed += problem != nullptr;
    }
    return failed != 0;
}
