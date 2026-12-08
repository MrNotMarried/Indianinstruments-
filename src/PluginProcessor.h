// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "dsp/Engine.h"

namespace ParamIDs
{
    inline constexpr auto instrument  = "instrument";
    inline constexpr auto acoustic    = "acoustic";
    inline constexpr auto tonic       = "tonic";
    inline constexpr auto lockSa      = "lockSa";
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

    inline constexpr auto taalOn        = "taalOn";
    inline constexpr auto taal          = "taal";
    inline constexpr auto taalDrum      = "taalDrum";
    inline constexpr auto taalMatra     = "taalMatra";
    inline constexpr auto taalSync      = "taalSync";
    inline constexpr auto taalTempo     = "taalTempo";
    inline constexpr auto taalLevel     = "taalLevel";
    inline constexpr auto taalVariation = "taalVariation";
}

class OpenSvarProcessor : public juce::AudioProcessor
{
public:
    OpenSvarProcessor();
    ~OpenSvarProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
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
    static juce::StringArray taalNames();

    /** For the editor's beat display (written by the audio thread). */
    bool isTaalRunning() const noexcept { return taalRunning.load(); }
    float getTaalPosition() const noexcept { return taalPosition.load(); }
    void requestTaalFill() noexcept;
    bool isTaalFillPending() const noexcept { return taalFillPending.load(); }

    /** Editor size, remembered with the session. */
    float getUiScale() const noexcept { return uiScale.load(); }
    void setUiScale (float s) noexcept { uiScale.store (s); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    svar::EngineParams readParams() const;
    void handleMidi (const juce::MidiMessage& m);
    void clearTaalFill() noexcept;

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboardState;

    svar::Engine engine;
    juce::Reverb reverb;
    juce::SmoothedValue<float> outputGain;
    std::vector<float> scratchL, scratchR;
    int currentProgram = 0;

    struct Cached
    {
        std::atomic<float>* acoustic = nullptr;
        std::atomic<float>* lockSa = nullptr;
        std::atomic<float>* instrument = nullptr, *tonic = nullptr, *raga = nullptr, *tuning = nullptr;
        std::atomic<float>* tone = nullptr, *decay = nullptr, *character = nullptr, *sympathetic = nullptr;
        std::atomic<float>* glide = nullptr, *vibrato = nullptr, *bendRange = nullptr;
        std::atomic<float>* droneOn = nullptr, *droneLevel = nullptr, *droneSpeed = nullptr, *droneFirst = nullptr;
        std::atomic<float>* reverbMix = nullptr, *reverbSize = nullptr, *volume = nullptr;
        std::atomic<float>* taalOn = nullptr, *taal = nullptr, *taalDrum = nullptr, *taalMatra = nullptr;
        std::atomic<float>* taalSync = nullptr, *taalTempo = nullptr, *taalLevel = nullptr, *taalVariation = nullptr;
    } p;

    std::atomic<bool> taalRunning { false };
    enum FillCommand : unsigned { requestFill = 1, clearFill = 2 };
    std::atomic<unsigned> fillCommands { 0 };
    std::atomic<bool> taalFillPending { false };
    std::atomic<float> taalPosition { 0.0f };
    std::atomic<float> uiScale { 0.9f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OpenSvarProcessor)
};
