// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"

namespace
{
    const char* const kHints[] = {
        "Sitar: velocity sets pluck strength. Character = jawari buzz. Glide > 0 makes it monophonic: "
        "hold a note and play another for meend. Pitch bend = meend, mod wheel = gamak.",
        "Sarod: fretless and metallic. Set Glide for slides between legato notes. Mod wheel adds gamak.",
        "Santoor: hammered strings that keep ringing. Repeat a key quickly for tremolo. Character = course detune.",
        "Tanpura: play it yourself, or turn on the Tanpura drone below to accompany any instrument.",
        "Tabla (any octave):  C Ge  C# Ke  D Ghe~  D# Tit  E Na  F Tin  F# Te  G Tun  G# Ta  A Dha  A# Dhin  B Ra.  "
        "The dayan is tuned to Sa; mod wheel / pitch bend presses the bayan.",
        "Dholak (any octave):  C Ge  C# Ke  D Ghe~  D# Tit  E Na  F Tin  F# Te  G Tun  G# Ta  A Dha  A# Dhin  B Ra.  "
        "Mod wheel / pitch bend raises the bass head.",
        "Bansuri: monophonic. Character = breath. Overlap notes for legato; Glide sets the meend time. "
        "Vibrato fades in on long notes; mod wheel adds more.",
        "Shehnai: monophonic double reed. Character = reed buzz. Overlap notes for legato with Glide.",
        "Harmonium: Character = beating between the reed banks; sustain pedal supported.",
    };
}

//==============================================================================
SvarLookAndFeel::SvarLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::Label::textColourId, cream);
    setColour (juce::Slider::textBoxTextColourId, cream);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, saffron);
    setColour (juce::ComboBox::backgroundColourId, panel.brighter (0.15f));
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::ComboBox::outlineColourId, maroon);
    setColour (juce::ComboBox::arrowColourId, saffron);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, maroon);
    setColour (juce::ToggleButton::textColourId, cream);
    setColour (juce::ToggleButton::tickColourId, saffron);
    setColour (juce::ToggleButton::tickDisabledColourId, muted);
}

void SvarLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                        float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = juce::jmax (3.0f, radius * 0.16f);
    const float arcR = radius - lineW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool enabled = slider.isEnabled();

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (panel.brighter (0.25f));
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (enabled ? saffron : muted);
    g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float knobR = arcR - lineW * 1.2f;
    g.setColour (enabled ? maroon : panel.brighter (0.1f));
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-lineW * 0.35f, -knobR, lineW * 0.7f, knobR * 0.6f, lineW * 0.3f);
    g.setColour (enabled ? cream : muted);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

//==============================================================================
SargamKeyboard::SargamKeyboard (juce::MidiKeyboardState& s, juce::AudioProcessorValueTreeState& apvts)
    : juce::MidiKeyboardComponent (s, juce::MidiKeyboardComponent::horizontalKeyboard), state (apvts)
{
    setColour (keyDownOverlayColourId, SvarLookAndFeel::saffron.withAlpha (0.75f));
    setColour (mouseOverKeyOverlayColourId, SvarLookAndFeel::saffron.withAlpha (0.25f));
    setColour (whiteNoteColourId, juce::Colour (0xfffbf3e4));
    setColour (blackNoteColourId, juce::Colour (0xff2a1a18));
    setColour (keySeparatorLineColourId, juce::Colour (0x66000000));
    setColour (upDownButtonBackgroundColourId, SvarLookAndFeel::panel);
    setColour (upDownButtonArrowColourId, SvarLookAndFeel::saffron);
}

bool SargamKeyboard::isDrum() const
{
    const int inst = juce::roundToInt (state.getRawParameterValue (ParamIDs::instrument)->load());
    return svar::familyOf (static_cast<svar::Instrument> (inst)) == svar::Family::Drum;
}

int SargamKeyboard::tonic() const
{
    return juce::roundToInt (state.getRawParameterValue (ParamIDs::tonic)->load());
}

bool SargamKeyboard::inRaga (int note) const
{
    const int ragaIndex = juce::jlimit (0, svar::kNumRagas - 1,
                                        juce::roundToInt (state.getRawParameterValue (ParamIDs::raga)->load()));
    return ((static_cast<unsigned> (svar::kRagas[ragaIndex].mask)
             >> static_cast<unsigned> (svar::degreeOf (note, tonic()))) & 1u) != 0;
}

