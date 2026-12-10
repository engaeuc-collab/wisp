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
WispVoice::WispVoice (const WavetableData& tableToUse)
    : table (tableToUse)
{
}

bool WispVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<WispSound*> (sound) != nullptr;
}

void WispVoice::prepareVoice (double sampleRate)
{
    adsr.setSampleRate (sampleRate);
    filterAdsr.setSampleRate (sampleRate);
    filterL.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    filterR.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = 512;
    spec.numChannels = 1;

    filterL.prepare (spec);
    filterR.prepare (spec);
    filterL.reset();
    filterR.reset();

    setFilterCutoff (params.cutoff);
    updateUnison();
}

void WispVoice::updateUnison()
{
    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;

    unisonCount = juce::jlimit (1, maxUnison, params.unison);

    // Keep the total level about the same as the unison count changes.
    unisonGain = std::sqrt (2.0f / (float) unisonCount);

    float highest = (float) noteFrequency;

    for (int i = 0; i < unisonCount; ++i)
    {
        // Copy i sits between -1 (left) and +1 (right).
        const float position = unisonCount == 1
                                 ? 0.0f
                                 : (float) i / (float) (unisonCount - 1) * 2.0f - 1.0f;

        const double frequency = noteFrequency
                                   * std::pow (2.0, (double) (position * params.detune) / 1200.0);
        phaseDelta[i] = frequency / rate;
        highest = juce::jmax (highest, (float) frequency);

        const float angle = (position * params.spread + 1.0f)
                              * 0.25f * juce::MathConstants<float>::pi;
        panL[i] = std::cos (angle);
        panR[i] = std::sin (angle);
    }

    // The highest detuned copy must not alias.
    mip = WavetableData::mipForFrequency (highest * 1.01f, rate);
}

float WispVoice::cutoffForEnvelope (float envelope) const
{
    return params.cutoff * std::pow (2.0f, params.filterAmount * envelope * 6.0f);
}

void WispVoice::setFilterCutoff (float hz)
{
    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    const float highest = (float) juce::jmin (18000.0, rate * 0.45);
    const float cutoff = juce::jlimit (20.0f, highest, hz);

    filterL.setCutoffFrequency (cutoff);
    filterR.setCutoffFrequency (cutoff);
}

void WispVoice::setParams (const SynthParams& newParams)
{
    params = newParams;

    adsr.setParameters ({ params.attack, params.decay, params.sustain, params.release });
    filterAdsr.setParameters ({ params.filterAttack, params.filterDecay,
                                params.filterSustain, params.filterRelease });

    filterL.setResonance (juce::jlimit (0.05f, 0.95f, params.resonance));
    filterR.setResonance (juce::jlimit (0.05f, 0.95f, params.resonance));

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
        phase[i] = (double) i / (double) unisonCount;

    filterL.reset();
    filterR.reset();
    setFilterCutoff (params.cutoff);

    adsr.noteOn();
    filterAdsr.noteOn();
}

void WispVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        adsr.noteOff();
        filterAdsr.noteOff();
    }
    else
    {
        adsr.reset();
        filterAdsr.reset();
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

    const float framePosition = params.shape * (float) (WavetableData::numFrames - 1);

    for (int i = 0; i < numSamples; ++i)
    {
        if (! adsr.isActive())
        {
            clearCurrentNote();
            break;
        }

        const float envelope = adsr.getNextSample();
        const float filterEnvelope = filterAdsr.getNextSample();

        // The filter needs new coefficients now and then, not for every sample.
        // 16 samples is short enough for a fast envelope and cheap to compute.
        if (i % 16 == 0)
            setFilterCutoff (cutoffForEnvelope (filterEnvelope));

        const float gain = noteGain * envelope * unisonGain;
        float rawL = 0.0f, rawR = 0.0f;

        for (int u = 0; u < unisonCount; ++u)
        {
            const float value = table.sample (mip, framePosition, (float) phase[u]) * gain;

            rawL += value * panL[u];
            rawR += value * panR[u];

            phase[u] += phaseDelta[u];
            if (phase[u] >= 1.0)
                phase[u] -= 1.0;
        }

        if (right != nullptr)
        {
            left[i]  += filterL.processSample (0, rawL);
            right[i] += filterR.processSample (0, rawR);
        }
        else
        {
            // Mono output: mix the two sides before the filter.
            left[i] += filterL.processSample (0, (rawL + rawR) * 0.7071f);
        }
    }
}

//==============================================================================
SynthEngine::SynthEngine()
{
    synth.addSound (new WispSound());

    constexpr int numVoices = 16;
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new WispVoice (table));

    synth.setNoteStealingEnabled (true);
}

void SynthEngine::prepare (double sampleRate, int maximumBlockSize)
{
    const auto rate = sampleRate > 0.0 ? sampleRate : 44100.0;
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

    synth.renderNextBlock (buffer, midi, 0, numSamples);
    midi.clear();
}
