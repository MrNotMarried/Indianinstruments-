// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Loads the built OpenSvar.vst3 the way a DAW would and exercises it:
// every instrument, MIDI, parameter automation, state save/restore,
// odd block sizes / sample rates, and editor creation.
//
//   opensvar_host_test <path/to/OpenSvar.vst3> [screenshot.png | --legacy-state-only]

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

#include "fixtures/LegacyStateXml.h"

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

void testLegacyState (AudioPluginInstance& plugin, AudioProcessorParameter& source,
                      AudioProcessorParameter& instrument, AudioProcessorParameter& character,
                      AudioProcessorParameter& drone, AudioProcessorParameter& lockSa)
{
    const auto legacy = parseXML (legacyStateXml);
    check (legacy != nullptr, "v0.1 state fixture parses");
    if (legacy == nullptr)
        return;

    // Use JUCE's VST3 host envelope to pass the original processor state to the plug-in.
    MemoryBlock component;
    AudioProcessor::copyXmlToBinary (*legacy, component);
    XmlElement envelope ("VST3PluginState");
    envelope.createNewChildElement ("IComponent")->addTextElement (component.toBase64Encoding());
    MemoryBlock legacySession;
    AudioProcessor::copyXmlToBinary (envelope, legacySession);

    source.setValueNotifyingHost (1.0f);
    MemoryBlock acousticSession;
    plugin.getStateInformation (acousticSession);
    lockSa.setValueNotifyingHost (1.0f);
    check (source.getValue() > 0.5f, "Acoustic active before opening v0.1 session");
    plugin.setStateInformation (legacySession.getData(), static_cast<int> (legacySession.getSize()));
    check (source.getValue() < 0.5f, "opening v0.1 session switches Acoustic to Modelled");
    check (lockSa.getValue() < 0.5f, "opening a session without Lock Sa restores its unlocked behaviour");
    check (instrument.getCurrentValueAsText() == "Sarod", "v0.1 Sarod instrument restored");
    check (std::abs (character.getValue() - 0.375f) < 0.001f, "v0.1 custom Character restored");
    check (drone.getValue() > 0.5f, "v0.1 drone switch restored");

    MemoryBlock migrated;
    plugin.getStateInformation (migrated);
    plugin.setStateInformation (acousticSession.getData(), static_cast<int> (acousticSession.getSize()));
    check (source.getValue() > 0.5f, "opening v0.2 Acoustic session restores Acoustic");
    plugin.setStateInformation (migrated.getData(), static_cast<int> (migrated.getSize()));
    check (source.getValue() < 0.5f, "resaved v0.1 session reopens in Modelled");
    plugin.setStateInformation (acousticSession.getData(), static_cast<int> (acousticSession.getSize()));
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
void testFillController (VST3PluginFormat& format, const PluginDescription& desc)
{
    constexpr double rate = 24000.0;
    constexpr int block = 128;
    std::array<std::unique_ptr<AudioPluginInstance>, 2> instances;
    for (auto& instance : instances)
    {
        String error;
        instance = format.createInstanceFromDescription (desc, rate, block, error);
        if (! instance)
        {
            check (false, "create instance for fill comparison: " + error);
            return;
        }
        instance->setPlayConfigDetails (0, 2, rate, block);
        for (const auto& setting : std::initializer_list<std::pair<String, float>> {
                { "Taal Player", 1.0f }, { "Taal", 5.0f / 6.0f }, // Dadra
                { "Taal Variation", 0.0f }, { "Reverb Mix", 0.0f } })
        {
            auto* param = findParam (*instance, setting.first);
            if (! param)
            {
                check (false, "missing " + setting.first + " for fill comparison");
                return;
            }
            param->setValueNotifyingHost (setting.second);
        }
        instance->prepareToPlay (rate, block);
    }

    // At 100 BPM, the last two matras of Dadra start at 2.4 s and land at 3.6 s.
    AudioBuffer<float> buffers[] { { 2, block }, { 2, block } };
    float beforePickup = 0.0f, insidePickup = 0.0f;
    for (int start = 0; start < static_cast<int> (rate * 3.6); start += block)
    {
        for (int take = 0; take < 2; ++take)
        {
            MidiBuffer midi;
            if (start == block)
                midi.addEvent (MidiMessage::controllerEvent (1, 80, take == 0 ? 0 : 127), 37);
            buffers[take].clear();
            instances[static_cast<size_t> (take)]->processBlock (buffers[take], midi);
        }
        for (int i = 0; i < block; ++i)
        {
            const float difference = std::abs (buffers[0].getSample (0, i) - buffers[1].getSample (0, i));
            auto& peak = start + i < static_cast<int> (rate * 2.39) ? beforePickup : insidePickup;
            peak = jmax (peak, difference);
        }
    }
    check (beforePickup < 0.00001f, "MIDI cue leaves the groove intact before the fill");
    check (insidePickup > 0.01f, "MIDI CC 80 plays an audible pickup through the VST3");
    for (auto& instance : instances)
        instance->releaseResources();
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cout << "usage: opensvar_host_test <OpenSvar.vst3> [screenshot.png | --legacy-state-only]" << std::endl;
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
    auto* source = findParam (*plugin, "Sound Source");
    check (source != nullptr && source->getNumSteps() == 2 && source->getValue() > 0.5f, "new instances use Acoustic");
    auto* character = findParam (*plugin, "Character");
    auto* lockSa = findParam (*plugin, "Lock Sa");
    auto* tonic = findParam (*plugin, "Sa (Tonic)");
    check (lockSa != nullptr && lockSa->getNumSteps() == 2 && lockSa->getValue() < 0.5f,
           "new instances expose Lock Sa and start unlocked");
    check (tonic != nullptr, "Sa parameter is exposed");
    check (instrument != nullptr && drone != nullptr && character != nullptr, "expected parameters are exposed");
    std::cout << "parameters: " << plugin->getParameters().size() << ", programs: " << plugin->getNumPrograms() << std::endl;

    if (source != nullptr && instrument != nullptr && character != nullptr && drone != nullptr && lockSa != nullptr)
        testLegacyState (*plugin, *source, *instrument, *character, *drone, *lockSa);

    if (argc == 3 && String (argv[2]) == "--legacy-state-only")
    {
        plugin->releaseResources();
        std::cout << (failures == 0 ? "LEGACY STATE TEST PASSED" : "LEGACY STATE TEST FAILED") << std::endl;
        return failures == 0 ? 0 : 1;
    }

    // 1. every instrument makes sound
    testFillController (format, desc);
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
        if (source != nullptr) source->setValueNotifyingHost (0.0f);
        character->setValueNotifyingHost (0.83f);
        MemoryBlock state;
        plugin->getStateInformation (state);
        check (state.getSize() > 100, "state is saved");
        if (source != nullptr) source->setValueNotifyingHost (1.0f);
        character->setValueNotifyingHost (0.1f);
        drone->setValueNotifyingHost (0.0f);
        plugin->setStateInformation (state.getData(), (int) state.getSize());
        check (source != nullptr && source->getValue() < 0.5f, "saved modelled mode restored");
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

    if (lockSa != nullptr && tonic != nullptr)
    {
        auto playBlock = [&] { run (*plugin, 0.02, 512, 48000.0, nullptr); };
        const auto changePreset = [&] (int index)
        {
            plugin->setCurrentProgram (index);
            playBlock();
        };
        lockSa->setValueNotifyingHost (1.0f);
        tonic->setValueNotifyingHost (5.0f / 11.0f); // singer's Sa is F
        playBlock();
        changePreset (8); // Bansuri - Bhupali normally selects E
        check (instrument->getCurrentValueAsText() == "Bansuri", "locked Sa still changes the instrument");
        check (tonic->getCurrentValueAsText() == "F", "selecting a different preset keeps the singer's Sa");
        tonic->setValueNotifyingHost (7.0f / 11.0f); // a deliberate change while locked
        playBlock();
        changePreset (plugin->getNumPrograms() - 1);
        check (tonic->getCurrentValueAsText() == "G", "accompaniment preset honours a manually updated locked Sa");

        MemoryBlock saved;
        plugin->getStateInformation (saved);
        lockSa->setValueNotifyingHost (0.0f);
        playBlock();
        changePreset (8);
        check (tonic->getCurrentValueAsText() == "E", "unlocked presets select their authored Sa");
        plugin->setStateInformation (saved.getData(), (int) saved.getSize());
        check (lockSa->getValue() > 0.5f && tonic->getCurrentValueAsText() == "G", "session restores Lock Sa and tonic together");
        changePreset (4);
        check (tonic->getCurrentValueAsText() == "G", "reopened session keeps its locked Sa across preset changes");
    }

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
