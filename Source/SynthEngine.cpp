#include "SynthEngine.h"

namespace
{
    // Harmonic level of each frame. Frame 0 is a sine, frame 4 is the brightest.
    double harmonicAmplitude (int frame, int harmonic)
    {
        const double h = (double) harmonic;

        switch (frame)
        {
            case 0: return harmonic == 1 ? 1.0 : 0.0;                       // sine
            case 1: return (harmonic % 2 == 1)                              // triangle
                          ? ((harmonic % 4 == 1 ? 1.0 : -1.0) / (h * h))
                          : 0.0;
            case 2: return 1.0 / h;                                         // saw
            case 3: return (harmonic % 2 == 1) ? 1.0 / h : 0.0;             // square
            case 4: return 1.0 / std::sqrt (h);                             // bright saw
            default: return 0.0;
        }
    }

    float wrapPhase (float phase) noexcept
    {
        phase -= std::floor (phase);
        return phase;
    }

    /** One state variable stage. Returns low, band and high in one pass. */
    void processStage (double v0, double g, double k,
                       double& ic1, double& ic2,
                       double& lp, double& bp, double& hp) noexcept
    {
        const double a1 = 1.0 / (1.0 + g * (g + k));
        const double a2 = g * a1;
        const double a3 = g * a2;

        const double v3 = v0 - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;

        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;

        lp = v2;
        bp = v1;
        hp = v0 - k * v1 - v2;
    }
}

//==============================================================================
float LfoShape::valueAt (float phase) const noexcept
{
    if (count <= 0)
        return 0.0f;

    if (count == 1)
        return points[0].y;

    const float x = juce::jlimit (0.0f, 1.0f, phase);

    for (int i = 0; i < count - 1; ++i)
    {
        const auto& a = points[i];
        const auto& b = points[i + 1];

        if (x <= b.x || i == count - 2)
        {
            const float width = b.x - a.x;

            if (width <= 1.0e-6f)
                return b.y;

            const float t = juce::jlimit (0.0f, 1.0f, (x - a.x) / width);
            return a.y + (b.y - a.y) * t;
        }
    }

    return points[count - 1].y;
}

void LfoShape::sanitise()
{
    count = juce::jlimit (2, maxPoints, count);

    for (int i = 0; i < count; ++i)
    {
        points[i].x = juce::jlimit (0.0f, 1.0f, points[i].x);
        points[i].y = juce::jlimit (0.0f, 1.0f, points[i].y);
    }

    points[0].x = 0.0f;
    points[count - 1].x = 1.0f;

    for (int i = 1; i < count; ++i)
        for (int j = i; j > 0 && points[j].x < points[j - 1].x; --j)
            std::swap (points[j], points[j - 1]);

    for (int i = 1; i < count; ++i)
        if (points[i].x <= points[i - 1].x)
            points[i].x = juce::jmin (1.0f, points[i - 1].x + 0.001f);

    points[count - 1].x = 1.0f;
}

//==============================================================================
WavetableData::WavetableData()
{
    const auto totalSize = (size_t) numFrames * (size_t) numMips * (size_t) stride;
    data.assign (totalSize, 0.0f);

    for (int frame = 0; frame < numFrames; ++frame)
    {
        for (int mip = 0; mip < numMips; ++mip)
        {
            const int harmonics = juce::jmax (1, mip0Harmonics >> mip);
            float* dest = data.data() + (((size_t) frame * numMips) + (size_t) mip) * stride;

            for (int i = 0; i < tableSize; ++i)
            {
                const double phase = juce::MathConstants<double>::twoPi * (double) i / (double) tableSize;
                double sum = 0.0;

                for (int h = 1; h <= harmonics; ++h)
                    sum += harmonicAmplitude (frame, h) * std::sin (phase * (double) h);

                dest[i] = (float) sum;
            }

            dest[tableSize] = dest[0];   // guard sample for simple linear reads

            // Normalise every mip level to +-1. If a frame is normalised with its
            // widest table only, high notes become quieter than low notes.
            float peak = 0.0f;

            for (int i = 0; i < tableSize; ++i)
                peak = juce::jmax (peak, std::abs (dest[i]));

            if (peak > 1.0e-6f)
            {
                const float gain = 1.0f / peak;

                for (int i = 0; i <= tableSize; ++i)
                    dest[i] *= gain;
            }
        }
    }
}

