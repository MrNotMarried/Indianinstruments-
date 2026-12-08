// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    struct Preset
    {
        const char* name;
        int instrument, tonic, raga;
        bool just;
        float tone, decay, character, sympathetic, glide, vibrato;
        int bendRange;
        bool drone;
        float reverbMix;
        bool acousticTeentaal = false;
    };

    // instrument: 0 Sitar 1 Sarod 2 Santoor 3 Tanpura 4 Tabla 5 Dholak 6 Bansuri 7 Shehnai 8 Harmonium
    // raga index: see svar::kRagas (0 chromatic, 2 Yaman, 3 Khamaj, 4 Kafi, 6 Bhairavi, 7 Bhairav, 11 Bhupali)
    constexpr Preset kPresets[] = {
        { "Init",                    0, 0, 0,  false, 0.5f,  0.5f,  0.5f,  0.35f, 0.0f,  0.2f,  2, false, 0.2f  },
        { "Sitar - Yaman",           0, 1, 2,  true,  0.55f, 0.6f,  0.6f,  0.45f, 0.0f,  0.1f,  2, true,  0.25f },
        { "Sitar - Meend (mono)",    0, 1, 2,  true,  0.55f, 0.75f, 0.55f, 0.45f, 90.0f, 0.1f,  4, true,  0.25f },
        { "Sarod - Bhairavi",        1, 0, 6,  true,  0.5f,  0.65f, 0.4f,  0.35f, 70.0f, 0.15f, 3, true,  0.22f },
        { "Santoor - Kafi",          2, 2, 4,  true,  0.6f,  0.7f,  0.45f, 0.3f,  0.0f,  0.0f,  2, false, 0.35f },
        { "Tanpura (playable)",      3, 1, 0,  true,  0.45f, 0.8f,  0.6f,  0.2f,  0.0f,  0.0f,  2, false, 0.3f  },
        { "Tabla",                   4, 1, 0,  false, 0.55f, 0.5f,  0.5f,  0.0f,  0.0f,  0.0f,  2, false, 0.12f },
        { "Dholak",                  5, 0, 0,  false, 0.6f,  0.45f, 0.5f,  0.0f,  0.0f,  0.0f,  2, false, 0.12f },
        { "Bansuri - Bhupali",       6, 4, 11, true,  0.45f, 0.4f,  0.45f, 0.0f,  70.0f, 0.35f, 2, true,  0.35f },
        { "Shehnai - Bhairav",       7, 0, 7,  true,  0.55f, 0.35f, 0.5f,  0.0f,  50.0f, 0.4f,  2, true,  0.3f  },
        { "Harmonium - Khamaj",      8, 0, 3,  false, 0.45f, 0.3f,  0.5f,  0.0f,  0.0f,  0.0f,  2, false, 0.18f },
        { "Harmonium - Chromatic",   8, 0, 0,  false, 0.5f,  0.3f,  0.35f, 0.0f,  0.0f,  0.0f,  2, false, 0.15f },
        { "Acoustic - C# Teentaal",  8, 1, 0,  false, 0.5f,  0.45f, 0.5f,  0.0f,  0.0f,  0.0f,  2, true,  0.12f, true },
    };

    constexpr int kNumPresets = static_cast<int> (sizeof (kPresets) / sizeof (kPresets[0]));
}

//==============================================================================
juce::StringArray OpenSvarProcessor::instrumentNames()
{
    juce::StringArray s;
    for (auto* n : svar::kInstrumentNames)
        s.add (n);
    return s;
}

