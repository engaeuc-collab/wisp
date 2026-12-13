#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <memory>

//==============================================================================
/** The effects that can go into the FX rack.

    The order in the rack is the order of processing. A different order gives a
    different sound.
*/
namespace FxRack
{
    enum Type
    {
        gate = 0, filter, phaser, chorus, distortion, eq, compressor, delay, reverb,
        flanger, bitcrush, hyper,
        numTypes
    };

    inline const char* name (int type) noexcept
    {
        static const char* names[] = { "Spectral Gate", "Filter", "Phaser", "Chorus",
                                       "Distortion", "EQ", "Compressor", "Delay", "Reverb",
                                       "Flanger", "Bit Crusher", "Hyper" };
        return (type >= 0 && type < numTypes) ? names[type] : "";
    }

    inline const char* bypassParameter (int type) noexcept
    {
        static const char* ids[] = { "gate_on", "fxfilter_on", "phaser_on", "chorus_on",
                                     "dist_on", "eq_on", "comp_on", "delay_on", "reverb_on",
                                     "flanger_on", "crush_on", "hyper_on" };
        return (type >= 0 && type < numTypes) ? ids[type] : "";
    }
}

//==============================================================================
/** Settings for the FX section. All mix values are 0 .. 1. */
struct FxParams
{
    // Spectral gate.
    float gateThresholdDb = -48.0f;
    float gateSmooth      = 0.35f;
    float gateMix         = 0.0f;

    // Filter. 12 modes: see MixEffects.cpp.
    int   filterMode   = 0;
    float filterCutoff = 18000.0f;
    float filterReso   = 0.10f;
    float filterMix    = 0.0f;

    // Phaser.
    float phaserRate  = 0.5f;
    float phaserDepth = 0.5f;
    float phaserMix   = 0.0f;

    // Chorus.
    float chorusRate  = 0.6f;
    float chorusDepth = 0.4f;
    float chorusMix   = 0.0f;

    // Distortion. 6 modes: see MixEffects.cpp.
    int   distMode  = 0;
    float distDrive = 0.3f;
    float distTone  = 0.0f;
    float distMix   = 0.0f;

    // EQ, in dB.
    float eqLowDb  = 0.0f;
    float eqMidDb  = 0.0f;
    float eqHighDb = 0.0f;

    // Compressor.
    float compThresholdDb = 0.0f;
    float compRatio       = 4.0f;
    float compMix         = 0.0f;
    bool  compMultiband   = false;

    // Delay.
    float delayTimeMs   = 300.0f;
    float delayFeedback = 0.3f;
    float delayMix      = 0.0f;

    // Reverb.
    float reverbSize = 0.5f;
    float reverbDamp = 0.5f;
    float reverbMix  = 0.0f;

    // Flanger.
    float flangerRate  = 0.30f;
    float flangerDepth = 0.5f;
    float flangerMix   = 0.0f;

    // Bit crusher. bits is 1 .. 16, downsample is the hold length in samples.
    float crushBits       = 8.0f;
    float crushDownsample = 4.0f;
    float crushMix        = 0.0f;

    // Hyper: a wide, slowly moving stereo effect.
    float hyperWidth = 0.5f;
    float hyperRate  = 0.20f;
    float hyperMix   = 0.0f;

    // The rack. order[0] is the first effect in the chain. A value of -1 is an
    // empty slot. bypass is indexed by effect type, not by slot.
    int  order[FxRack::numTypes]  { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
    bool bypass[FxRack::numTypes] { false, false, false, false, false, false,
                                    false, false, false, false, false, false };
};

//==============================================================================
/** The post-synth effects chain.

    The rack order decides the chain. Each effect has a dry/wet mix except the
    EQ. A bypassed effect is skipped, so a bypassed spectral gate adds no
    latency.

    The spectral gate uses a 512 point FFT with 50% overlap. It compares the
    level of every frequency bin with the threshold and fades the bin in or out
    with a soft knee. The bin level has a hold time, so the gate does not
    chatter on short gaps. Its output lags the input by two hops (512 samples),
    so the gate delays the dry path by the same amount and the mix stays
    aligned.
*/
class MixEffects
{
public:
    MixEffects();
    ~MixEffects();

    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void setParams (const FxParams&);
    void process (juce::AudioBuffer<float>&);

    /** Delay of the spectral gate, in samples. */
    static constexpr int gateLatency = 512;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixEffects)
};
