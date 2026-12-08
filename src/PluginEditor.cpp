// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"
#include "SampleCredits.h"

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
void TaalDisplay::refresh()
{
    auto& st = processor.getState();
    const int t = juce::roundToInt (st.getRawParameterValue (ParamIDs::taal)->load());
    const bool on = st.getRawParameterValue (ParamIDs::taalOn)->load() > 0.5f;
    const bool running = on && processor.isTaalRunning();
    const int matra = running ? static_cast<int> (std::floor (processor.getTaalPosition())) : -1;

    if (t != lastTaal || on != lastOn || running != lastRunning || matra != lastMatra)
    {
        lastTaal = t;
        lastOn = on;
        lastRunning = running;
        lastMatra = matra;
        repaint();
    }
}

void TaalDisplay::paint (juce::Graphics& g)
{
    const auto& t = svar::getParsedTaal (juce::jmax (0, lastTaal));
    const int n = t.length();
    const int numVibhags = static_cast<int> (t.vibhagStarts.size());
    const float gap = 0.45f; // extra space between vibhags, in cells
    const auto area = getLocalBounds().toFloat();
    const float cell = area.getWidth() / (static_cast<float> (n) + gap * static_cast<float> (numVibhags - 1));
    const float radius = juce::jmin (cell * 0.3f, 10.0f);
    const float cy = area.getY() + 24.0f;

    g.setOpacity (1.0f);
    float x = area.getX();
    for (int m = 0; m < n; ++m)
    {
        const int v = t.vibhagOf[static_cast<size_t> (m)];
        if (t.isVibhagStart (m) && m > 0)
            x += gap * cell;

        const float cx = x + cell * 0.5f;
        const bool khali = t.isKhali (m);
        const bool current = m == lastMatra;
        const float dim = lastOn ? 1.0f : 0.45f;

        if (t.isVibhagStart (m))
        {
            const auto& mark = t.markers[static_cast<size_t> (v)];
            g.setColour ((mark == "X" ? SvarLookAndFeel::saffron : SvarLookAndFeel::cream).withMultipliedAlpha (dim));
            g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
            g.drawText (mark, juce::Rectangle<float> (cx - 12.0f, area.getY(), 24.0f, 12.0f), juce::Justification::centred);
        }

        auto circle = juce::Rectangle<float> (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
        if (current)
        {
            g.setColour (SvarLookAndFeel::saffron);
            g.fillEllipse (circle.expanded (2.0f));
        }
        else if (! khali)
        {
            g.setColour (SvarLookAndFeel::maroon.withMultipliedAlpha (dim));
            g.fillEllipse (circle);
        }
        g.setColour ((m == 0 ? SvarLookAndFeel::saffron : SvarLookAndFeel::muted).withMultipliedAlpha (dim));
        g.drawEllipse (circle, m == 0 ? 2.0f : 1.0f);

        g.setColour ((current ? SvarLookAndFeel::saffron : SvarLookAndFeel::cream).withMultipliedAlpha (dim * 0.9f));
        g.setFont (juce::Font (juce::FontOptions (11.0f)).withHorizontalScale (0.85f));
        g.drawFittedText (t.bolText[static_cast<size_t> (m)],
                          juce::Rectangle<float> (x, cy + radius + 3.0f, cell, 14.0f).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);
        x += cell;
    }

    if (lastOn && ! lastRunning)
    {
        const bool free = processor.getState().getRawParameterValue (ParamIDs::taalSync)->load() > 0.5f;
        if (! free)
        {
            g.setColour (SvarLookAndFeel::panel.withAlpha (0.85f));
            g.fillRect (area);
            g.setColour (SvarLookAndFeel::cream);
            g.setFont (juce::Font (juce::FontOptions (13.0f)));
            g.drawText ("Press play in your DAW: the taal follows the song position, with sam on bar 1.",
                        area.withHeight (area.getHeight() * 0.55f), juce::Justification::centredBottom);
            g.setColour (SvarLookAndFeel::muted);
            g.setFont (juce::Font (juce::FontOptions (12.0f)));
            g.drawText ("Set Tempo to Free to play without the transport.",
                        area.withTrimmedTop (area.getHeight() * 0.55f), juce::Justification::centredTop);
        }
    }
}

//==============================================================================
MainPanel::MainPanel (OpenSvarProcessor& p)
    : processor (p), taalDisplay (p), keyboard (p.getKeyboardState(), p.getState())
{
    setupChoice (instrument, ParamIDs::instrument, "Instrument", OpenSvarProcessor::instrumentNames());
    setupChoice (source, ParamIDs::acoustic, "Sound source", { "Modelled", "Acoustic" });
    setupChoice (tonic, ParamIDs::tonic, "Sa (tonic)", OpenSvarProcessor::tonicNames());
    setupToggle (lockSaButton, lockSaAttachment, ParamIDs::lockSa);
    lockSaButton.setTooltip ("Keep the current Sa when changing presets. You can still choose a new tonic.");
    lockSaButton.setDescription (lockSaButton.getTooltip());
    setupChoice (raga, ParamIDs::raga, "Raga / scale lock", OpenSvarProcessor::ragaNames());
    setupChoice (tuning, ParamIDs::tuning, "Tuning", { "Equal (12-TET)", "Shruti (Just)" });
    setupChoice (droneFirst, ParamIDs::droneFirst, "First string", { "Pa", "Ma", "Ni", "Sa" });

    setupChoice (taal, ParamIDs::taal, "Taal", OpenSvarProcessor::taalNames());
    setupChoice (taalDrum, ParamIDs::taalDrum, "Drum", { "Tabla", "Dholak" });
    setupChoice (taalMatra, ParamIDs::taalMatra, "One matra =", { "1/2 note", "1/4 note", "1/8 note" });
    setupChoice (taalSync, ParamIDs::taalSync, "Tempo", { "Follow host", "Free" });

    credits.onClick = [this]
    {
        auto viewer = std::make_unique<juce::TextEditor>();
        viewer->setMultiLine (true);
        viewer->setReadOnly (true);
        viewer->setScrollbarsShown (true);
        viewer->setText (juce::String::fromUTF8 (svar::sampleCredits), false);
        viewer->setCaretPosition (0);
        viewer->setSize (580, 400);
        juce::DialogWindow::LaunchOptions dialog;
        dialog.content.setOwned (viewer.release());
        dialog.componentToCentreAround = this;
        dialog.dialogTitle = "OpenSvar sample credits";
        dialog.dialogBackgroundColour = SvarLookAndFeel::panel;
        dialog.escapeKeyTriggersCloseButton = true;
        dialog.useNativeTitleBar = false;
        dialog.launchAsync();
    };
    addAndMakeVisible (credits);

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
    setupKnob (taalTempo, ParamIDs::taalTempo, "Free tempo");
    setupKnob (taalVariation, ParamIDs::taalVariation, "Variation");
    setupKnob (taalLevel, ParamIDs::taalLevel, "Level");

    setupToggle (droneButton, droneAttachment, ParamIDs::droneOn);
    setupToggle (taalButton, taalAttachment, ParamIDs::taalOn);

    fillButton.setTooltip ("While the taal plays, cue a pickup into the next first beat of the cycle (sam). "
                           "To cue it from a MIDI region, set CC 80 to 127.");
    fillButton.setDescription (fillButton.getTooltip());
    fillButton.setColour (juce::TextButton::buttonColourId, SvarLookAndFeel::maroon);
    fillButton.setColour (juce::TextButton::textColourOffId, SvarLookAndFeel::cream);
    fillButton.onClick = [this] { processor.requestTaalFill(); };
    addAndMakeVisible (fillButton);
    addAndMakeVisible (taalDisplay);

    hint.setColour (juce::Label::textColourId, SvarLookAndFeel::cream.withAlpha (0.85f));
    hint.setFont (juce::Font (juce::FontOptions (13.0f)));
    hint.setJustificationType (juce::Justification::centredLeft);
    hint.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (hint);

    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (48);
    keyboard.setKeyWidth (26.0f);
    addAndMakeVisible (keyboard);

    setSize (kWidth, kHeight);
    timerCallback();
    startTimerHz (30);
}

MainPanel::~MainPanel()
{
    stopTimer();
}

void MainPanel::setupKnob (Knob& k, const char* paramId, const juce::String& name)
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

void MainPanel::setupChoice (Choice& c, const char* paramId, const juce::String& name, const juce::StringArray& items)
{
    c.box.addItemList (items, 1);
    addAndMakeVisible (c.box);

    c.label.setText (name, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, SvarLookAndFeel::muted);
    c.label.setFont (juce::Font (juce::FontOptions (12.0f)));
    addAndMakeVisible (c.label);

    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.getState(), paramId, c.box);
}