juce::StringArray OpenSvarProcessor::tonicNames()
{
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

juce::StringArray OpenSvarProcessor::ragaNames()
{
    juce::StringArray s;
    for (auto& r : svar::kRagas)
        s.add (r.name);
    return s;
}

juce::StringArray OpenSvarProcessor::taalNames()
{
    juce::StringArray s;
    for (auto& t : svar::kTaals)
        s.add (t.name);
    return s;
}

juce::AudioProcessorValueTreeState::ParameterLayout OpenSvarProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pct = [] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; };
    auto unit = [] (const char* id, const char* name, float def, std::function<String (float, int)> fmt)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (std::move (fmt)));
    };

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::instrument, 1 }, "Instrument", instrumentNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::tonic, 1 }, "Sa (Tonic)", tonicNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::raga, 1 }, "Raga", ragaNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::tuning, 1 }, "Tuning",
                                                        StringArray { "Equal (12-TET)", "Shruti (Just)" }, 0));

    layout.add (unit (ParamIDs::tone, "Tone", 0.5f, pct));
    layout.add (unit (ParamIDs::decay, "Decay", 0.5f, pct));
    layout.add (unit (ParamIDs::character, "Character", 0.5f, pct));
    layout.add (unit (ParamIDs::sympathetic, "Sympathetic Strings", 0.35f, pct));

    NormalisableRange<float> glideRange (0.0f, 1000.0f);
    glideRange.setSkewForCentre (120.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::glide, 1 }, "Glide (Meend)", glideRange, 0.0f,
                                                       AudioParameterFloatAttributes()
                                                           .withLabel ("ms")
                                                           .withStringFromValueFunction ([] (float v, int)
                                                           { return v < 0.5f ? String ("Off") : String (roundToInt (v)) + " ms"; })));

    layout.add (unit (ParamIDs::vibrato, "Vibrato (Gamak)", 0.2f, pct));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::bendRange, 1 }, "Bend Range", 1, 12, 2,
                                                     AudioParameterIntAttributes().withLabel ("st")));

    // a two-step choice rather than AudioParameterBool: its normalised value always snaps
    // to 0 or 1, so a restored state reads back exactly (strict hosts/validators check this)
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::droneOn, 1 }, "Tanpura Drone",
                                                        StringArray { "Off", "On" }, 0));
    layout.add (unit (ParamIDs::droneLevel, "Drone Level", 0.5f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::droneSpeed, 1 }, "Drone Cycle",
                                                       NormalisableRange<float> (2.0f, 10.0f), 4.5f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (
                                                           [] (float v, int) { return String (v, 1) + " s"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::droneFirst, 1 }, "Drone First String",
                                                        StringArray { "Pa", "Ma", "Ni", "Sa" }, 0));

    layout.add (unit (ParamIDs::reverbMix, "Reverb Mix", 0.2f, pct));
    layout.add (unit (ParamIDs::reverbSize, "Reverb Size", 0.6f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::volume, 1 }, "Volume",
                                                       NormalisableRange<float> (-36.0f, 6.0f), -3.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (
                                                           [] (float v, int) { return String (v, 1) + " dB"; })));

    // taal player
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::taalOn, 1 }, "Taal Player",
                                                        StringArray { "Off", "On" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::taal, 1 }, "Taal", taalNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::taalDrum, 1 }, "Taal Drum",
                                                        StringArray { "Tabla", "Dholak" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::taalMatra, 1 }, "Matra Length",
                                                        StringArray { "1/2 note", "1/4 note", "1/8 note" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::taalSync, 1 }, "Taal Sync",
                                                        StringArray { "Follow host", "Free" }, 0));
    NormalisableRange<float> tempoRange (30.0f, 300.0f);
    tempoRange.setSkewForCentre (100.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::taalTempo, 1 }, "Taal Tempo", tempoRange, 100.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (
                                                           [] (float v, int) { return String (roundToInt (v)) + " bpm"; })));
    layout.add (unit (ParamIDs::taalLevel, "Taal Level", 0.7f, pct));
    layout.add (unit (ParamIDs::taalVariation, "Taal Variation", 0.25f, pct));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::acoustic, 2 }, "Sound Source",
                                                        StringArray { "Modelled", "Acoustic" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::lockSa, 3 }, "Lock Sa",
                                                        StringArray { "Off", "On" }, 0));
    return layout;
}

