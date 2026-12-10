#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <memory>

//==============================================================================
/** Settings for the MIX section. All mix values are 0 .. 1. */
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
};

//==============================================================================
/** The post-synth effects chain.

    Order: spectral gate, filter, phaser, chorus, distortion, EQ, compressor,
    delay, reverb. Each effect has a dry/wet mix except the EQ.

    The spectral gate uses a 512 point FFT with 50% overlap. Its output lags
    the input by two hops (512 samples), so the gate delays the dry path by the
    same amount and the mix stays aligned.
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
