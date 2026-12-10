#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <vector>

//==============================================================================
/** Knob values for one audio block, already converted to useful units. */
struct SynthParams
{
    // Oscillator A.
    float shapeA = 0.0f;    // 0 .. 1, wavetable position
    float levelA = 0.8f;    // 0 .. 1
    float panA   = 0.0f;    // -1 .. 1
    float octA   = 0.0f;    // octaves, -2 .. 2
    float fmA    = 0.0f;    // 0 .. 1, how much OSC B moves OSC A

    // Oscillator B.
    float shapeB = 0.0f;
    float levelB = 0.4f;
    float panB   = 0.0f;
    float octB   = 0.0f;
    float fmB    = 0.0f;    // 0 .. 1, how much OSC A moves OSC B

    float cutoff    = 6000.0f;  // Hz
    float resonance = 0.10f;    // 0.05 .. 0.95
    float attack    = 0.01f;    // seconds
    float decay     = 0.30f;    // seconds
    float sustain   = 0.70f;    // 0 .. 1
    float release   = 0.40f;    // seconds

    // Filter envelope. amount is -1 .. 1 and moves the cutoff by up to
    // 6 octaves. A negative amount moves the cutoff down.
    float filterAmount  = 0.0f;
    float filterAttack  = 0.01f;   // seconds
    float filterDecay   = 0.30f;   // seconds
    float filterSustain = 0.0f;    // 0 .. 1
    float filterRelease = 0.40f;   // seconds

    // Unison. unison is 1 .. 8 oscillators per voice. detune is the total
    // spread in cents, spread is the stereo width 0 .. 1.
    int   unison = 1;
    float detune = 10.0f;
    float spread = 0.5f;
};

//==============================================================================
/** Single cycle wavetables with mip levels.

    Five frames morph from a sine to a triangle, a saw, a square and a bright
    saw. Each mip level holds fewer harmonics, so high notes do not alias.
    The data is built once and never changes, so any thread may read it.
*/
class WavetableData
{
public:
    static constexpr int tableSize = 2048;
    static constexpr int numFrames = 5;
    static constexpr int numMips   = 9;
    static constexpr int mip0Harmonics = 512;

    WavetableData();

    /** Reads a sample. framePosition is 0 .. numFrames-1, phase is 0 .. 1. */
    float sample (int mip, float framePosition, float phase) const noexcept;

    /** Same as sample(), with the widest table. Used for the display. */
    float displaySample (float framePosition, float phase) const noexcept;

    /** The mip level to use for a given note frequency. */
    static int mipForFrequency (float frequencyHz, double sampleRate) noexcept;

private:
    float lookup (int mip, int frame, int index) const noexcept;
    float interpolate (int mip, int frame, float phase) const noexcept;

    static constexpr int stride = tableSize + 1;
    std::vector<float> data;
};

//==============================================================================
class WispSound final : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

//==============================================================================
class WispVoice final : public juce::SynthesiserVoice
{
public:
    explicit WispVoice (const WavetableData& tableToUse);

    bool canPlaySound (juce::SynthesiserSound*) override;
    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound*, int currentPitchWheelPosition) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

    void prepareVoice (double sampleRate);
    void setParams (const SynthParams&);

private:
    static constexpr int maxUnison = 8;

    float cutoffForEnvelope (float envelope) const;
    void setFilterCutoff (float hz);
    void updateUnison();

    const WavetableData& table;

    juce::ADSR adsr, filterAdsr;
    juce::dsp::StateVariableTPTFilter<float> filterL, filterR;

    SynthParams params;

    // Two oscillators, each with up to 8 unison copies.
    double phaseA[maxUnison] {};
    double phaseB[maxUnison] {};
    double deltaA[maxUnison] {};
    double deltaB[maxUnison] {};
    float panL[maxUnison] {};
    float panR[maxUnison] {};
    int unisonCount = 1;
    float unisonGain = 1.0f;

    float lastA = 0.0f, lastB = 0.0f;   // for oscillator FM
    double noteFrequency = 440.0;
    float noteGain = 0.0f;
    int mipA = 0, mipB = 0;
};

//==============================================================================
/** 16 voice wavetable synth with two oscillators, cross FM and one low pass
    filter per voice.

    Every oscillator can play up to 8 detuned copies, spread across the stereo
    field. OSC A and OSC B can modulate each other (FM).
*/
class SynthEngine
{
public:
    SynthEngine();

    void prepare (double sampleRate, int maximumBlockSize);
    void allNotesOff();
    void setParams (const SynthParams&);
    void process (juce::AudioBuffer<float>&, juce::MidiBuffer&);

    const WavetableData& getWavetable() const noexcept { return table; }

private:
    WavetableData table;
    juce::Synthesiser synth;
    SynthParams params;
};