juce::String SargamKeyboard::labelFor (int note) const
{
    if (isDrum())
        return svar::getBol (svar::DrumKind::Tabla, note).name;
    return svar::kSargamShort[svar::degreeOf (note, tonic())];
}

juce::String SargamKeyboard::getWhiteNoteText (int)
{
    return {}; // drawn in drawWhiteNote
}

void SargamKeyboard::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                                    juce::Colour lineColour, juce::Colour textColour)
{
    const bool drum = isDrum();
    const bool allowed = drum || inRaga (note);

    if (! allowed)
    {
        g.setColour (juce::Colour (0xffd9cfc0));
        g.fillRect (area);
    }

    juce::MidiKeyboardComponent::drawWhiteNote (note, g, area, isDown, isOver, lineColour, textColour);

    const bool isSa = ! drum && svar::degreeOf (note, tonic()) == 0;
    auto textArea = area.withTrimmedBottom (4.0f).removeFromBottom (16.0f);

    if (isSa)
    {
        g.setColour (SvarLookAndFeel::maroon);
        g.fillRoundedRectangle (textArea.reduced (2.0f, 0.0f), 3.0f);
    }

    g.setColour (isSa ? SvarLookAndFeel::cream : (allowed ? juce::Colour (0xff3a1d16) : juce::Colour (0xff9a8c7c)));
    g.setFont (juce::Font (juce::FontOptions (drum ? 10.0f : 12.0f, juce::Font::bold)));
    g.drawText (labelFor (note), textArea, juce::Justification::centred, false);

    if (! drum && note % 12 == 0)
    {
        g.setColour (juce::Colour (0xff8a7a6a));
        g.setFont (juce::Font (juce::FontOptions (9.0f)));
        g.drawText ("C" + juce::String (note / 12 - 1), area.withTrimmedBottom (22.0f).removeFromBottom (12.0f),
                    juce::Justification::centred, false);
    }
}

void SargamKeyboard::drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                                    juce::Colour noteFillColour)
{
    const bool drum = isDrum();
    const bool allowed = drum || inRaga (note);
    juce::MidiKeyboardComponent::drawBlackNote (note, g, area, isDown, isOver,
                                                allowed ? noteFillColour : juce::Colour (0xff6b5a55));

    const bool isSa = ! drum && svar::degreeOf (note, tonic()) == 0;
    auto textArea = area.withTrimmedBottom (3.0f).removeFromBottom (14.0f);
    if (isSa)
    {
        g.setColour (SvarLookAndFeel::maroon);
        g.fillRoundedRectangle (textArea.reduced (1.0f, 0.0f), 3.0f);
    }
    g.setColour (allowed ? SvarLookAndFeel::saffron : juce::Colour (0xffb0a094));
    g.setFont (juce::Font (juce::FontOptions (drum ? 8.5f : 11.0f, juce::Font::bold)));
    g.drawText (labelFor (note), textArea, juce::Justification::centred, false);
}

