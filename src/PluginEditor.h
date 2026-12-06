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

class OpenSvarEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OpenSvarEditor (OpenSvarProcessor&);
    ~OpenSvarEditor() override;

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
    void timerCallback() override;
    void layoutKnobRow (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs);

    OpenSvarProcessor& processor;
    SvarLookAndFeel lnf;

    Choice instrument, tonic, raga, tuning, droneFirst;
    juce::ComboBox presetBox;
    juce::Label presetLabel;

    Knob tone, decay, character, sympathetic, glide, vibrato, bendRange;
    Knob droneLevel, droneSpeed, reverbMix, reverbSize, volume;

    juce::ToggleButton droneButton { "Tanpura drone" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> droneAttachment;

    juce::Label hint;
    SargamKeyboard keyboard;

    juce::Rectangle<int> soundPanel, dronePanel, fxPanel, tuningPanel;
    int lastInstrument = -1, lastTonic = -1, lastRaga = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OpenSvarEditor)
};