float WavetableData::lookup (int mip, int frame, int index) const noexcept
{
    const size_t offset = (((size_t) frame * numMips) + (size_t) mip) * stride;
    return data[offset + (size_t) index];
}

float WavetableData::interpolate (int mip, int frame, float phase) const noexcept
{
    const float position = juce::jlimit (0.0f, 0.999999f, phase) * (float) tableSize;
    const int index = (int) position;
    const float fraction = position - (float) index;

    const float a = lookup (mip, frame, index);
    const float b = lookup (mip, frame, index + 1);
    return a + fraction * (b - a);
}

float WavetableData::sample (int mip, float framePosition, float phase) const noexcept
{
    const auto clamped = juce::jlimit (0.0f, (float) (numFrames - 1), framePosition);
    const int frameA = (int) clamped;
    const int frameB = juce::jmin (frameA + 1, numFrames - 1);
    const float mix = clamped - (float) frameA;

    const float a = interpolate (juce::jlimit (0, numMips - 1, mip), frameA, phase);
    const float b = interpolate (juce::jlimit (0, numMips - 1, mip), frameB, phase);
    return a + mix * (b - a);
}

float WavetableData::displaySample (float framePosition, float phase) const noexcept
{
    return sample (0, framePosition, phase);
}

int WavetableData::mipForFrequency (float frequencyHz, double sampleRate) noexcept
{
    const double nyquist = juce::jmax (1000.0, sampleRate * 0.5);
    const double allowed = nyquist / juce::jmax (1.0, (double) frequencyHz);

    int mip = 0;
    while (mip < numMips - 1 && (double) (mip0Harmonics >> mip) > allowed)
        ++mip;

    return mip;
}

//==============================================================================
void VoiceFilter::prepare (double sampleRate)
{
    rate = sampleRate > 0.0 ? sampleRate : 44100.0;

    // A comb at 20 Hz needs one period of 20 Hz.
    const int maxDelay = juce::jmax (8, (int) (rate / 20.0) + 4);

    for (auto& buffer : comb)
        buffer.assign ((size_t) maxDelay, 0.0f);

    reset();
    update();
}

void VoiceFilter::reset()
{
    for (auto& stage : first)  stage.reset();
    for (auto& stage : second) stage.reset();

    for (auto& buffer : comb)
        std::fill (buffer.begin(), buffer.end(), 0.0f);

    combPos[0] = combPos[1] = 0;
}

void VoiceFilter::setCutoff (float hz)
{
    cutoffHz = (double) hz;
    update();
}

void VoiceFilter::setResonance (float resonance01)
{
    resonance = juce::jlimit (0.0f, 1.0f, resonance01);
    update();
}

void VoiceFilter::setMode (int newMode)
{
    mode = juce::jlimit (0, 5, newMode);
}

void VoiceFilter::update()
{
    const double top = juce::jmin (18500.0, rate * 0.45);
    const double hz = juce::jlimit (20.0, top, cutoffHz);

    g = std::tan (juce::MathConstants<double>::pi * hz / rate);

    // About Q 0.55 (soft) up to Q 14.5 (sharp).
    const double q = 0.55 + (double) juce::jlimit (0.0f, 1.0f, resonance) * 14.0;
    k = 1.0 / q;

    const int size = (int) comb[0].size();

    if (size > 4)
    {
        combLength = juce::jlimit (2, size - 1, (int) std::lround (rate / hz));
        combFeedback = juce::jlimit (0.0f, 0.92f, 0.25f + resonance * 0.65f);
        combGain = 1.0f / (1.0f + combFeedback * 0.8f);
    }
}

