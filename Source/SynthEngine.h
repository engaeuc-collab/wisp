#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

//==============================================================================
/** One point of the LFO curve. x is the position (0 .. 1) and y the value
    (0 .. 1). */
struct LfoPoint
{
    float x = 0.0f, y = 0.0f;
};

//==============================================================================
/** The user drawn LFO curve.

    The points are sorted by x, and the curve runs from the first point to the
    last one. A value between two points is a straight line.
*/
struct LfoShape
{
    static constexpr int maxPoints = 16;

    int count = 5;
    LfoPoint points[maxPoints] {
        { 0.0f, 0.5f }, { 0.25f, 1.0f }, { 0.5f, 0.5f }, { 0.75f, 0.0f }, { 1.0f, 0.5f }
    };

    /** Value of the curve at a phase between 0 and 1. */
    float valueAt (float phase) const noexcept;

    /** Clamps the points, sorts them and pins the first and last point to
        x = 0 and x = 1. */
    void sanitise();
};

//==============================================================================
/** Single cycle wavetables with mip levels.

    The built-in table holds five frames that morph from a sine to a triangle,
    a saw, a square and a bright saw. You can also load a WAV file. The file is
    cut into up to eight single cycle frames, so the Shape knob morphs through
    them. Each frame has mip levels with fewer harmonics, so high notes do not
    alias.

    The data is built once and never changes after that, so the audio thread and
    the display can read it without a lock. A new table is a new shared object;
    the old one stays alive until the last reader lets go.
*/
class WavetableData
{
public:
    static constexpr int tableSize = 2048;
    static constexpr int maxFrames = 8;
    static constexpr int numMips   = 9;
    static constexpr int mip0Harmonics = 512;

    /** The built-in table: five frames, sine to bright saw. */
    WavetableData();

    /** One shared copy of the built-in table, made on first use. */
    static std::shared_ptr<const WavetableData> builtIn();

    /** Number of morph frames, 2 .. maxFrames. */
    int getNumFrames() const noexcept { return frameCount; }

    /** Name of the table, for the display. */
    const juce::String& getName() const noexcept { return tableName; }

    /** Reads a sample. framePosition is 0 .. frameCount-1, phase is 0 .. 1. */
    float sample (int mip, float framePosition, float phase) const noexcept;

    /** Same as sample(), with the widest table. Used for the display. */
    float displaySample (float framePosition, float phase) const noexcept;

    /** The mip level to use for a given note frequency. */
    static int mipForFrequency (float frequencyHz, double sampleRate) noexcept;

    //==========================================================================
    /** Makes a table from single cycle frames of 2048 samples each. The frames
        are normalised and their DC is removed. */
    static std::shared_ptr<const WavetableData> fromFrames (
        const std::vector<std::vector<float>>& frames, const juce::String& name);

    /** Reads the first frames of a WAV file. A file shorter than one frame is
        resampled to one cycle. Returns nullptr and sets error on failure. */
    static std::shared_ptr<const WavetableData> fromWavFile (const juce::File& file,
                                                             juce::String& error);

    /** Saves the frames as 16 bit samples in a base64 string, for the project
        state and for presets. */
    juce::String toBase64() const;

    /** Reads a string made by toBase64(). Returns nullptr on bad data. */
    static std::shared_ptr<const WavetableData> fromBase64 (const juce::String& text);

private:
    void buildMips (const std::vector<std::vector<float>>& frames);

    float lookup (int mip, int frame, int index) const noexcept;
    float interpolate (int mip, int frame, float phase) const noexcept;

    static constexpr int stride = tableSize + 1;

    int frameCount = 5;
    juce::String tableName { "Init" };
    std::vector<float> data;
};

//==============================================================================
/** Knob values for one audio block, already converted to useful units. */
struct SynthParams
{
    // Oscillator A.
    bool  aOn    = true;
    float shapeA = 0.0f;    // 0 .. 1, wavetable position
    float levelA = 0.8f;    // 0 .. 1
    float panA   = 0.0f;    // -1 .. 1
    float octA   = 0.0f;    // octaves, -2 .. 2
    float fineA  = 0.0f;    // cents, -100 .. 100
    float fmA    = 0.0f;    // 0 .. 1, how much OSC B modulates OSC A

    // Oscillator B.
    bool  bOn    = true;
    float shapeB = 0.0f;
    float levelB = 0.4f;
    float panB   = 0.0f;
    float octB   = 0.0f;
    float fineB  = 0.0f;
    float fmB    = 0.0f;    // 0 .. 1, how much OSC A modulates OSC B

    // Oscillator C. A third sound source, off by default.
    bool  cOn    = false;
    float shapeC = 0.0f;
    float levelC = 0.4f;
    float panC   = 0.0f;
    float octC   = 0.0f;
    float fineC  = 0.0f;

    float cutoff    = 6000.0f;  // Hz
    float resonance = 0.10f;    // 0.05 .. 0.95
    float attack    = 0.01f;    // seconds
    float decay     = 0.30f;    // seconds
    float sustain   = 0.70f;    // 0 .. 1
    float release   = 0.40f;    // seconds

    // LFO that moves the filter cutoff. amount is -1 .. 1 and moves the cutoff
    // by up to 6 octaves. A negative amount moves the cutoff down.
    float filterAmount = 0.0f;

