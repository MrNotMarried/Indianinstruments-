// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "dsp/Engine.h"

namespace ParamIDs
{
    inline constexpr auto instrument  = "instrument";
    inline constexpr auto tonic       = "tonic";
    inline constexpr auto raga        = "raga";
    inline constexpr auto tuning      = "tuning";
    inline constexpr auto tone        = "tone";
    inline constexpr auto decay       = "decay";
    inline constexpr auto character   = "character";
    inline constexpr auto sympathetic = "sympathetic";
    inline constexpr auto glide       = "glide";
    inline constexpr auto vibrato     = "vibrato";
    inline constexpr auto bendRange   = "bendRange";
    inline constexpr auto droneOn     = "droneOn";
    inline constexpr auto droneLevel  = "droneLevel";
    inline constexpr auto droneSpeed  = "droneSpeed";
    inline constexpr auto droneFirst  = "droneFirst";
    inline constexpr auto reverbMix   = "reverbMix";
    inline constexpr auto reverbSize  = "reverbSize";
    inline constexpr auto volume      = "volume";
}

class OpenSvarProcessor : public juce::AudioProcessor
{
public:
    OpenSvarProcessor();
    ~OpenSvarProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getState() noexcept { return state; }
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    static juce::StringArray instrumentNames();
    static juce::StringArray tonicNames();
    static juce::StringArray ragaNames();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    svar::EngineParams readParams() const;
    void handleMidi (const juce::MidiMessage& m);

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboardState;

    svar::Engine engine;
    juce::Reverb reverb;
    juce::SmoothedValue<float> outputGain;
    std::vector<float> scratchL, scratchR;
    int currentProgram = 0;

    struct Cached
    {
        std::atomic<float>* instrument = nullptr, *tonic = nullptr, *raga = nullptr, *tuning = nullptr;
        std::atomic<float>* tone = nullptr, *decay = nullptr, *character = nullptr, *sympathetic = nullptr;
        std::atomic<float>* glide = nullptr, *vibrato = nullptr, *bendRange = nullptr;
        std::atomic<float>* droneOn = nullptr, *droneLevel = nullptr, *droneSpeed = nullptr, *droneFirst = nullptr;
        std::atomic<float>* reverbMix = nullptr, *reverbSize = nullptr, *volume = nullptr;
    } p;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OpenSvarProcessor)
};