float VoiceFilter::processSample (int channel, float input) noexcept
{
    const int ch = juce::jlimit (0, 1, channel);

    if (mode == 2)   // Comb. The delay is one period of the cutoff.
    {
        auto& buffer = comb[(size_t) ch];
        const int size = (int) buffer.size();

        if (size <= 4)
            return input;

        int& pos = combPos[ch];
        const int read = (pos + size - combLength) % size;
        const float delayed = buffer[(size_t) read];
        const float out = input + combFeedback * delayed;

        buffer[(size_t) pos] = out;
        pos = (pos + 1) % size;

        return out * combGain;
    }

    double lp = 0.0, bp = 0.0, hp = 0.0;
    processStage ((double) input, g, k, first[ch].ic1, first[ch].ic2, lp, bp, hp);

    switch (mode)
    {
        case 0: return (float) lp;
        case 1: return (float) bp;
        case 3: return (float) hp;

        case 4:   // High notch: high pass, then remove the band at the cutoff.
        {
            double lp2 = 0.0, bp2 = 0.0, hp2 = 0.0;
            processStage (hp, g, k, second[ch].ic1, second[ch].ic2, lp2, bp2, hp2);
            return (float) (lp2 + hp2);
        }

        default:  // Band notch: keep lows and highs, remove the band.
            return (float) (lp + hp);
    }
}

//==============================================================================
WispVoice::WispVoice (const WavetableData& tableToUse, double& freeLfoPhaseToUse)
    : table (tableToUse), freeLfoPhase (freeLfoPhaseToUse)
{
}

bool WispVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<WispSound*> (sound) != nullptr;
}

void WispVoice::prepareVoice (double sampleRate)
{
    adsr.setSampleRate (sampleRate);

    filter.prepare (sampleRate);

    fmSmootherA.reset (sampleRate, 0.02);
    fmSmootherB.reset (sampleRate, 0.02);
    fmSmootherA.setCurrentAndTargetValue (0.0f);
    fmSmootherB.setCurrentAndTargetValue (0.0f);

    lfoDelta = (double) juce::jlimit (0.0f, 100.0f, params.lfoHz)
                 / (sampleRate > 0.0 ? sampleRate : 44100.0);

    setFilterCutoff (params.cutoff);
    updateUnison();
}

void WispVoice::updateUnison()
{
    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;

    unisonCount = juce::jlimit (1, maxUnison, params.unison);

    // Keep the total level about the same as the unison count changes.
    unisonGain = std::sqrt (2.0f / (float) unisonCount);

    const double octaveA = std::pow (2.0, (double) params.octA);
    const double octaveB = std::pow (2.0, (double) params.octB);

    float highestA = (float) (noteFrequency * octaveA);
    float highestB = (float) (noteFrequency * octaveB);

    for (int i = 0; i < unisonCount; ++i)
    {
        // Copy i sits between -1 (left) and +1 (right).
        const float position = unisonCount == 1
                                 ? 0.0f
                                 : (float) i / (float) (unisonCount - 1) * 2.0f - 1.0f;

        const double ratio = std::pow (2.0, (double) (position * params.detune) / 1200.0);
        const double frequencyA = noteFrequency * octaveA * ratio;
        const double frequencyB = noteFrequency * octaveB * ratio;

        deltaA[i] = frequencyA / rate;
        deltaB[i] = frequencyB / rate;
        highestA = juce::jmax (highestA, (float) frequencyA);
        highestB = juce::jmax (highestB, (float) frequencyB);

        const float angle = (position * params.spread + 1.0f)
                              * 0.25f * juce::MathConstants<float>::pi;
        panL[i] = std::cos (angle);
        panR[i] = std::sin (angle);
    }

    // FM adds side bands that reach above the carrier, so use a darker table
    // when FM is in use. Without FM the table stays bright.
    const bool fmInUse = params.aOn && params.bOn
                           && (params.fmA > 0.01f || params.fmB > 0.01f);
    const int fmExtra = fmInUse ? 1 : 0;

    mipA = juce::jmin (WavetableData::numMips - 1,
                       WavetableData::mipForFrequency (highestA * 1.01f, rate) + fmExtra);
    mipB = juce::jmin (WavetableData::numMips - 1,
                       WavetableData::mipForFrequency (highestB * 1.01f, rate) + fmExtra);
}

