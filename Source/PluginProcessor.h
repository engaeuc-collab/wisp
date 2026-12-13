#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Arpeggiator.h"
#include "MixEffects.h"
#include "SynthEngine.h"

//==============================================================================
/** Wisp - a small 16 voice wavetable synth.

    Two wavetable oscillators with cross FM, a sub and a noise source feed one
    filter and an ADSR. The filter has six shapes, drive and keytrack, and can
    be switched off. A drawn LFO moves the filter cutoff. The wavetable can be
    built in or loaded from a WAV file. The FX rack adds up to twelve effects
    after the voices, in the order you choose.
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
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    /** The LFO curve is not a parameter: it is saved in the plugin state and
        shared with the editor through these calls. */
    LfoShape getLfoShape() const;
    void setLfoShape (const LfoShape& shape);
    int getLfoShapeVersion() const noexcept { return shapeVersion.load(); }

    /** Phase of the free running LFO, for the display. */
    float getLfoPhase() const noexcept { return lfoPhase.load(); }

    /** Current arp step, for the display. */
    int getArpStep() const noexcept { return arpStep.load(); }

    //==========================================================================
    /** The wavetable is shared by both oscillators and by the display. */
    std::shared_ptr<const WavetableData> getWavetable() const;
    juce::String getWavetableName() const;
    int getWavetableVersion() const noexcept { return wavetableVersion.load(); }

    /** Loads the first frames of a WAV file. Returns an empty string on
        success, or a message for the user. */
    juce::String loadWavetableFile (const juce::File& file);

    /** Goes back to the built-in table. */
    void resetWavetable();

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

private:
    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    SynthParams readSynthParams() const;
    FxParams readFxParams() const;
    ArpParams readArpParams() const;
    static float softLimit (float sample) noexcept;

    void loadFactoryPreset (int index);
    void setParameterValue (const char* id, float value);
    void setFxChain (const std::vector<int>& chain);

    SynthEngine engine;
    MixEffects effects;
    Arpeggiator arp;
    juce::SmoothedValue<float> masterGain;

    mutable juce::SpinLock shapeLock;
    LfoShape lfoShape;
    std::shared_ptr<const WavetableData> defaultWavetable;
    std::shared_ptr<const WavetableData> wavetable;
    bool customWavetable = false;
    std::atomic<int> shapeVersion { 0 };
    std::atomic<int> wavetableVersion { 0 };
    std::atomic<int> arpStep { 0 };
    std::atomic<float> lfoPhase { 0.0f };
    std::atomic<double> hostBpm { 120.0 };
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WispProcessor)
};