void MainPanel::setupToggle (juce::ToggleButton& b, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& a,
                             const char* paramId)
{
    addAndMakeVisible (b);
    a = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.getState(), paramId, b);
}

void MainPanel::placeChoice (Choice& c, juce::Rectangle<int> box)
{
    c.label.setBounds (box.getX(), box.getY() - 18, box.getWidth(), 16);
    c.box.setBounds (box);
}

void MainPanel::timerCallback()
{
    taalDisplay.refresh();

    const bool pending = processor.isTaalFillPending();
    const bool taalOn = processor.getState().getRawParameterValue (ParamIDs::taalOn)->load() > 0.5f;
    fillButton.setEnabled (taalOn && processor.isTaalRunning() && ! pending);
    if (pending != fillWasPending)
    {
        fillWasPending = pending;
        fillButton.setButtonText (pending ? "Fill queued" : "Fill to next Sam");
    }

    if (++tick % 3 != 0)
        return;

    auto& st = processor.getState();
    const int inst = juce::roundToInt (st.getRawParameterValue (ParamIDs::instrument)->load());
    const int t = juce::roundToInt (st.getRawParameterValue (ParamIDs::tonic)->load());
    const int r = juce::roundToInt (st.getRawParameterValue (ParamIDs::raga)->load());

    const bool acoustic = st.getRawParameterValue (ParamIDs::acoustic)->load() > 0.5f;
    if (inst != lastInstrument || acoustic != lastAcoustic)
    {
        lastAcoustic = acoustic;
        const auto i = juce::jlimit (0, svar::kNumInstruments - 1, inst);
        const auto fam = svar::familyOf (static_cast<svar::Instrument> (i));
        const auto selected = static_cast<svar::Instrument> (i);
        const bool sampledLead = acoustic && svar::AcousticMelody::supports (selected);
        character.label.setText (sampledLead ? "Colour" : svar::kCharacterNames[i], juce::dontSendNotification);
        juce::String playingHint = kHints[i];
        if (sampledLead)
        {
            switch (selected)
            {
                case svar::Instrument::Harmonium: playingHint = "Recorded harmonium keys. Hold a chord with the sustain pedal. Decay sets the release."; break;
                case svar::Instrument::Santoor: playingHint = "Hold a key for a recorded mallet roll. Release it to damp the sound."; break;
                case svar::Instrument::Tanpura: playingHint = "Play the recorded drone strings on the keyboard. Use the Tanpura drone to accompany another instrument."; break;
                case svar::Instrument::Sitar:
                case svar::Instrument::Sarod: playingHint = "Velocity sets the pluck strength. Turn up Glide and overlap notes for meend. Use the pitch wheel to bend."; break;
                default: playingHint = "Hold for a sustained note. Overlap notes for legato, use Glide for meend and the mod wheel for vibrato."; break;
            }
        }
        hint.setText (playingHint, juce::dontSendNotification);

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

    const bool free = st.getRawParameterValue (ParamIDs::taalSync)->load() > 0.5f;
    taalTempo.slider.setEnabled (free);
    taalTempo.label.setAlpha (free ? 1.0f : 0.4f);

    if (presetBox.getSelectedId() != processor.getCurrentProgram() + 1)
        presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
}

void MainPanel::paint (juce::Graphics& g)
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
    drawPanel (taalPanel, "Taal player");
    drawPanel (dronePanel, "Tanpura drone");
    drawPanel (fxPanel, "Output");
}