//==============================================================================
OpenSvarEditor::OpenSvarEditor (OpenSvarProcessor& p)
    : juce::AudioProcessorEditor (p), processor (p), keyboard (p.getKeyboardState(), p.getState())
{
    setLookAndFeel (&lnf);

    setupChoice (instrument, ParamIDs::instrument, "Instrument", OpenSvarProcessor::instrumentNames());
    setupChoice (tonic, ParamIDs::tonic, "Sa (tonic)", OpenSvarProcessor::tonicNames());
    setupChoice (raga, ParamIDs::raga, "Raga / scale lock", OpenSvarProcessor::ragaNames());
    setupChoice (tuning, ParamIDs::tuning, "Tuning", { "Equal (12-TET)", "Shruti (Just)" });
    setupChoice (droneFirst, ParamIDs::droneFirst, "First string", { "Pa", "Ma", "Ni", "Sa" });

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, SvarLookAndFeel::muted);
    addAndMakeVisible (presetLabel);
    for (int i = 0; i < processor.getNumPrograms(); ++i)
        presetBox.addItem (processor.getProgramName (i), i + 1);
    presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int index = presetBox.getSelectedId() - 1;
        if (index >= 0)
            processor.setCurrentProgram (index);
    };
    addAndMakeVisible (presetBox);

    setupKnob (tone, ParamIDs::tone, "Tone");
    setupKnob (decay, ParamIDs::decay, "Decay");
    setupKnob (character, ParamIDs::character, "Character");
    setupKnob (sympathetic, ParamIDs::sympathetic, "Sympathetic");
    setupKnob (glide, ParamIDs::glide, "Glide (meend)");
    setupKnob (vibrato, ParamIDs::vibrato, "Vibrato");
    setupKnob (bendRange, ParamIDs::bendRange, "Bend range");
    setupKnob (droneLevel, ParamIDs::droneLevel, "Level");
    setupKnob (droneSpeed, ParamIDs::droneSpeed, "Cycle");
    setupKnob (reverbMix, ParamIDs::reverbMix, "Reverb");
    setupKnob (reverbSize, ParamIDs::reverbSize, "Room");
    setupKnob (volume, ParamIDs::volume, "Volume");

    addAndMakeVisible (droneButton);
    droneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getState(), ParamIDs::droneOn, droneButton);

    hint.setColour (juce::Label::textColourId, SvarLookAndFeel::cream.withAlpha (0.85f));
    hint.setFont (juce::Font (juce::FontOptions (13.0f)));
    hint.setJustificationType (juce::Justification::centredLeft);
    hint.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (hint);

    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (48);
    keyboard.setKeyWidth (26.0f);
    addAndMakeVisible (keyboard);

    setSize (960, 660);
    timerCallback();
    startTimerHz (12);
}

OpenSvarEditor::~OpenSvarEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void OpenSvarEditor::setupKnob (Knob& k, const char* paramId, const juce::String& name)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
    k.slider.setPopupDisplayEnabled (false, false, nullptr);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    k.slider.setColour (juce::Slider::textBoxTextColourId, SvarLookAndFeel::cream);
    addAndMakeVisible (k.slider);

    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.getState(), paramId, k.slider);
}

void OpenSvarEditor::setupChoice (Choice& c, const char* paramId, const juce::String& name, const juce::StringArray& items)
{
    c.box.addItemList (items, 1);
    addAndMakeVisible (c.box);

    c.label.setText (name, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, SvarLookAndFeel::muted);
    c.label.setFont (juce::Font (juce::FontOptions (12.0f)));
    addAndMakeVisible (c.label);

    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.getState(), paramId, c.box);
}

void OpenSvarEditor::timerCallback()
{
    auto& st = processor.getState();
    const int inst = juce::roundToInt (st.getRawParameterValue (ParamIDs::instrument)->load());
    const int t = juce::roundToInt (st.getRawParameterValue (ParamIDs::tonic)->load());
    const int r = juce::roundToInt (st.getRawParameterValue (ParamIDs::raga)->load());

    if (inst != lastInstrument)
    {
        const auto i = juce::jlimit (0, svar::kNumInstruments - 1, inst);
        const auto fam = svar::familyOf (static_cast<svar::Instrument> (i));
        character.label.setText (svar::kCharacterNames[i], juce::dontSendNotification);
        hint.setText (kHints[i], juce::dontSendNotification);

        sympathetic.slider.setEnabled (fam == svar::Family::Pluck && i != static_cast<int> (svar::Instrument::Tanpura));
        glide.slider.setEnabled (fam == svar::Family::Wind || i == static_cast<int> (svar::Instrument::Sitar)
                                 || i == static_cast<int> (svar::Instrument::Sarod));
        vibrato.slider.setEnabled (fam == svar::Family::Wind || fam == svar::Family::Pluck);
        raga.box.setEnabled (fam != svar::Family::Drum);
        tuning.box.setEnabled (fam != svar::Family::Drum);
        for (auto* k : { &sympathetic, &glide, &vibrato })
            k->label.setAlpha (k->slider.isEnabled() ? 1.0f : 0.4f);
        for (auto* c : { &raga, &tuning })
            c->label.setAlpha (c->box.isEnabled() ? 1.0f : 0.4f);
    }

    if (inst != lastInstrument || t != lastTonic || r != lastRaga)
    {
        lastInstrument = inst;
        lastTonic = t;
        lastRaga = r;
        keyboard.repaint();
    }

    if (presetBox.getSelectedId() != processor.getCurrentProgram() + 1)
        presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
}