//==============================================================================
OpenSvarProcessor::OpenSvarProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "OpenSvar", createLayout())
{
    auto get = [this] (const char* id) { return state.getRawParameterValue (id); };
    p.acoustic    = get (ParamIDs::acoustic);
    p.lockSa      = get (ParamIDs::lockSa);
    p.instrument  = get (ParamIDs::instrument);
    p.tonic       = get (ParamIDs::tonic);
    p.raga        = get (ParamIDs::raga);
    p.tuning      = get (ParamIDs::tuning);
    p.tone        = get (ParamIDs::tone);
    p.decay       = get (ParamIDs::decay);
    p.character   = get (ParamIDs::character);
    p.sympathetic = get (ParamIDs::sympathetic);
    p.glide       = get (ParamIDs::glide);
    p.vibrato     = get (ParamIDs::vibrato);
    p.bendRange   = get (ParamIDs::bendRange);
    p.droneOn     = get (ParamIDs::droneOn);
    p.droneLevel  = get (ParamIDs::droneLevel);
    p.droneSpeed  = get (ParamIDs::droneSpeed);
    p.droneFirst  = get (ParamIDs::droneFirst);
    p.reverbMix   = get (ParamIDs::reverbMix);
    p.reverbSize  = get (ParamIDs::reverbSize);
    p.volume      = get (ParamIDs::volume);
    p.taalOn        = get (ParamIDs::taalOn);
    p.taal          = get (ParamIDs::taal);
    p.taalDrum      = get (ParamIDs::taalDrum);
    p.taalMatra     = get (ParamIDs::taalMatra);
    p.taalSync      = get (ParamIDs::taalSync);
    p.taalTempo     = get (ParamIDs::taalTempo);
    p.taalLevel     = get (ParamIDs::taalLevel);
    p.taalVariation = get (ParamIDs::taalVariation);
}

bool OpenSvarProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void OpenSvarProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int maxBlock = std::max (samplesPerBlock, 4096);
    engine.setParams (readParams());
    engine.prepare (sampleRate, maxBlock);
    fillCommands.store (0);
    taalFillPending.store (false);
    taalRunning.store (false);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    outputGain.reset (sampleRate, 0.05);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p.volume->load()));
    scratchL.assign (static_cast<size_t> (maxBlock), 0.0f);
    scratchR.assign (static_cast<size_t> (maxBlock), 0.0f);
}

void OpenSvarProcessor::releaseResources()
{
    taalRunning.store (false);
    taalFillPending.store (false);
    clearTaalFill();
}

svar::EngineParams OpenSvarProcessor::readParams() const
{
    svar::EngineParams e;
    e.acoustic    = p.acoustic->load() > 0.5f;
    e.instrument  = juce::roundToInt (p.instrument->load());
    e.tonic       = juce::roundToInt (p.tonic->load());
    e.raga        = juce::roundToInt (p.raga->load());
    e.just        = p.tuning->load() > 0.5f;
    e.tone        = p.tone->load();
    e.decay       = p.decay->load();
    e.character   = p.character->load();
    e.sympathetic = p.sympathetic->load();
    e.glideMs     = p.glide->load();
    e.vibrato     = p.vibrato->load();
    e.bendRange   = juce::roundToInt (p.bendRange->load());
    e.droneOn     = p.droneOn->load() > 0.5f;
    e.droneLevel  = p.droneLevel->load();
    e.droneCycle  = p.droneSpeed->load();
    e.droneFirst  = juce::roundToInt (p.droneFirst->load());

    e.taalOn        = p.taalOn->load() > 0.5f;
    e.taal          = juce::roundToInt (p.taal->load());
    e.taalDrum      = juce::roundToInt (p.taalDrum->load());
    const int matra = juce::roundToInt (p.taalMatra->load());
    e.taalMatrasPerQuarter = matra == 0 ? 0.5 : (matra == 2 ? 2.0 : 1.0);
    e.taalFollowHost = p.taalSync->load() < 0.5f;
    e.taalTempo     = p.taalTempo->load();
    e.taalLevel     = p.taalLevel->load();
    e.taalVariation = p.taalVariation->load();
    return e;
}

