// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Loads the built OpenSvar.vst3 the way a DAW would and exercises it:
// every instrument, MIDI, parameter automation, state save/restore,
// odd block sizes / sample rates, and editor creation.
//
//   opensvar_host_test <path/to/OpenSvar.vst3>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

using namespace juce;

namespace
{
int failures = 0;

void check (bool ok, const String& what)
{
    if (! ok)
    {
        ++failures;
        std::cout << "  FAIL: " << what << std::endl;
    }
}

AudioProcessorParameter* findParam (AudioPluginInstance& p, const String& name)
{
    for (auto* param : p.getParameters())
        if (param->getName (64) == name)
            return param;
    return nullptr;
}

struct Stats
{
    float peak = 0;
    double sumSq = 0;
    int64 count = 0;
    bool finite = true;

    void add (const AudioBuffer<float>& b)
    {
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float v = b.getSample (c, i);
                finite = finite && std::isfinite (v);
                peak = jmax (peak, std::abs (v));
                sumSq += v * v;
                ++count;
            }
    }
    double rms() const { return count > 0 ? std::sqrt (sumSq / (double) count) : 0.0; }
};

Stats run (AudioPluginInstance& plugin, double seconds, int blockSize, double rate,
           const std::function<void (MidiBuffer&, int blockIndex)>& midiFn)
{
    Stats s;
    AudioBuffer<float> buffer (2, blockSize);
    const int blocks = (int) (seconds * rate / blockSize);
    for (int b = 0; b < blocks; ++b)
    {
        MidiBuffer midi;
        if (midiFn)
            midiFn (midi, b);
        buffer.clear();
        plugin.processBlock (buffer, midi);
        s.add (buffer);
    }
    return s;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cout << "usage: opensvar_host_test <OpenSvar.vst3>" << std::endl;
        return 2;
    }

    ScopedJuceInitialiser_GUI juce;

    VST3PluginFormat format;
    OwnedArray<PluginDescription> types;
    format.findAllTypesForFile (types, File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    check (types.size() == 1, "exactly one plug-in type found in the VST3");
    if (types.isEmpty())
        return 1;

    const auto& desc = *types[0];
    std::cout << "found: " << desc.name << " by " << desc.manufacturerName << ", instrument=" << (int) desc.isInstrument
              << std::endl;
    check (desc.isInstrument, "plug-in reports itself as an instrument");

    String error;
    auto plugin = format.createInstanceFromDescription (desc, 48000.0, 512, error);
    check (plugin != nullptr, "instantiation: " + error);
    if (plugin == nullptr)
        return 1;

    plugin->enableAllBuses();
    plugin->setPlayConfigDetails (0, 2, 48000.0, 512);
    plugin->prepareToPlay (48000.0, 512);

    auto* instrument = findParam (*plugin, "Instrument");
    auto* drone = findParam (*plugin, "Tanpura Drone");
    auto* character = findParam (*plugin, "Character");
    check (instrument != nullptr && drone != nullptr && character != nullptr, "expected parameters are exposed");
    std::cout << "parameters: " << plugin->getParameters().size() << ", programs: " << plugin->getNumPrograms() << std::endl;

    // 1. every instrument makes sound
    const int numInstruments = instrument != nullptr ? instrument->getNumSteps() : 0;
    check (numInstruments == 9, "nine instruments (got " + String (numInstruments) + ")");
    for (int i = 0; i < numInstruments; ++i)
    {
        instrument->setValueNotifyingHost ((float) i / (float) (numInstruments - 1));
        auto stats = run (*plugin, 1.5, 512, 48000.0, [] (MidiBuffer& m, int b)
        {
            if (b == 1)  { m.addEvent (MidiMessage::noteOn (1, 60, 0.9f), 10); m.addEvent (MidiMessage::noteOn (1, 64, 0.8f), 300); }
            if (b == 40) { m.addEvent (MidiMessage::noteOff (1, 60), 0); m.addEvent (MidiMessage::noteOff (1, 64), 5); }
        });
        std::cout << "  " << instrument->getCurrentValueAsText() << ": rms " << stats.rms() << " peak " << stats.peak << std::endl;
        check (stats.finite, instrument->getCurrentValueAsText() + " finite");
        check (stats.rms() > 0.003, instrument->getCurrentValueAsText() + " audible");
        check (stats.peak <= 1.0f, instrument->getCurrentValueAsText() + " within full scale");
        run (*plugin, 0.2, 512, 48000.0, [] (MidiBuffer& m, int b) { if (b == 0) m.addEvent (MidiMessage::allNotesOff (1), 0); });
    }

    // 2. drone with no notes
    instrument->setValueNotifyingHost (0.0f);
    drone->setValueNotifyingHost (1.0f);
    {
        auto stats = run (*plugin, 3.0, 256, 48000.0, nullptr);
        check (stats.finite && stats.rms() > 0.005, "tanpura drone plays by itself (rms " + String (stats.rms()) + ")");
    }

    // 2b. taal player on its own (no playhead from this host => free tempo)
    if (auto* taalOn = findParam (*plugin, "Taal Player"))
    {
        drone->setValueNotifyingHost (0.0f);
        run (*plugin, 6.0, 512, 48000.0, nullptr); // let the drone fade
        taalOn->setValueNotifyingHost (1.0f);
        auto stats = run (*plugin, 4.0, 512, 48000.0, nullptr);
        check (stats.finite && stats.rms() > 0.01 && stats.peak <= 1.0f,
               "taal player plays without notes (rms " + String (stats.rms()) + ")");
        taalOn->setValueNotifyingHost (0.0f);
        drone->setValueNotifyingHost (1.0f); // the state test below expects it on
    }
    else
    {
        check (false, "Taal Player parameter exposed");
    }

    // 3. state round trip
    {
        character->setValueNotifyingHost (0.83f);
        MemoryBlock state;
        plugin->getStateInformation (state);
        check (state.getSize() > 100, "state is saved");
        character->setValueNotifyingHost (0.1f);
        drone->setValueNotifyingHost (0.0f);
        plugin->setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (character->getValue() - 0.83f) < 0.01f, "character restored from state");
        check (drone->getValue() > 0.5f, "drone switch restored from state");

        // pluginval's check: a non-snapped value set after saving must be undone by restoring
        drone->setValueNotifyingHost (0.0f);
        MemoryBlock offState;
        plugin->getStateInformation (offState);
        drone->setValueNotifyingHost (0.248f);
        plugin->setStateInformation (offState.getData(), (int) offState.getSize());
        check (std::abs (drone->getValue()) < 0.1f, "in-between switch value replaced by restored state (got "
                                                        + String (drone->getValue()) + ")");
        drone->setValueNotifyingHost (0.0f);
    }

    // 4. programs
    for (int i = 0; i < plugin->getNumPrograms(); ++i)
    {
        plugin->setCurrentProgram (i);
        check (plugin->getProgramName (i).isNotEmpty(), "program " + String (i) + " has a name");
    }
    std::cout << "  program " << plugin->getCurrentProgram() << " = " << plugin->getProgramName (plugin->getCurrentProgram()) << std::endl;

    // 5. hostile block sizes, sample rates, automation every block
    for (double rate : { 44100.0, 96000.0 })
    {
        for (int block : { 1, 17, 64, 1024 })
        {
            plugin->releaseResources();
            plugin->setPlayConfigDetails (0, 2, rate, block);
            plugin->prepareToPlay (rate, block);
            Random rng (42);
            auto stats = run (*plugin, 0.6, block, rate, [&] (MidiBuffer& m, int b)
            {
                instrument->setValueNotifyingHost ((float) ((b / 50) % 9) / 8.0f);
                character->setValueNotifyingHost (rng.nextFloat());
                if (b % 7 == 0) m.addEvent (MidiMessage::noteOn (1, 48 + rng.nextInt (36), (uint8) (1 + rng.nextInt (126))), 0);
                if (b % 11 == 0) m.addEvent (MidiMessage::noteOff (1, 48 + rng.nextInt (36)), 0);
                if (b % 5 == 0) m.addEvent (MidiMessage::pitchWheel (1, rng.nextInt (16384)), 0);
                if (b % 13 == 0) m.addEvent (MidiMessage::controllerEvent (1, 1, rng.nextInt (128)), 0);
                if (b % 17 == 0) m.addEvent (MidiMessage::controllerEvent (1, 64, rng.nextBool() ? 127 : 0), 0);
            });
            check (stats.finite && stats.peak <= 1.0f, "stress at " + String (rate) + " Hz / block " + String (block));
        }
    }

    // 6. editor
    {
        std::unique_ptr<AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
        check (editor != nullptr, "editor can be created");
        if (editor != nullptr)
        {
            check (editor->getWidth() >= 600 && editor->getHeight() >= 400, "editor has a sensible size");
            auto snapshot = editor->createComponentSnapshot (editor->getLocalBounds());
            check (snapshot.isValid(), "editor paints");
            if (argc > 2)
            {
                File out (argv[2]);
                out.deleteFile();
                FileOutputStream stream (out);
                PNGImageFormat().writeImageToStream (snapshot, stream);
                std::cout << "  wrote " << out.getFullPathName() << std::endl;
            }
            plugin->editorBeingDeleted (editor.get());
        }
    }

    plugin->releaseResources();
    plugin.reset();

    std::cout << (failures == 0 ? "HOST TEST PASSED" : String (failures) + " HOST TEST FAILURE(S)") << std::endl;
    return failures == 0 ? 0 : 1;
}