void OpenSvarEditor::paint (juce::Graphics& g)
{
    g.fillAll (SvarLookAndFeel::background);

    // header
    auto header = getLocalBounds().removeFromTop (64).toFloat();
    juce::ColourGradient grad (SvarLookAndFeel::maroon, header.getX(), header.getY(),
                               SvarLookAndFeel::background, header.getRight(), header.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRect (header);

    g.setColour (SvarLookAndFeel::saffron);
    g.setFont (juce::Font (juce::FontOptions (30.0f, juce::Font::bold)));
    g.drawText ("OpenSvar", 22, 8, 220, 36, juce::Justification::centredLeft, false);
    g.setColour (SvarLookAndFeel::cream.withAlpha (0.8f));
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.drawText (juce::String::fromUTF8 ("open-source Indian instruments \xc2\xb7 v") + JucePlugin_VersionString,
                24, 40, 320, 18, juce::Justification::centredLeft, false);

    auto drawPanel = [&g] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (SvarLookAndFeel::panel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (SvarLookAndFeel::maroon.withAlpha (0.8f));
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);
        g.setColour (SvarLookAndFeel::saffron);
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.drawText (title.toUpperCase(), r.getX() + 12, r.getY() + 6, 300, 16, juce::Justification::centredLeft, false);
    };

    drawPanel (tuningPanel, "Instrument & raga");
    drawPanel (soundPanel, "Sound");
    drawPanel (dronePanel, "Tanpura drone");
    drawPanel (fxPanel, "Output");
}

void OpenSvarEditor::layoutKnobRow (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs)
{
    const int w = area.getWidth() / static_cast<int> (knobs.size());
    for (auto* k : knobs)
    {
        auto cell = area.removeFromLeft (w).reduced (4, 0);
        k->label.setBounds (cell.removeFromTop (18));
        k->slider.setBounds (cell);
    }
}

void OpenSvarEditor::resized()
{
    auto bounds = getLocalBounds();
    auto header = bounds.removeFromTop (64);

    auto presetArea = header.removeFromRight (300).reduced (16, 16);
    presetLabel.setBounds (presetArea.removeFromLeft (54));
    presetBox.setBounds (presetArea);

    bounds.reduce (14, 8);

    tuningPanel = bounds.removeFromTop (82);
    {
        auto r = tuningPanel.reduced (12, 0).withTrimmedTop (26).withTrimmedBottom (10);
        auto place = [&r] (Choice& c, int width)
        {
            auto cell = r.removeFromLeft (width);
            r.removeFromLeft (14);
            c.label.setBounds (cell.getX(), cell.getY() - 18, cell.getWidth(), 16);
            c.box.setBounds (cell);
        };
        r.setY (r.getY() + 16);
        r.setHeight (28);
        place (instrument, 220);
        place (tonic, 110);
        place (raga, 250);
        place (tuning, 180);
    }

    bounds.removeFromTop (10);
    soundPanel = bounds.removeFromTop (150);
    layoutKnobRow (soundPanel.reduced (8, 0).withTrimmedTop (26).withTrimmedBottom (8),
                   { &tone, &decay, &character, &sympathetic, &glide, &vibrato, &bendRange });

    bounds.removeFromTop (10);
    auto row = bounds.removeFromTop (150);
    dronePanel = row.removeFromLeft (row.getWidth() / 2 - 5);
    row.removeFromLeft (10);
    fxPanel = row;

    {
        auto r = dronePanel.reduced (12, 0).withTrimmedTop (28).withTrimmedBottom (8);
        auto left = r.removeFromLeft (150);
        droneButton.setBounds (left.removeFromTop (30));
        left.removeFromTop (14);
        droneFirst.label.setBounds (left.removeFromTop (16));
        droneFirst.box.setBounds (left.removeFromTop (26).withWidth (110));
        layoutKnobRow (r, { &droneLevel, &droneSpeed });
    }
    layoutKnobRow (fxPanel.reduced (8, 0).withTrimmedTop (26).withTrimmedBottom (8), { &reverbMix, &reverbSize, &volume });

    bounds.removeFromTop (6);
    hint.setBounds (bounds.removeFromTop (40));
    bounds.removeFromTop (4);
    keyboard.setBounds (bounds);
}