void OpenSvarProcessor::requestTaalFill() noexcept
{
    if (isTaalRunning())
        fillCommands.fetch_or (requestFill);
}

void OpenSvarProcessor::clearTaalFill() noexcept
{
    // Discard requests from the previous preset. A subsequent click can share the next block.
    fillCommands.store (clearFill);
}

void OpenSvarProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        engine.pitchBend (static_cast<float> (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isSustainPedalOn())
        engine.sustainPedal (true);
    else if (m.isSustainPedalOff())
        engine.sustainPedal (false);
    else if (m.isControllerOfType (1))
        engine.modWheel (static_cast<float> (m.getControllerValue()) / 127.0f);
    else if (m.isControllerOfType (80) && m.getControllerValue() == 127)
        engine.requestFillToSam();
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine.allNotesOff();
}

void OpenSvarProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    buffer.clear();

    if (numSamples == 0 || numChannels == 0)
        return;

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);
    engine.setParams (readParams());

    // host tempo and song position, so the taal player locks to the DAW's timeline
    svar::TransportInfo transport;
    // the standalone app has no song position to follow: the taal player then runs freely
    if (auto* hostPlayHead = wrapperType != wrapperType_Standalone ? getPlayHead() : nullptr)
    {
        if (const auto pos = hostPlayHead->getPosition())
        {
            const auto ppq = pos->getPpqPosition();
            const auto bpm = pos->getBpm();
            transport.valid = ppq.hasValue() && bpm.hasValue() && *bpm > 0.0;
            transport.playing = pos->getIsPlaying();
            transport.ppq = ppq.orFallback (0.0);
            transport.bpm = bpm.orFallback (120.0);
        }
    }
    engine.setTransport (transport);
    const auto commands = fillCommands.exchange (0);
    if ((commands & clearFill) != 0)
        engine.cancelTaalFill();
    if ((commands & requestFill) != 0)
        engine.requestFillToSam();

    if (static_cast<int> (scratchL.size()) < numSamples)
    {
        // should not happen (hosts respect the prepared block size), but never crash
        scratchL.resize (static_cast<size_t> (numSamples));
        scratchR.resize (static_cast<size_t> (numSamples));
    }

    float* left  = scratchL.data();
    float* right = scratchR.data();
    std::fill (left, left + numSamples, 0.0f);
    std::fill (right, right + numSamples, 0.0f);

    int position = 0;
    for (const auto metadata : midi)
    {
        const int when = juce::jlimit (0, numSamples, metadata.samplePosition);
        if (when > position)
        {
            engine.render (left + position, right + position, when - position);
            position = when;
        }
        handleMidi (metadata.getMessage());
    }
    if (position < numSamples)
        engine.render (left + position, right + position, numSamples - position);

    taalRunning.store (engine.isTaalRunning());
    taalFillPending.store (engine.isFillQueued());
    taalPosition.store (static_cast<float> (engine.getTaalPosition()));

    // reverb
    const float mix = p.reverbMix->load();
    if (mix > 0.001f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.3f + 0.65f * p.reverbSize->load();
        rp.damping = 0.45f;
        rp.wetLevel = mix * 0.6f;
        rp.dryLevel = 1.0f - 0.4f * mix;
        rp.width = 1.0f;
        reverb.setParameters (rp);
        reverb.processStereo (left, right, numSamples);
    }

    // output gain with a gentle safety limiter
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (p.volume->load()));
    auto softClip = [] (float x)
    {
        const float a = std::abs (x);
        if (a <= 0.9f)
            return x;
        return std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f), x);
    };

    float* outL = buffer.getWritePointer (0);
    float* outR = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = outputGain.getNextValue();
        if (outR != nullptr)
        {
            outL[i] = softClip (left[i] * g);
            outR[i] = softClip (right[i] * g);
        }
        else
        {
            outL[i] = softClip (0.5f * (left[i] + right[i]) * g);
        }
    }
}

