#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::AudioParameterFloatAttributes percentAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (juce::roundToInt (value)) + " %"; });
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

    juce::AudioParameterFloatAttributes panAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int)
            {
                const int pan = juce::roundToInt (value);
                return pan == 0 ? juce::String ("C")
                                : (pan < 0 ? juce::String (-pan) + " L"
                                           : juce::String (pan) + " R");
            });
    }

    juce::AudioParameterFloatAttributes octaveAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int)
            {
                const int octaves = juce::roundToInt (value);
                return octaves > 0 ? "+" + juce::String (octaves) + " oct"
                                   : juce::String (octaves) + " oct";
            });
    }

    juce::AudioParameterFloatAttributes rateAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (value, 2) + " Hz"; });
    }

    using FloatParam = juce::AudioParameterFloat;
    using IntParam   = juce::AudioParameterInt;
    using ChoiceParam = juce::AudioParameterChoice;

    const juce::StringArray waveFxNames   { "Clean", "Soft Clip", "Fold", "Asym", "Crush" };
    const juce::StringArray filterModes   { "LP12", "LP24", "HP12", "HP24", "BP12", "BP24",
                                            "Notch12", "Notch24", "Peak12", "Peak24",
                                            "AllPass12", "AllPass24" };
    const juce::StringArray distModes     { "Soft", "Hard", "Fold", "Asym", "Crush", "Downsample" };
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

    // ---- Oscillator A --------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "a_shape", 1 }, "Shape A",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 25.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "a_level", 1 }, "Level A",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 80.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "a_pan", 1 }, "Pan A",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, panAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "a_oct", 1 }, "Octave A",
        juce::NormalisableRange<float> (-2.0f, 2.0f, 1.0f), 0.0f, octaveAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "a_fm", 1 }, "FM A",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "a_wavefx", 1 }, "Wave FX A", waveFxNames, 0));

    // ---- Oscillator B --------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "b_shape", 1 }, "Shape B",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 25.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "b_level", 1 }, "Level B",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 40.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "b_pan", 1 }, "Pan B",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, panAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "b_oct", 1 }, "Octave B",
        juce::NormalisableRange<float> (-2.0f, 2.0f, 1.0f), 0.0f, octaveAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "b_fm", 1 }, "FM B",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "b_wavefx", 1 }, "Wave FX B", waveFxNames, 0));

    // ---- Voice filter and envelopes -----------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "cutoff", 1 }, "Cutoff",
        juce::NormalisableRange<float> (20.0f, 18000.0f, 0.0f, 0.30f), 6000.0f, hertzAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "resonance", 1 }, "Resonance",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 10.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "filterAmount", 1 }, "Filter Env Amount",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "attack", 1 }, "Attack",
        juce::NormalisableRange<float> (1.0f, 2000.0f, 0.0f, 0.35f), 10.0f, millisecondsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "decay", 1 }, "Decay",
        juce::NormalisableRange<float> (10.0f, 3000.0f, 0.0f, 0.35f), 300.0f, millisecondsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "sustain", 1 }, "Sustain",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 70.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "release", 1 }, "Release",
        juce::NormalisableRange<float> (10.0f, 5000.0f, 0.0f, 0.35f), 400.0f, millisecondsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "filterAttack", 1 }, "Filter Attack",
        juce::NormalisableRange<float> (1.0f, 2000.0f, 0.0f, 0.35f), 10.0f, millisecondsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "filterDecay", 1 }, "Filter Decay",
        juce::NormalisableRange<float> (10.0f, 3000.0f, 0.0f, 0.35f), 300.0f, millisecondsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "filterSustain", 1 }, "Filter Sustain",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "filterRelease", 1 }, "Filter Release",
        juce::NormalisableRange<float> (10.0f, 5000.0f, 0.0f, 0.35f), 400.0f, millisecondsAttribute()));

    // ---- Unison, output ------------------------------------------------------
    layout.add (std::make_unique<IntParam> (
        juce::ParameterID { "unison", 1 }, "Unison", 1, 8, 1));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "detune", 1 }, "Detune",
        juce::NormalisableRange<float> (0.0f, 50.0f, 0.1f), 10.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (value, 1) + " ct"; })));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "spread", 1 }, "Spread",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "volume", 1 }, "Volume",
        juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -6.0f, decibelsAttribute()));

    // ---- MIX: spectral gate --------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "gate_thresh", 1 }, "Gate Threshold",
        juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -48.0f, decibelsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "gate_smooth", 1 }, "Gate Smooth",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 35.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "gate_mix", 1 }, "Gate Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    // ---- MIX: filter ---------------------------------------------------------
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "fxfilter_mode", 1 }, "Filter Mode", filterModes, 0));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "fxfilter_cutoff", 1 }, "Filter Cutoff",
        juce::NormalisableRange<float> (20.0f, 18000.0f, 0.0f, 0.30f), 18000.0f, hertzAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "fxfilter_reso", 1 }, "Filter Reso",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 10.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "fxfilter_mix", 1 }, "Filter Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    // ---- MIX: phaser ---------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "phaser_rate", 1 }, "Phaser Rate",
        juce::NormalisableRange<float> (0.05f, 8.0f, 0.01f, 0.4f), 0.5f, rateAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "phaser_depth", 1 }, "Phaser Depth",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "phaser_mix", 1 }, "Phaser Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    // ---- MIX: chorus ---------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "chorus_rate", 1 }, "Chorus Rate",
        juce::NormalisableRange<float> (0.05f, 8.0f, 0.01f, 0.4f), 0.6f, rateAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "chorus_depth", 1 }, "Chorus Depth",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 40.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "chorus_mix", 1 }, "Chorus Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    // ---- MIX: distortion -----------------------------------------------------
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "dist_mode", 1 }, "Distortion Mode", distModes, 0));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "dist_drive", 1 }, "Distortion Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 30.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "dist_tone", 1 }, "Distortion Tone",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "dist_mix", 1 }, "Distortion Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    // ---- MIX: EQ -------------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "eq_low", 1 }, "EQ Low",
        juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, decibelsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "eq_mid", 1 }, "EQ Mid",
        juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, decibelsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "eq_high", 1 }, "EQ High",
        juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, decibelsAttribute()));

    // ---- MIX: compressor -----------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "comp_thresh", 1 }, "Comp Threshold",
        juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), 0.0f, decibelsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "comp_ratio", 1 }, "Comp Ratio",
        juce::NormalisableRange<float> (1.0f, 20.0f, 0.1f), 4.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (value, 1) + " : 1"; })));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "comp_mix", 1 }, "Comp Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "comp_multi", 1 }, "Comp Multiband", false));

    // ---- MIX: delay ----------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "delay_time", 1 }, "Delay Time",
        juce::NormalisableRange<float> (1.0f, 1000.0f, 1.0f, 0.4f), 300.0f, millisecondsAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "delay_feedback", 1 }, "Delay Feedback",
        juce::NormalisableRange<float> (0.0f, 95.0f, 1.0f), 30.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "delay_mix", 1 }, "Delay Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    // ---- MIX: reverb ---------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "reverb_size", 1 }, "Reverb Size",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "reverb_damp", 1 }, "Reverb Damping",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "reverb_mix", 1 }, "Reverb Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    return layout;
}

