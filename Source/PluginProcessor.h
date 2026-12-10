#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "MixEffects.h"
#include "SynthEngine.h"

//==============================================================================
/** Wisp - a small 16 voice wavetable synth.

    Two wavetable oscillators with cross FM feed one low pass filter and an
    ADSR. A second ADSR moves the filter cutoff. The MIX section adds nine
    effects after the voices.
*/
class WispProcessor final : public juce::AudioProcessor
{
public:
    //==========================================================================
    WispProcessor();
    ~WispProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==========================================================================
    const juce::String getName() const override { return "Wisp"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    //==========================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    const WavetableData& getWavetable() const noexcept { return engine.getWavetable(); }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

private:
    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    SynthParams readSynthParams() const;
    FxParams readFxParams() const;
    static float softLimit (float sample) noexcept;

    SynthEngine engine;
    MixEffects effects;
    juce::SmoothedValue<float> masterGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WispProcessor)
};
