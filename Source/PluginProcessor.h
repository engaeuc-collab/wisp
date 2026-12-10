#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "MixEffects.h"
#include "SynthEngine.h"

//==============================================================================
/** Wisp - a small 16 voice wavetable synth.

    Two wavetable oscillators with cross FM feed one filter and an ADSR. The
    filter has six shapes and can be switched off. A drawn LFO moves the
    filter cutoff. The FX rack adds up to nine effects after the voices, in
    the order you choose.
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

    //==========================================================================
    /** The LFO curve is not a parameter: it is saved in the plugin state and
        shared with the editor through these calls. */
    LfoShape getLfoShape() const;
    void setLfoShape (const LfoShape& shape);
    int getLfoShapeVersion() const noexcept { return shapeVersion.load(); }

    /** Phase of the free running LFO, for the display. */
    float getLfoPhase() const noexcept { return lfoPhase.load(); }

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

    mutable juce::SpinLock shapeLock;
    LfoShape lfoShape;
    std::atomic<int> shapeVersion { 0 };
    std::atomic<float> lfoPhase { 0.0f };
    std::atomic<double> hostBpm { 120.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WispProcessor)
};