//==============================================================================
SynthParams WispProcessor::readSynthParams() const
{
    SynthParams p;

    p.shapeA = apvts.getRawParameterValue ("a_shape")->load() * 0.01f;
    p.levelA = apvts.getRawParameterValue ("a_level")->load() * 0.01f;
    p.panA   = apvts.getRawParameterValue ("a_pan")->load() * 0.01f;
    p.octA   = apvts.getRawParameterValue ("a_oct")->load();
    p.fmA    = apvts.getRawParameterValue ("a_fm")->load() * 0.01f;

    p.shapeB = apvts.getRawParameterValue ("b_shape")->load() * 0.01f;
    p.levelB = apvts.getRawParameterValue ("b_level")->load() * 0.01f;
    p.panB   = apvts.getRawParameterValue ("b_pan")->load() * 0.01f;
    p.octB   = apvts.getRawParameterValue ("b_oct")->load();
    p.fmB    = apvts.getRawParameterValue ("b_fm")->load() * 0.01f;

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

    return p;
}

FxParams WispProcessor::readFxParams() const
{
    FxParams fx;

    fx.gateThresholdDb = apvts.getRawParameterValue ("gate_thresh")->load();
    fx.gateSmooth      = apvts.getRawParameterValue ("gate_smooth")->load() * 0.01f;
    fx.gateMix         = apvts.getRawParameterValue ("gate_mix")->load() * 0.01f;

    fx.filterMode   = (int) apvts.getRawParameterValue ("fxfilter_mode")->load();
    fx.filterCutoff = apvts.getRawParameterValue ("fxfilter_cutoff")->load();
    fx.filterReso   = apvts.getRawParameterValue ("fxfilter_reso")->load() * 0.01f;
    fx.filterMix    = apvts.getRawParameterValue ("fxfilter_mix")->load() * 0.01f;

    fx.phaserRate  = apvts.getRawParameterValue ("phaser_rate")->load();
    fx.phaserDepth = apvts.getRawParameterValue ("phaser_depth")->load() * 0.01f;
    fx.phaserMix   = apvts.getRawParameterValue ("phaser_mix")->load() * 0.01f;

    fx.chorusRate  = apvts.getRawParameterValue ("chorus_rate")->load();
    fx.chorusDepth = apvts.getRawParameterValue ("chorus_depth")->load() * 0.01f;
    fx.chorusMix   = apvts.getRawParameterValue ("chorus_mix")->load() * 0.01f;

    fx.distMode  = (int) apvts.getRawParameterValue ("dist_mode")->load();
    fx.distDrive = apvts.getRawParameterValue ("dist_drive")->load() * 0.01f;
    fx.distTone  = apvts.getRawParameterValue ("dist_tone")->load() * 0.01f;
    fx.distMix   = apvts.getRawParameterValue ("dist_mix")->load() * 0.01f;

    fx.eqLowDb  = apvts.getRawParameterValue ("eq_low")->load();
    fx.eqMidDb  = apvts.getRawParameterValue ("eq_mid")->load();
    fx.eqHighDb = apvts.getRawParameterValue ("eq_high")->load();

    fx.compThresholdDb = apvts.getRawParameterValue ("comp_thresh")->load();
    fx.compRatio       = apvts.getRawParameterValue ("comp_ratio")->load();
    fx.compMix         = apvts.getRawParameterValue ("comp_mix")->load() * 0.01f;
    fx.compMultiband   = apvts.getRawParameterValue ("comp_multi")->load() > 0.5f;

    fx.delayTimeMs   = apvts.getRawParameterValue ("delay_time")->load();
    fx.delayFeedback = apvts.getRawParameterValue ("delay_feedback")->load() * 0.01f;
    fx.delayMix      = apvts.getRawParameterValue ("delay_mix")->load() * 0.01f;

    fx.reverbSize = apvts.getRawParameterValue ("reverb_size")->load() * 0.01f;
    fx.reverbDamp = apvts.getRawParameterValue ("reverb_damp")->load() * 0.01f;
    fx.reverbMix  = apvts.getRawParameterValue ("reverb_mix")->load() * 0.01f;

    return fx;
}

