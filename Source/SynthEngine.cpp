#include "SynthEngine.h"

#include <algorithm>
#include <cstring>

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

    double noteFrequencyFor (int midiNote) noexcept
    {
        return 440.0 * std::pow (2.0, (double) (midiNote - 69) / 12.0);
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
    std::vector<std::vector<float>> frames ((size_t) 5,
                                            std::vector<float> ((size_t) tableSize, 0.0f));

    for (int frame = 0; frame < 5; ++frame)
    {
        auto& dest = frames[(size_t) frame];

        for (int i = 0; i < tableSize; ++i)
        {
            const double phase = juce::MathConstants<double>::twoPi * (double) i
                                   / (double) tableSize;
            double sum = 0.0;

            for (int h = 1; h <= mip0Harmonics; ++h)
                sum += harmonicAmplitude (frame, h) * std::sin (phase * (double) h);

            dest[(size_t) i] = (float) sum;
        }
    }

    tableName = "Init";
    buildMips (frames);
}

std::shared_ptr<const WavetableData> WavetableData::builtIn()
{
    static const auto table = std::make_shared<const WavetableData>();
    return table;
}

void WavetableData::buildMips (const std::vector<std::vector<float>>& sourceFrames)
{
    frameCount = juce::jlimit (2, maxFrames, (int) sourceFrames.size());

    std::vector<std::vector<float>> frames ((size_t) frameCount,
                                            std::vector<float> ((size_t) tableSize, 0.0f));

    for (int f = 0; f < frameCount; ++f)
    {
        const auto& source = sourceFrames[(size_t) juce::jmin (f, (int) sourceFrames.size() - 1)];

        double mean = 0.0;

        for (int i = 0; i < tableSize; ++i)
            mean += (double) source[(size_t) i];

        mean /= (double) tableSize;

        float peak = 0.0f;

        for (int i = 0; i < tableSize; ++i)
        {
            frames[(size_t) f][(size_t) i] = (float) ((double) source[(size_t) i] - mean);
            peak = juce::jmax (peak, std::abs (frames[(size_t) f][(size_t) i]));
        }

        if (peak > 1.0e-6f)
            for (auto& sample : frames[(size_t) f])
                sample /= peak;
    }

    data.assign ((size_t) frameCount * (size_t) numMips * (size_t) stride, 0.0f);

    // Build every mip level with an FFT: remove the harmonics above the level,
    // then normalise. A normalised low mip keeps the high notes as loud as the
    // low notes.
    constexpr int fftOrder = 11;   // 2048
    juce::dsp::FFT fft (fftOrder);

    std::vector<float> spectrum ((size_t) tableSize * 2, 0.0f);
    std::vector<float> forward ((size_t) tableSize * 2, 0.0f);

    for (int f = 0; f < frameCount; ++f)
    {
        std::fill (forward.begin(), forward.end(), 0.0f);
        std::copy (frames[(size_t) f].begin(), frames[(size_t) f].end(), forward.begin());
        fft.performRealOnlyForwardTransform (forward.data(), false);

        for (int mip = 0; mip < numMips; ++mip)
        {
            const int harmonics = juce::jmax (1, mip0Harmonics >> mip);

            spectrum = forward;

            // DC off.
            spectrum[0] = 0.0f;
            spectrum[1] = 0.0f;

            // Remove every harmonic above the level. The mirrored negative
            // frequencies go too, so the inverse is real.
            for (int b = harmonics + 1; b < tableSize - harmonics; ++b)
            {
                spectrum[(size_t) (2 * b)] = 0.0f;
                spectrum[(size_t) (2 * b + 1)] = 0.0f;
            }

            fft.performRealOnlyInverseTransform (spectrum.data());

            float* dest = data.data()
                            + (((size_t) f * numMips) + (size_t) mip) * stride;

            float peak = 0.0f;

            for (int i = 0; i < tableSize; ++i)
            {
                dest[i] = spectrum[(size_t) i];
                peak = juce::jmax (peak, std::abs (dest[i]));
            }

            if (peak > 1.0e-6f)
            {
                const float gain = 1.0f / peak;

                for (int i = 0; i <= tableSize; ++i)
                    dest[i] *= gain;
            }

            dest[tableSize] = dest[0];   // guard sample for simple linear reads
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
    const auto clamped = juce::jlimit (0.0f, (float) (frameCount - 1), framePosition);
    const int frameA = (int) clamped;
    const int frameB = juce::jmin (frameA + 1, frameCount - 1);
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

std::shared_ptr<const WavetableData> WavetableData::fromFrames (
    const std::vector<std::vector<float>>& frames, const juce::String& name)
{
    if (frames.empty())
        return nullptr;

    auto table = std::make_shared<WavetableData>();
    table->tableName = name.isEmpty() ? juce::String ("Custom") : name;
    table->buildMips (frames);
    return table;
}

std::shared_ptr<const WavetableData> WavetableData::fromWavFile (const juce::File& file,
                                                                  juce::String& error)
{
    error.clear();

    if (! file.existsAsFile())
    {
        error = "File not found";
        return nullptr;
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->lengthInSamples <= 4 || reader->numChannels == 0)
    {
        error = "This is not a readable WAV file";
        return nullptr;
    }

    const int numChannels = (int) juce::jmin ((unsigned int) 2, reader->numChannels);
    std::vector<std::vector<float>> frames;

    if (reader->lengthInSamples >= tableSize)
    {
        // A big wavetable can hold hundreds of frames. Take up to eight frames
        // spread over the whole file, so the Shape knob still moves through the
        // full table.
        const int fileFrames = (int) juce::jlimit ((juce::int64) 1, (juce::int64) 4096,
                                                   reader->lengthInSamples / tableSize);
        const int frameCount = juce::jlimit (1, maxFrames, fileFrames);

        juce::AudioBuffer<float> buffer (numChannels, tableSize);

        for (int f = 0; f < frameCount; ++f)
        {
            const int source = fileFrames <= 1 ? 0
                                : (int) std::lround ((double) f * (double) (fileFrames - 1)
                                                       / (double) juce::jmax (1, frameCount - 1));

            buffer.clear();
            reader->read (&buffer, 0, tableSize, (juce::int64) source * tableSize, true, true);

            std::vector<float> frame ((size_t) tableSize, 0.0f);

            for (int i = 0; i < tableSize; ++i)
            {
                float sum = 0.0f;

                for (int ch = 0; ch < numChannels; ++ch)
                    sum += buffer.getSample (ch, i);

                frame[(size_t) i] = sum / (float) numChannels;
            }

            frames.push_back (std::move (frame));
        }

        if (frames.size() == 1)
            frames.push_back (frames.front());
    }
    else
    {
        // Shorter than one cycle: stretch it to 2048 samples.
        const int numSamples = (int) juce::jlimit ((juce::int64) 8,
                                                   (juce::int64) tableSize - 1,
                                                   reader->lengthInSamples);
        juce::AudioBuffer<float> buffer (numChannels, numSamples);
        reader->read (&buffer, 0, numSamples, 0, true, true);

        auto monoAt = [&buffer, numChannels] (int i)
        {
            float sum = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
                sum += buffer.getSample (ch, i);

            return sum / (float) numChannels;
        };

        std::vector<float> frame ((size_t) tableSize, 0.0f);

        for (int i = 0; i < tableSize; ++i)
        {
            const float position = (float) i / (float) tableSize * (float) numSamples;
            const int index = juce::jlimit (0, numSamples - 1, (int) position);
            const int next = juce::jmin (numSamples - 1, index + 1);
            const float fraction = position - (float) index;

            frame[(size_t) i] = monoAt (index) + fraction * (monoAt (next) - monoAt (index));
        }

        frames.push_back (frame);
        frames.push_back (frame);
    }

    const auto name = file.getFileNameWithoutExtension();
    return fromFrames (frames, name);
}

juce::String WavetableData::toBase64() const
{
    juce::MemoryBlock block;
    const char magic[8] = { 'W', 'I', 'S', 'P', 'W', 'T', '0', '1' };
    block.append (magic, 8);

    const juce::int32 count = frameCount;
    block.append (&count, sizeof (count));

    for (int f = 0; f < frameCount; ++f)
    {
        const float* frame = data.data() + ((size_t) f * numMips) * stride;

        for (int i = 0; i < tableSize; ++i)
        {
            const auto value = (juce::int16) juce::jlimit (-32767, 32767,
                                juce::roundToInt (frame[i] * 32767.0f));
            block.append (&value, sizeof (value));
        }
    }

    return block.toBase64Encoding();
}

std::shared_ptr<const WavetableData> WavetableData::fromBase64 (const juce::String& text)
{
    juce::MemoryBlock block;

    if (text.isEmpty() || ! block.fromBase64Encoding (text))
        return nullptr;

    if (block.getSize() < 12)
        return nullptr;

    const auto* bytes = static_cast<const juce::uint8*> (block.getData());

    if (std::memcmp (bytes, "WISPWT01", 8) != 0)
        return nullptr;

    juce::int32 count = 0;
    std::memcpy (&count, bytes + 8, sizeof (count));

    if (count < 2 || count > maxFrames)
        return nullptr;

    const auto expected = (size_t) 12 + (size_t) count
                            * (size_t) tableSize * sizeof (juce::int16);

    if (block.getSize() < expected)
        return nullptr;

    std::vector<std::vector<float>> frames ((size_t) count,
                                            std::vector<float> ((size_t) tableSize, 0.0f));
    const auto* samples = reinterpret_cast<const juce::int16*> (bytes + 12);

    for (int f = 0; f < count; ++f)
        for (int i = 0; i < tableSize; ++i)
            frames[(size_t) f][(size_t) i] = (float) samples[f * tableSize + i] / 32767.0f;

    return fromFrames (frames, "Loaded");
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
WispVoice::WispVoice (double& freeLfoPhaseToUse, double& lastNoteFrequencyToUse)
    : freeLfoPhase (freeLfoPhaseToUse), lastNoteFrequency (lastNoteFrequencyToUse)
{
    noiseRandom.setSeed ((juce::int64) (juce::Time::getMillisecondCounterHiRes() * 1000.0)
                           + (juce::int64) this);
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

    const double bend = std::pow (2.0, pitchBendSemitones / 12.0);
    const double base = currentFrequency * bend;
    const double octaveA = std::pow (2.0, (double) params.octA + (double) params.fineA / 1200.0);
    const double octaveB = std::pow (2.0, (double) params.octB + (double) params.fineB / 1200.0);
    const double octaveC = std::pow (2.0, (double) params.octC + (double) params.fineC / 1200.0);

    float highestA = (float) (base * octaveA);
    float highestB = (float) (base * octaveB);
    float highestC = (float) (base * octaveC);

    for (int i = 0; i < unisonCount; ++i)
    {
        // Copy i sits between -1 (left) and +1 (right).
        const float position = unisonCount == 1
                                 ? 0.0f
                                 : (float) i / (float) (unisonCount - 1) * 2.0f - 1.0f;

        const double ratio = std::pow (2.0, (double) (position * params.detune) / 1200.0);
        const double frequencyA = base * octaveA * ratio;
        const double frequencyB = base * octaveB * ratio;

        deltaA[i] = frequencyA / rate;
        deltaB[i] = frequencyB / rate;
        deltaC[i] = base * octaveC * ratio / rate;
        highestA = juce::jmax (highestA, (float) frequencyA);
        highestB = juce::jmax (highestB, (float) frequencyB);
        highestC = juce::jmax (highestC, (float) (base * octaveC * ratio));

        const float angle = (position * params.spread + 1.0f)
                              * 0.25f * juce::MathConstants<float>::pi;
        panL[i] = std::cos (angle);
        panR[i] = std::sin (angle);
    }

    subDelta = (base * 0.5) / rate;

    // FM adds side bands that reach above the carrier, so use a darker table
    // when FM is in use. Without FM the table stays bright.
    const bool fmInUse = params.aOn && params.bOn
                           && (params.fmA > 0.01f || params.fmB > 0.01f);
    const int fmExtra = fmInUse ? 1 : 0;

    mipA = juce::jmin (WavetableData::numMips - 1,
                       WavetableData::mipForFrequency (highestA * 1.01f, rate) + fmExtra);
    mipB = juce::jmin (WavetableData::numMips - 1,
                       WavetableData::mipForFrequency (highestB * 1.01f, rate) + fmExtra);
    mipC = juce::jmin (WavetableData::numMips - 1,
                       WavetableData::mipForFrequency (highestC * 1.01f, rate));
}

float WispVoice::cutoffForLfo (float value) const
{
    const float key = std::pow (2.0f, params.filterKeytrack * (float) (midiNote - 60) / 12.0f);
    return params.cutoff * key * std::pow (2.0f, params.filterAmount * value * 6.0f);
}

void WispVoice::setFilterCutoff (float hz)
{
    filter.setCutoff (juce::jlimit (20.0f, 18000.0f, hz));
}

void WispVoice::setParams (const SynthParams& newParams)
{
    params = newParams;
    params.filterMode = juce::jlimit (0, 5, params.filterMode);

    if (params.table != nullptr)
        table = params.table;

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
                           juce::SynthesiserSound*, int currentPitchWheelPosition)
{
    midiNote = juce::jlimit (0, 127, midiNoteNumber);
    noteFrequency = noteFrequencyFor (midiNote);
    targetFrequency = noteFrequency;
    pitchBendSemitones = ((double) currentPitchWheelPosition - 8192.0)
                           / 8192.0 * 2.0;

    // Glide from the last note when the time is above zero.
    if (params.glide > 0.0001f && lastNoteFrequency > 1.0)
        currentFrequency = lastNoteFrequency;
    else
        currentFrequency = targetFrequency;

    lastNoteFrequency = targetFrequency;

    noteGain = juce::jlimit (0.0f, 1.0f, velocity);

    updateUnison();

    // Stagger the copies, so a fresh note does not start as one loud spike.
    for (int i = 0; i < unisonCount; ++i)
    {
        phaseA[i] = (double) i / (double) unisonCount;
        phaseB[i] = (double) i / (double) unisonCount + 0.25;
        phaseC[i] = (double) i / (double) unisonCount + 0.5;
    }

    subPhase = 0.0;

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

void WispVoice::pitchWheelMoved (int newValue)
{
    pitchBendSemitones = ((double) newValue - 8192.0) / 8192.0 * 2.0;
    updateUnison();
}

void WispVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples)
{
    const int numChannels = outputBuffer.getNumChannels();

    if (numChannels == 0 || numSamples <= 0 || table == nullptr)
    {
        if (table == nullptr)
            clearCurrentNote();

        return;
    }

    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;

    // Glide: move the current frequency towards the target once per block. A
    // block is short, so the steps are smooth.
    if (params.glide > 0.0001f && std::abs (targetFrequency - currentFrequency) > 0.01)
    {
        const double coefficient = 1.0 - std::exp (-(double) numSamples
                                                    / (params.glide * rate));
        currentFrequency += (targetFrequency - currentFrequency) * coefficient;

        if (std::abs (targetFrequency - currentFrequency) < 0.01)
            currentFrequency = targetFrequency;

        updateUnison();
    }

    float* left  = outputBuffer.getWritePointer (0, startSample);
    float* right = numChannels > 1 ? outputBuffer.getWritePointer (1, startSample) : nullptr;

    const int numFrames = table->getNumFrames();
    const float frameA = params.shapeA * (float) (numFrames - 1);
    const float frameB = params.shapeB * (float) (numFrames - 1);
    const float frameC = params.shapeC * (float) (numFrames - 1);

    const bool aOn = params.aOn;
    const bool bOn = params.bOn;
    const bool cOn = params.cOn;

    const float levelA = aOn ? params.levelA : 0.0f;
    const float levelB = bOn ? params.levelB : 0.0f;
    const float levelC = cOn ? params.levelC : 0.0f;

    // Constant power pan for each oscillator.
    const float angleA = (juce::jlimit (-1.0f, 1.0f, params.panA) * 0.5f + 0.5f)
                           * 0.5f * juce::MathConstants<float>::pi;
    const float angleB = (juce::jlimit (-1.0f, 1.0f, params.panB) * 0.5f + 0.5f)
                           * 0.5f * juce::MathConstants<float>::pi;

    const float panAL = std::cos (angleA), panAR = std::sin (angleA);
    const float panBL = std::cos (angleB), panBR = std::sin (angleB);

    const float angleC = (juce::jlimit (-1.0f, 1.0f, params.panC) * 0.5f + 0.5f)
                           * 0.5f * juce::MathConstants<float>::pi;
    const float panCL = std::cos (angleC), panCR = std::sin (angleC);

    const float subLevel = juce::jlimit (0.0f, 1.0f, params.subLevel);
    const float noiseLevel = juce::jlimit (0.0f, 1.0f, params.noiseLevel);
    const float drive = juce::jlimit (0.0f, 1.0f, params.filterDrive);
    const float driveGain = 1.0f + drive * 8.0f;
    const float driveMakeup = 1.0f / (1.0f + drive * 2.5f);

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

            const float modB = depthA > 0.0f ? table->sample (mipB, frameB, phaseNowB) : 0.0f;
            const float modA = depthB > 0.0f ? table->sample (mipA, frameA, phaseNowA) : 0.0f;

            const float a = table->sample (mipA, frameA, wrapPhase (phaseNowA + modB * depthA));
            const float b = table->sample (mipB, frameB, wrapPhase (phaseNowB + modA * depthB));
            const float c = levelC > 0.0f ? table->sample (mipC, frameC, (float) phaseC[u]) : 0.0f;

            const float mixL = a * levelA * panAL + b * levelB * panBL + c * levelC * panCL;
            const float mixR = a * levelA * panAR + b * levelB * panBR + c * levelC * panCR;

            rawL += mixL * panL[u];
            rawR += mixR * panR[u];

            phaseA[u] += deltaA[u];
            if (phaseA[u] >= 1.0)
                phaseA[u] -= 1.0;

            phaseB[u] += deltaB[u];
            if (phaseB[u] >= 1.0)
                phaseB[u] -= 1.0;

            phaseC[u] += deltaC[u];
            if (phaseC[u] >= 1.0)
                phaseC[u] -= 1.0;
        }

        // Sub sine, one octave below the note, and white noise.
        if (subLevel > 0.0001f)
        {
            const float sub = (float) std::sin (subPhase
                                * juce::MathConstants<double>::twoPi) * subLevel * 0.55f;
            rawL += sub;
            rawR += sub;

            subPhase += subDelta;
            if (subPhase >= 1.0)
                subPhase -= 1.0;
        }

        if (noiseLevel > 0.0001f)
        {
            rawL += (noiseRandom.nextFloat() * 2.0f - 1.0f) * noiseLevel * 0.35f;
            rawR += (noiseRandom.nextFloat() * 2.0f - 1.0f) * noiseLevel * 0.35f;
        }

        rawL *= gain;
        rawR *= gain;

        if (params.filterOn)
        {
            // Drive pushes the filter input and the makeup gain keeps the level.
            if (drive > 0.0001f)
            {
                rawL = std::tanh (rawL * driveGain) * driveMakeup;
                rawR = std::tanh (rawR * driveGain) * driveMakeup;
            }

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
    defaultTable = WavetableData::builtIn();
    params.table = defaultTable;

    synth.addSound (new WispSound());

    constexpr int numVoices = 16;
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new WispVoice (freeLfoPhase, lastNoteFrequency));

    synth.setNoteStealingEnabled (true);
}

void SynthEngine::prepare (double sampleRate, int maximumBlockSize)
{
    const auto rate = sampleRate > 0.0 ? sampleRate : 44100.0;
    lfoSampleRate = rate;
    freeLfoPhase = 0.0;
    lastNoteFrequency = 0.0;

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

    if (params.table == nullptr)
        params.table = defaultTable;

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
