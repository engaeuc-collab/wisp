#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::AudioParameterFloatAttributes percentAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (juce::roundToInt (value)) + "%"; });
    }

    juce::AudioParameterFloatAttributes hertzAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int)
            {
                return value >= 1000.0f ? juce::String (value / 1000.0f, 2) + " kHz"
                                        : juce::String (juce::roundToInt (value)) + " Hz";
            });
    }

    juce::AudioParameterFloatAttributes millisecondsAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int)
            {
                return value >= 1000.0f ? juce::String (value / 1000.0f, 2) + " s"
                                        : juce::String (juce::roundToInt (value)) + " ms";
            });
    }

    juce::AudioParameterFloatAttributes decibelsAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (value, 1) + " dB"; });
    }
}

//==============================================================================
WispProcessor::WispProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout WispProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "shape", 1 }, "Shape",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 25.0f, percentAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "cutoff", 1 }, "Cutoff",
        juce::NormalisableRange<float> (20.0f, 18000.0f, 0.0f, 0.30f), 6000.0f, hertzAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "resonance", 1 }, "Resonance",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 10.0f, percentAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "attack", 1 }, "Attack",
        juce::NormalisableRange<float> (1.0f, 2000.0f, 0.0f, 0.35f), 10.0f, millisecondsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "decay", 1 }, "Decay",
        juce::NormalisableRange<float> (10.0f, 3000.0f, 0.0f, 0.35f), 300.0f, millisecondsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "sustain", 1 }, "Sustain",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 70.0f, percentAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "release", 1 }, "Release",
        juce::NormalisableRange<float> (10.0f, 5000.0f, 0.0f, 0.35f), 400.0f, millisecondsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "volume", 1 }, "Volume",
        juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -6.0f, decibelsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "filterAmount", 1 }, "Filter Env Amount",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "filterAttack", 1 }, "Filter Attack",
        juce::NormalisableRange<float> (1.0f, 2000.0f, 0.0f, 0.35f), 10.0f, millisecondsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "filterDecay", 1 }, "Filter Decay",
        juce::NormalisableRange<float> (10.0f, 3000.0f, 0.0f, 0.35f), 300.0f, millisecondsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "filterSustain", 1 }, "Filter Sustain",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "filterRelease", 1 }, "Filter Release",
        juce::NormalisableRange<float> (10.0f, 5000.0f, 0.0f, 0.35f), 400.0f, millisecondsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "unison", 1 }, "Unison", 1, 8, 1));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "detune", 1 }, "Detune",
        juce::NormalisableRange<float> (0.0f, 50.0f, 0.1f), 10.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (value, 1) + " ct"; })));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "spread", 1 }, "Spread",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, percentAttribute()));

    return layout;
}

//==============================================================================
void WispProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto rate = sampleRate > 0.0 ? sampleRate : 44100.0;

    engine.allNotesOff();
    engine.prepare (rate, samplesPerBlock);

    masterGain.reset (rate, 0.03);
    masterGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("volume")->load()));

    keyboardState.reset();
}

//==============================================================================
bool WispProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (! layouts.getMainInputChannelSet().isDisabled())
        return false;

    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

//==============================================================================
void WispProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    buffer.clear();

    if (numSamples <= 0)
        return;

    // Keys pressed in the plugin window arrive through the keyboard state.
    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);

    SynthParams p;
    p.shape     = apvts.getRawParameterValue ("shape")->load() * 0.01f;
    p.cutoff    = apvts.getRawParameterValue ("cutoff")->load();
    p.resonance = 0.05f + apvts.getRawParameterValue ("resonance")->load() * 0.009f;
    p.attack    = apvts.getRawParameterValue ("attack")->load() * 0.001f;
    p.decay     = apvts.getRawParameterValue ("decay")->load() * 0.001f;
    p.sustain   = apvts.getRawParameterValue ("sustain")->load() * 0.01f;
    p.release   = apvts.getRawParameterValue ("release")->load() * 0.001f;

    p.filterAmount  = apvts.getRawParameterValue ("filterAmount")->load() * 0.01f;
    p.filterAttack  = apvts.getRawParameterValue ("filterAttack")->load() * 0.001f;
    p.filterDecay   = apvts.getRawParameterValue ("filterDecay")->load() * 0.001f;
    p.filterSustain = apvts.getRawParameterValue ("filterSustain")->load() * 0.01f;
    p.filterRelease = apvts.getRawParameterValue ("filterRelease")->load() * 0.001f;

    p.unison = (int) apvts.getRawParameterValue ("unison")->load();
    p.detune = apvts.getRawParameterValue ("detune")->load();
    p.spread = apvts.getRawParameterValue ("spread")->load() * 0.01f;

    engine.setParams (p);
    engine.process (buffer, midiMessages);

    masterGain.setTargetValue (
        juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("volume")->load()));

    float* left  = numChannels > 0 ? buffer.getWritePointer (0) : nullptr;
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float gain = masterGain.getNextValue();

        if (left != nullptr)  left[i]  *= gain;
        if (right != nullptr) right[i] *= gain;
    }

    for (int ch = 2; ch < numChannels; ++ch)
        buffer.clear (ch, 0, numSamples);
}

//==============================================================================
float WispProcessor::getShapePosition() const
{
    return apvts.getRawParameterValue ("shape")->load() * 0.01f
             * (float) (WavetableData::numFrames - 1);
}

//==============================================================================
juce::AudioProcessorEditor* WispProcessor::createEditor()
{
    return new WispEditor (*this);
}

//==============================================================================
void WispProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = apvts.copyState().createXml())
        copyXmlToBinary (*state, destData);
}

void WispProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
//==============================================================================
// The VST3 and Standalone wrappers call this to make the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WispProcessor();
}
