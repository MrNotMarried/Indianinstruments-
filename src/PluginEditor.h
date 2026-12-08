// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "PluginProcessor.h"

/** Colours and knob drawing. */
class SvarLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static inline const juce::Colour background { 0xff1c0a0e };
    static inline const juce::Colour panel      { 0xff2b1217 };
    static inline const juce::Colour saffron    { 0xfff5a524 };
    static inline const juce::Colour maroon     { 0xff8e1b2c };
    static inline const juce::Colour cream      { 0xfff6e7c8 };
    static inline const juce::Colour muted      { 0xffa48a78 };

    SvarLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
};

/** On-screen keyboard that shows sargam names, raga notes and tabla bols. */
class SargamKeyboard : public juce::MidiKeyboardComponent
{
public:
    SargamKeyboard (juce::MidiKeyboardState& s, juce::AudioProcessorValueTreeState& apvts);

protected:
    juce::String getWhiteNoteText (int midiNoteNumber) override;
    void drawWhiteNote (int midiNoteNumber, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour lineColour, juce::Colour textColour) override;
    void drawBlackNote (int midiNoteNumber, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour noteFillColour) override;

private:
    juce::String labelFor (int note) const;
    bool inRaga (int note) const;
    bool isDrum() const;
    int tonic() const;

    juce::AudioProcessorValueTreeState& state;
};

/** The cycle of the current taal: vibhags, sam/tali/khali marks, bols and the playing matra. */
class TaalDisplay : public juce::Component
{
public:
    explicit TaalDisplay (OpenSvarProcessor& p) : processor (p) {}

    void paint (juce::Graphics&) override;
    void refresh();

private:
    OpenSvarProcessor& processor;
    int lastTaal = -1, lastMatra = -2;
    bool lastOn = false, lastRunning = false;
};

/** All controls, laid out at a fixed logical size and scaled by the editor. */
class MainPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 960;
    static constexpr int kHeight = 842;

    explicit MainPanel (OpenSvarProcessor&);
    ~MainPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void setupKnob (Knob&, const char* paramId, const juce::String& name);
    void setupChoice (Choice&, const char* paramId, const juce::String& name, const juce::StringArray& items);
    void setupToggle (juce::ToggleButton&, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>&,
                      const char* paramId);
    static void placeChoice (Choice&, juce::Rectangle<int> box);
    void timerCallback() override;
    void layoutKnobRow (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs);

    OpenSvarProcessor& processor;

    Choice instrument, source, tonic, raga, tuning, droneFirst;
    Choice taal, taalDrum, taalMatra, taalSync;
    juce::TextButton credits { "Sample credits" };
    juce::ComboBox presetBox;
    juce::Label presetLabel;

    Knob tone, decay, character, sympathetic, glide, vibrato, bendRange;
    Knob droneLevel, droneSpeed, reverbMix, reverbSize, volume;
    Knob taalTempo, taalVariation, taalLevel;

    juce::ToggleButton lockSaButton { "Lock Sa" };
    juce::ToggleButton droneButton { "Tanpura drone" };
    juce::ToggleButton taalButton { "Taal player" };
    juce::TextButton fillButton { "Fill to next Sam" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lockSaAttachment, droneAttachment, taalAttachment;

    TaalDisplay taalDisplay;
    juce::Label hint;
    SargamKeyboard keyboard;

    juce::Rectangle<int> soundPanel, dronePanel, fxPanel, tuningPanel, taalPanel;
    int lastInstrument = -1, lastTonic = -1, lastRaga = -1;
    bool lastAcoustic = false;
    bool fillWasPending = false;
    int tick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};

class OpenSvarEditor : public juce::AudioProcessorEditor
{
public:
    explicit OpenSvarEditor (OpenSvarProcessor&);
    ~OpenSvarEditor() override;

    void resized() override;

private:
    OpenSvarProcessor& processor;
    SvarLookAndFeel lnf;
    MainPanel panel;
    juce::TooltipWindow tooltips { this, 650 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OpenSvarEditor)
};