//==============================================================================
void WispProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto rate = sampleRate > 0.0 ? sampleRate : 44100.0;

    engine.allNotesOff();
    engine.prepare (rate, samplesPerBlock);
    engine.setParams (readSynthParams());

    effects.prepare (rate, juce::jmax (32, samplesPerBlock));
    effects.setParams (readFxParams());

    masterGain.reset (rate, 0.03);
    masterGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("volume")->load()));

    keyboardState.reset();
}

void WispProcessor::releaseResources()
{
    engine.allNotesOff();
    effects.reset();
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
float WispProcessor::softLimit (float sample) noexcept
{
    const float magnitude = std::abs (sample);

    if (magnitude <= 0.9f)
        return sample;

    const float sign = sample < 0.0f ? -1.0f : 1.0f;
    return sign * (0.9f + 0.1f * std::tanh ((magnitude - 0.9f) * 10.0f));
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

    engine.setParams (readSynthParams());
    engine.process (buffer, midiMessages);

    effects.setParams (readFxParams());
    effects.process (buffer);

    masterGain.setTargetValue (
        juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("volume")->load()));

    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* channel = buffer.getWritePointer (ch);

        for (int i = 0; i < numSamples; ++i)
            channel[i] = softLimit (channel[i] * masterGain.getNextValue());
    }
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
