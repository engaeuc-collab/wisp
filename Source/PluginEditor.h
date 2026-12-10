#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

//==============================================================================
class WispProcessor;

/** A knob plus its name label. */
struct KnobWithLabel
{
    juce::Slider slider;
    juce::Label  label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
/** Flat rotary knob, drawn with code so the repo needs no image files. */
class KnobLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    KnobLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;
};

//==============================================================================
/** Draws the current wavetable frame. It follows the Shape knob. */
class WaveDisplay final : public juce::Component,
                          private juce::Timer
{
public:
    explicit WaveDisplay (WispProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    WispProcessor& processor;
    float lastShape = -1.0f;
};

//==============================================================================
class WispEditor final : public juce::AudioProcessorEditor
{
public:
    explicit WispEditor (WispProcessor&);
    ~WispEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void layoutKnobRow (juce::Rectangle<int> row, int firstKnob, int count);

    static constexpr int numKnobs = 16;

    WispProcessor& processor;
    KnobLookAndFeel knobLookAndFeel;

    juce::Label title, subtitle;
    WaveDisplay waveDisplay;
    KnobWithLabel knobs[numKnobs];
    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WispEditor)
};