void MainPanel::layoutKnobRow (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs)
{
    const int w = area.getWidth() / static_cast<int> (knobs.size());
    for (auto* k : knobs)
    {
        auto cell = area.removeFromLeft (w).reduced (4, 0);
        k->label.setBounds (cell.removeFromTop (18));
        k->slider.setBounds (cell);
    }
}

void MainPanel::resized()
{
    auto bounds = getLocalBounds();
    auto header = bounds.removeFromTop (64);

    auto presetArea = header.removeFromRight (300).reduced (16, 16);
    presetLabel.setBounds (presetArea.removeFromLeft (54));
    presetBox.setBounds (presetArea);

    credits.setBounds (header.removeFromRight (122).reduced (5, 17));
    bounds.reduce (14, 8);

    tuningPanel = bounds.removeFromTop (82);
    {
        auto r = tuningPanel.reduced (12, 0).withTrimmedTop (42).withHeight (28);
        auto take = [&r] (int width) { auto c = r.removeFromLeft (width); r.removeFromLeft (14); return c; };
        placeChoice (instrument, take (160));
        placeChoice (source, take (126));
        placeChoice (tonic, take (100));
        lockSaButton.setBounds (take (80));
        placeChoice (raga, take (192));
        placeChoice (tuning, take (180));
    }

    bounds.removeFromTop (10);
    soundPanel = bounds.removeFromTop (146);
    layoutKnobRow (soundPanel.reduced (8, 0).withTrimmedTop (26).withTrimmedBottom (6),
                   { &tone, &decay, &character, &sympathetic, &glide, &vibrato, &bendRange });

    bounds.removeFromTop (10);
    taalPanel = bounds.removeFromTop (196);
    {
        auto inner = taalPanel.reduced (12, 0).withTrimmedTop (26).withTrimmedBottom (8);
        taalDisplay.setBounds (inner.removeFromBottom (58).reduced (6, 0));
        inner.removeFromBottom (4);

        layoutKnobRow (inner.removeFromRight (330), { &taalTempo, &taalVariation, &taalLevel });

        auto row1 = inner.withTrimmedTop (18).withHeight (28);
        auto row2 = row1.translated (0, 50);
        taalButton.setBounds (row1.removeFromLeft (130));
        row1.removeFromLeft (10);
        placeChoice (taal, row1.removeFromLeft (180));
        row1.removeFromLeft (14);
        placeChoice (taalDrum, row1.removeFromLeft (110));

        fillButton.setBounds (row2.removeFromLeft (130));
        row2.removeFromLeft (10);
        placeChoice (taalMatra, row2.removeFromLeft (180));
        row2.removeFromLeft (14);
        placeChoice (taalSync, row2.removeFromLeft (110));
    }

    bounds.removeFromTop (10);
    auto row = bounds.removeFromTop (146);
    dronePanel = row.removeFromLeft (row.getWidth() / 2 - 5);
    row.removeFromLeft (10);
    fxPanel = row;

    {
        auto r = dronePanel.reduced (12, 0).withTrimmedTop (28).withTrimmedBottom (6);
        auto left = r.removeFromLeft (150);
        droneButton.setBounds (left.removeFromTop (30));
        left.removeFromTop (12);
        droneFirst.label.setBounds (left.removeFromTop (16));
        droneFirst.box.setBounds (left.removeFromTop (26).withWidth (110));
        layoutKnobRow (r, { &droneLevel, &droneSpeed });
    }
    layoutKnobRow (fxPanel.reduced (8, 0).withTrimmedTop (26).withTrimmedBottom (6), { &reverbMix, &reverbSize, &volume });

    bounds.removeFromTop (6);
    hint.setBounds (bounds.removeFromTop (36));
    bounds.removeFromTop (4);
    keyboard.setBounds (bounds);
}

