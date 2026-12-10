#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
    const auto backgroundColour = juce::Colour (0xff15171c);
    const auto panelColour      = juce::Colour (0xff1e222a);
    const auto accentColour     = juce::Colour (0xff5ad1c0);
    const auto secondColour     = juce::Colour (0xffd8a15a);
    const auto textColour       = juce::Colour (0xffe9edf1);
    const auto dimTextColour    = juce::Colour (0xff8993a0);

    const char* knobIds[]      = { "shape", "cutoff", "resonance", "unison", "detune", "spread",
                                   "volume", "attack", "decay", "sustain", "release",
                                   "filterAmount", "filterAttack", "filterDecay",
                                   "filterSustain", "filterRelease" };
    const char* knobNames[]    = { "SHAPE", "CUTOFF", "RESO", "UNISON", "DETUNE", "SPREAD",
                                   "VOLUME", "ATTACK", "DECAY", "SUSTAIN", "RELEASE",
                                   "ENV AMT", "F.ATK", "F.DEC", "F.SUS", "F.REL" };
}

//==============================================================================
KnobLookAndFeel::KnobLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, textColour);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, dimTextColour);
}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float rotaryStartAngle,
                                        float rotaryEndAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float centreX = bounds.getCentreX();
    const float centreY = bounds.getCentreY();
    const float arcRadius = radius - 3.0f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    juce::Path track;
    track.addCentredArc (centreX, centreY, arcRadius, arcRadius, 0.0f,
                         rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (juce::Colour (0xff2b313a));
    g.strokePath (track, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    if (sliderPos > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (centreX, centreY, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle, angle, true);
        g.setColour (accentColour);
        g.strokePath (value, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    const float bodyRadius = arcRadius - 12.0f;

    if (bodyRadius > 2.0f)
    {
        juce::ColourGradient gradient (juce::Colour (0xff343b46), centreX, centreY - bodyRadius,
                                       juce::Colour (0xff20252d), centreX, centreY + bodyRadius, false);
        g.setGradientFill (gradient);
        g.fillEllipse (centreX - bodyRadius, centreY - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.5f, -bodyRadius + 4.0f, 3.0f, bodyRadius * 0.55f, 1.5f);
        g.setColour (accentColour);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centreX, centreY));
    }
}

//==============================================================================
WaveDisplay::WaveDisplay (WispProcessor& p)
    : processor (p)
{
    startTimerHz (30);
}

void WaveDisplay::timerCallback()
{
    const float shape = processor.getShapePosition();

    if (std::abs (shape - lastShape) > 0.0005f)
    {
        lastShape = shape;
        repaint();
    }
}

void WaveDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    g.setColour (juce::Colour (0xff12151a));
    g.fillRoundedRectangle (area, 8.0f);

    // Grid.
    g.setColour (juce::Colour (0xff242a33));

    for (int i = 1; i < 4; ++i)
    {
        const float y = area.getY() + area.getHeight() * (float) i / 4.0f;
        g.fillRect (area.getX() + 10.0f, y, area.getWidth() - 20.0f, 1.0f);
    }

    const float centreY = area.getCentreY();
    const float halfHeight = area.getHeight() * 0.40f;
    const auto& table = processor.getWavetable();
    const float framePosition = processor.getShapePosition();

    juce::Path wave;
    constexpr int steps = 400;

    for (int i = 0; i <= steps; ++i)
    {
        const float phase = (float) i / (float) steps;
        const float value = table.displaySample (framePosition, phase);
        const float x = area.getX() + 10.0f + phase * (area.getWidth() - 20.0f);
        const float y = centreY - value * halfHeight;

        if (i == 0)
            wave.startNewSubPath (x, y);
        else
            wave.lineTo (x, y);
    }

    g.setColour (accentColour.withAlpha (0.25f));
    g.strokePath (wave, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
    g.setColour (accentColour);
    g.strokePath (wave, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
}

//==============================================================================
WispEditor::WispEditor (WispProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      waveDisplay (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&knobLookAndFeel);

    title.setText ("WISP", juce::dontSendNotification);
    title.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    title.setColour (juce::Label::textColourId, textColour);
    title.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (title);

    subtitle.setText ("wavetable synth  |  16 voices", juce::dontSendNotification);
    subtitle.setFont (juce::Font (juce::FontOptions (12.0f)));
    subtitle.setColour (juce::Label::textColourId, dimTextColour);
    subtitle.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (subtitle);

    addAndMakeVisible (waveDisplay);

    for (int i = 0; i < numKnobs; ++i)
    {
        auto& knob = knobs[i];

        knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 92, 18);
        knob.slider.setPopupDisplayEnabled (true, false, this);
        addAndMakeVisible (knob.slider);

        knob.label.setText (knobNames[i], juce::dontSendNotification);
        knob.label.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        knob.label.setColour (juce::Label::textColourId,
                              i < 6 ? dimTextColour : (i < 11 ? secondColour : accentColour));
        knob.label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (knob.label);

        knob.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.apvts, knobIds[i], knob.slider);
    }

    keyboard.setAvailableRange (24, 108);
    keyboard.setKeyWidth (20.0f);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffdfe5ea));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff232830));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff12151a));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accentColour.withAlpha (0.65f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accentColour.withAlpha (0.25f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colour (0x40000000));
    addAndMakeVisible (keyboard);

    setSize (760, 640);
    setResizable (true, true);
    setResizeLimits (640, 580, 1300, 900);
}

WispEditor::~WispEditor()
{
    setLookAndFeel (nullptr);
}

//==============================================================================
void WispEditor::paint (juce::Graphics& g)
{
    g.fillAll (backgroundColour);

    auto body = getLocalBounds().toFloat().reduced (8.0f);
    g.setColour (panelColour);
    g.fillRoundedRectangle (body, 10.0f);
    g.setColour (juce::Colour (0xff2a313b));
    g.drawRoundedRectangle (body, 10.0f, 1.0f);

    g.setColour (accentColour.withAlpha (0.30f));
    g.fillRect (body.getX() + 16.0f, body.getY() + 46.0f, body.getWidth() - 32.0f, 1.0f);
}

//==============================================================================
void WispEditor::layoutKnobRow (juce::Rectangle<int> row, int firstKnob, int count)
{
    const int cellWidth = row.getWidth() / count;

    for (int i = 0; i < count; ++i)
    {
        auto cell = (i == count - 1) ? row : row.removeFromLeft (cellWidth);
        knobs[firstKnob + i].label.setBounds (cell.removeFromBottom (14));
        knobs[firstKnob + i].slider.setBounds (cell);
    }
}

void WispEditor::resized()
{
    auto area = getLocalBounds().reduced (20);

    auto header = area.removeFromTop (46);
    title.setBounds (header.removeFromLeft (200));
    subtitle.setBounds (header);
    area.removeFromTop (6);

    const int waveHeight = juce::jlimit (70, 200, juce::roundToInt (getHeight() * 0.24f));
    waveDisplay.setBounds (area.removeFromTop (waveHeight));
    area.removeFromTop (10);

    const int keyboardHeight = juce::jlimit (52, 90, juce::roundToInt (getHeight() * 0.14f));
    keyboard.setBounds (area.removeFromBottom (keyboardHeight));
    area.removeFromBottom (10);

    const int rowHeight = area.getHeight() / 3;
    layoutKnobRow (area.removeFromTop (rowHeight), 0, 6);    // oscillator, filter, unison
    layoutKnobRow (area.removeFromTop (rowHeight), 6, 5);    // volume and volume envelope
    layoutKnobRow (area, 11, 5);                             // filter envelope
}