    // Pre-filter drive, 0 .. 1. Keytrack follows the note pitch, -1 .. 1.
    float filterDrive = 0.0f;
    float filterKeytrack = 0.0f;

    // LFO rate in Hz, after BPM sync and triplet or dotted is applied.
    float lfoHz   = 6.2f;
    int   lfoMode = 0;          // 0 free, 1 retrigger, 2 envelope
    LfoShape lfo;

    /** 0 low pass, 1 band pass, 2 comb, 3 high pass, 4 high notch,
        5 band notch. See VoiceFilter. */
    int  filterMode = 0;
    bool filterOn   = true;

    // Unison. unison is 1 .. 8 oscillators per voice. detune is the total
    // spread in cents, spread is the stereo width 0 .. 1.
    int   unison = 1;
    float detune = 10.0f;
    float spread = 0.5f;

    // Extra oscillators: a sine one octave below the note, and white noise.
    float subLevel   = 0.0f;    // 0 .. 1
    float noiseLevel = 0.0f;    // 0 .. 1

    // Glide time in seconds. 0 is off.
    float glide = 0.0f;

    // The wavetable for this block. A null pointer means "keep the last one".
    std::shared_ptr<const WavetableData> table;
};

//==============================================================================
/** One 12 dB filter per channel with six shapes.

    Modes: 0 low pass, 1 band pass, 2 comb, 3 high pass, 4 high notch
    (high pass with the band at the cutoff removed), 5 band notch
    (only the band at the cutoff removed).

    Resonance sets Q for the state variable shapes, and the feedback of the
    comb. The comb delay is one period of the cutoff frequency, so the comb
    peaks line up with the cutoff.
*/
class VoiceFilter
{
public:
    void prepare (double sampleRate);
    void reset();

    void setCutoff (float hz);
    void setResonance (float resonance01);
    void setMode (int newMode);

    float processSample (int channel, float input) noexcept;

private:
    struct Stage
    {
        double ic1 = 0.0, ic2 = 0.0;
        void reset() noexcept { ic1 = ic2 = 0.0; }
    };

    void update();

    Stage first[2], second[2];
    std::vector<float> comb[2];
    int combPos[2] { 0, 0 };

    double rate = 44100.0;
    double cutoffHz = 1000.0;
    double g = 0.1, k = 1.0;
    float resonance = 0.1f;
    int combLength = 1;
    float combFeedback = 0.0f;
    float combGain = 1.0f;
    int mode = 0;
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
    WispVoice (double& freeLfoPhaseToUse, double& lastNoteFrequencyToUse);

    bool canPlaySound (juce::SynthesiserSound*) override;
    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound*, int currentPitchWheelPosition) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newValue) override;
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

    void prepareVoice (double sampleRate);
    void setParams (const SynthParams&);

private:
    static constexpr int maxUnison = 8;

    float cutoffForLfo (float value) const;
    void setFilterCutoff (float hz);
    void updateUnison();

    std::shared_ptr<const WavetableData> table;
    const double& freeLfoPhase;
    double& lastNoteFrequency;

    juce::ADSR adsr;
    VoiceFilter filter;

    SynthParams params;

    // Two oscillators, each with up to 8 unison copies.
    double phaseA[maxUnison] {};
    double phaseB[maxUnison] {};
    double phaseC[maxUnison] {};
    double deltaA[maxUnison] {};
    double deltaB[maxUnison] {};
    double deltaC[maxUnison] {};
    float panL[maxUnison] {};
    float panR[maxUnison] {};
    int unisonCount = 1;
    float unisonGain = 1.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> fmSmootherA, fmSmootherB;

    double lfoPhase = 0.0;
    double lfoDelta = 0.0;

    // Sub oscillator and noise.
    double subPhase = 0.0;
    double subDelta = 0.0;
    juce::Random noiseRandom;

    // Pitch.
    double noteFrequency = 440.0;
    double currentFrequency = 440.0;
    double targetFrequency = 440.0;
    double pitchBendSemitones = 0.0;
    int midiNote = 60;

    float noteGain = 0.0f;
    int mipA = 0, mipB = 0, mipC = 0;
};

//==============================================================================
/** 16 voice wavetable synth with three oscillators, cross FM, sub, noise and
    one filter per voice.

    Every oscillator can play up to 8 detuned copies, spread across the stereo
    field. OSC A and OSC B can modulate each other with FM. Each oscillator
    has its own on/off switch. The third oscillator is independent. The filter
    has six shapes and can be bypassed, with drive and keytrack. The sub and
    noise sources add weight and texture.
*/
class SynthEngine
{
public:
    SynthEngine();

    void prepare (double sampleRate, int maximumBlockSize);
    void allNotesOff();
    void setParams (const SynthParams&);
    void process (juce::AudioBuffer<float>&, juce::MidiBuffer&);

    /** Free running LFO phase, 0 .. 1. Used for the display and for notes
        that start while the LFO is in Free mode. */
    double getLfoPhase() const noexcept { return freeLfoPhase; }

private:
    std::shared_ptr<const WavetableData> defaultTable;

    // Declared before the synth: the voices hold a reference to the phase and
    // to the last note frequency.
    double freeLfoPhase = 0.0;
    double lfoSampleRate = 44100.0;
    double lastNoteFrequency = 0.0;

    juce::Synthesiser synth;
    SynthParams params;
};