float WispVoice::cutoffForLfo (float value) const
{
    return params.cutoff * std::pow (2.0f, params.filterAmount * value * 6.0f);
}

void WispVoice::setFilterCutoff (float hz)
{
    filter.setCutoff (juce::jlimit (20.0f, 18000.0f, hz));
}

void WispVoice::setParams (const SynthParams& newParams)
{
    params = newParams;
    params.filterMode = juce::jlimit (0, 5, params.filterMode);

    adsr.setParameters ({ params.attack, params.decay, params.sustain, params.release });

    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    lfoDelta = (double) juce::jlimit (0.0f, 100.0f, params.lfoHz) / rate;

    filter.setResonance (juce::jlimit (0.05f, 0.95f, params.resonance));
    filter.setMode (params.filterMode);

    // FM depth in cycles, 0 .. 3. The squared part keeps small values soft.
    const bool bothOn = params.aOn && params.bOn;
    const float depthA = bothOn ? params.fmA * (0.5f + 2.5f * params.fmA) : 0.0f;
    const float depthB = bothOn ? params.fmB * (0.5f + 2.5f * params.fmB) : 0.0f;

    fmSmootherA.setTargetValue (depthA);
    fmSmootherB.setTargetValue (depthB);

    updateUnison();
}

void WispVoice::startNote (int midiNoteNumber, float velocity,
                           juce::SynthesiserSound*, int)
{
    noteFrequency = 440.0 * std::pow (2.0, (double) (midiNoteNumber - 69) / 12.0);
    noteGain = juce::jlimit (0.0f, 1.0f, velocity);

    updateUnison();

    // Stagger the copies, so a fresh note does not start as one loud spike.
    for (int i = 0; i < unisonCount; ++i)
    {
        phaseA[i] = (double) i / (double) unisonCount;
        phaseB[i] = (double) i / (double) unisonCount + 0.25;
    }

    filter.reset();
    setFilterCutoff (params.cutoff);

    // Free runs from the shared phase. Retrigger and Envelope start at 0.
    lfoPhase = params.lfoMode == 0 ? freeLfoPhase - std::floor (freeLfoPhase) : 0.0;

    adsr.noteOn();
}

void WispVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        adsr.noteOff();
    }
    else
    {
        adsr.reset();
        clearCurrentNote();
    }
}

void WispVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples)
{
    const int numChannels = outputBuffer.getNumChannels();

    if (numChannels == 0 || numSamples <= 0)
        return;

    float* left  = outputBuffer.getWritePointer (0, startSample);
    float* right = numChannels > 1 ? outputBuffer.getWritePointer (1, startSample) : nullptr;

    const float frameA = params.shapeA * (float) (WavetableData::numFrames - 1);
    const float frameB = params.shapeB * (float) (WavetableData::numFrames - 1);

    const bool aOn = params.aOn;
    const bool bOn = params.bOn;

    const float levelA = aOn ? params.levelA : 0.0f;
    const float levelB = bOn ? params.levelB : 0.0f;

    // Constant power pan for each oscillator.
    const float angleA = (juce::jlimit (-1.0f, 1.0f, params.panA) * 0.5f + 0.5f)
                           * 0.5f * juce::MathConstants<float>::pi;
    const float angleB = (juce::jlimit (-1.0f, 1.0f, params.panB) * 0.5f + 0.5f)
                           * 0.5f * juce::MathConstants<float>::pi;

    const float panAL = std::cos (angleA), panAR = std::sin (angleA);
    const float panBL = std::cos (angleB), panBR = std::sin (angleB);

    for (int i = 0; i < numSamples; ++i)
    {
        if (! adsr.isActive())
        {
            clearCurrentNote();
            break;
        }

        const float envelope = adsr.getNextSample();

        // The LFO moves the filter cutoff. In Envelope mode it stops at the
        // end of the curve and holds its last value.
        lfoPhase += lfoDelta;

        if (lfoPhase >= 1.0)
            lfoPhase = params.lfoMode == 2 ? 1.0 : lfoPhase - std::floor (lfoPhase);

        // The filter needs new coefficients now and then, not for every sample.
        // 16 samples is short enough for a fast LFO and cheap to compute.
        if (params.filterOn && i % 16 == 0)
            setFilterCutoff (cutoffForLfo (params.lfo.valueAt ((float) lfoPhase)));

        const float depthA = fmSmootherA.getNextValue();
        const float depthB = fmSmootherB.getNextValue();

        const float gain = noteGain * envelope * unisonGain;
        float rawL = 0.0f, rawR = 0.0f;

        for (int u = 0; u < unisonCount; ++u)
        {
            // Cross FM, phase modulation of the other oscillator at its
            // current phase. No delayed feedback, so the sound is stable.
            const float phaseNowA = (float) phaseA[u];
            const float phaseNowB = (float) phaseB[u];

            const float modB = depthA > 0.0f ? table.sample (mipB, frameB, phaseNowB) : 0.0f;
            const float modA = depthB > 0.0f ? table.sample (mipA, frameA, phaseNowA) : 0.0f;

            const float a = table.sample (mipA, frameA, wrapPhase (phaseNowA + modB * depthA));
            const float b = table.sample (mipB, frameB, wrapPhase (phaseNowB + modA * depthB));

            const float mixL = a * levelA * panAL + b * levelB * panBL;
            const float mixR = a * levelA * panAR + b * levelB * panBR;

            rawL += mixL * panL[u];
            rawR += mixR * panR[u];

            phaseA[u] += deltaA[u];
            if (phaseA[u] >= 1.0)
                phaseA[u] -= 1.0;

            phaseB[u] += deltaB[u];
            if (phaseB[u] >= 1.0)
                phaseB[u] -= 1.0;
        }

        rawL *= gain;
        rawR *= gain;

        if (params.filterOn)
        {
            if (right != nullptr)
            {
                left[i]  += filter.processSample (0, rawL);
                right[i] += filter.processSample (1, rawR);
            }
            else
            {
                // Mono output: mix the two sides before the filter.
                left[i] += filter.processSample (0, (rawL + rawR) * 0.7071f);
            }
        }
        else
        {
            left[i] += rawL;

            if (right != nullptr)
                right[i] += rawR;
        }
    }
}

//==============================================================================
SynthEngine::SynthEngine()
{
    synth.addSound (new WispSound());

    constexpr int numVoices = 16;
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new WispVoice (table, freeLfoPhase));

    synth.setNoteStealingEnabled (true);
}

void SynthEngine::prepare (double sampleRate, int maximumBlockSize)
{
    const auto rate = sampleRate > 0.0 ? sampleRate : 44100.0;
    lfoSampleRate = rate;
    freeLfoPhase = 0.0;

    synth.setCurrentPlaybackSampleRate (rate);

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<WispVoice*> (synth.getVoice (i)))
        {
            voice->prepareVoice (rate);
            voice->setParams (params);
        }

    juce::ignoreUnused (maximumBlockSize);
}

void SynthEngine::allNotesOff()
{
    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<WispVoice*> (synth.getVoice (i)))
            voice->stopNote (0.0f, false);
}

void SynthEngine::setParams (const SynthParams& newParams)
{
    params = newParams;

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<WispVoice*> (synth.getVoice (i)))
            voice->setParams (params);
}

void SynthEngine::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const int numSamples = buffer.getNumSamples();

    if (numSamples <= 0)
        return;

    // The free running LFO phase is shared by all voices.
    freeLfoPhase += (double) numSamples * (double) juce::jlimit (0.0f, 100.0f, params.lfoHz)
                      / lfoSampleRate;
    freeLfoPhase -= std::floor (freeLfoPhase);

    synth.renderNextBlock (buffer, midi, 0, numSamples);
    midi.clear();
}