//==============================================================================
int OpenSvarProcessor::getNumPrograms() { return kNumPresets; }

const juce::String OpenSvarProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, kNumPresets) ? juce::String (kPresets[index].name) : juce::String();
}

void OpenSvarProcessor::setCurrentProgram (int index)
{
    // ignore re-selection of the current program so hosts that re-send it
    // after restoring a session do not overwrite the user's settings
    if (! juce::isPositiveAndBelow (index, kNumPresets) || index == currentProgram)
        return;

    clearTaalFill();
    const bool wasAccompaniment = kPresets[currentProgram].acousticTeentaal;
    currentProgram = index;
    const auto& pr = kPresets[index];

    auto set = [this] (const char* id, float value)
    {
        if (auto* param = state.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };

    set (ParamIDs::instrument, static_cast<float> (pr.instrument));
    if (p.lockSa->load() < 0.5f)
        set (ParamIDs::tonic, static_cast<float> (pr.tonic));
    set (ParamIDs::raga, static_cast<float> (pr.raga));
    set (ParamIDs::tuning, pr.just ? 1.0f : 0.0f);
    set (ParamIDs::tone, pr.tone);
    set (ParamIDs::decay, pr.decay);
    set (ParamIDs::character, pr.character);
    set (ParamIDs::sympathetic, pr.sympathetic);
    set (ParamIDs::glide, pr.glide);
    set (ParamIDs::vibrato, pr.vibrato);
    set (ParamIDs::bendRange, static_cast<float> (pr.bendRange));
    set (ParamIDs::droneOn, pr.drone ? 1.0f : 0.0f);
    set (ParamIDs::reverbMix, pr.reverbMix);
    if (pr.acousticTeentaal)
    {
        set (ParamIDs::acoustic, 1.0f);
        set (ParamIDs::droneFirst, 0.0f);
        set (ParamIDs::droneLevel, 0.48f);
        set (ParamIDs::droneSpeed, 4.5f);
        set (ParamIDs::taal, 0.0f);
        set (ParamIDs::taalDrum, 0.0f);
        set (ParamIDs::taalMatra, 1.0f);
        set (ParamIDs::taalSync, 0.0f);
        set (ParamIDs::taalTempo, 100.0f);
        set (ParamIDs::taalLevel, 0.65f);
        set (ParamIDs::taalVariation, 0.1f);
        set (ParamIDs::taalOn, 1.0f);
    }
    else if (wasAccompaniment)
    {
        set (ParamIDs::taalOn, 0.0f);
    }
}

//==============================================================================
void OpenSvarProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    tree.setProperty ("program", currentProgram, nullptr);
    tree.setProperty ("uiScale", uiScale.load(), nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void OpenSvarProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (state.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, kNumPresets - 1, static_cast<int> (tree.getProperty ("program", 0)));
            uiScale.store (juce::jlimit (0.6f, 2.0f, static_cast<float> (tree.getProperty ("uiScale", 0.9f))));
            // Older sessions used the physical models before 0.2 and unlocked Sa before 0.3.
            for (const auto* id : { ParamIDs::acoustic, ParamIDs::lockSa })
            {
                if (! tree.getChildWithProperty ("id", id).isValid())
                {
                    juce::ValueTree parameter ("PARAM");
                    parameter.setProperty ("id", id, nullptr);
                    parameter.setProperty ("value", 0.0f, nullptr);
                    tree.appendChild (parameter, nullptr);
                }
            }
            state.replaceState (tree);
            clearTaalFill();
        }
    }
}

juce::AudioProcessorEditor* OpenSvarProcessor::createEditor()
{
    return new OpenSvarEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OpenSvarProcessor();
}