//==============================================================================
OpenSvarEditor::OpenSvarEditor (OpenSvarProcessor& p)
    : juce::AudioProcessorEditor (p), processor (p), panel (p)
{
    // read before setResizeLimits(), which resizes (and so stores a scale) immediately
    const float scale = juce::jlimit (0.6f, 2.0f, processor.getUiScale());

    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    // resizable at a fixed aspect ratio; the panel is scaled, not re-laid out
    const double ratio = static_cast<double> (MainPanel::kWidth) / MainPanel::kHeight;
    setResizable (true, true);
    setResizeLimits (MainPanel::kWidth * 6 / 10, MainPanel::kHeight * 6 / 10,
                     MainPanel::kWidth * 2, MainPanel::kHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (ratio);

    setSize (juce::roundToInt (MainPanel::kWidth * scale), juce::roundToInt (MainPanel::kHeight * scale));
}

OpenSvarEditor::~OpenSvarEditor()
{
    setLookAndFeel (nullptr);
}

void OpenSvarEditor::resized()
{
    const float scale = static_cast<float> (getWidth()) / static_cast<float> (MainPanel::kWidth);
    panel.setTransform (juce::AffineTransform::scale (scale));
    panel.setBounds (0, 0, MainPanel::kWidth, MainPanel::kHeight);
    processor.setUiScale (scale);
}
