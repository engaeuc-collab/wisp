#include "MixEffects.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    /** One TPT state variable filter stage: low, band and high outputs. */
    struct SvfStage
    {
        double ic1 = 0.0, ic2 = 0.0;

        void reset() noexcept { ic1 = ic2 = 0.0; }

        void process (double v0, double g, double k,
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
    };

    /** 12 filter modes, in the order the UI lists them. */
    struct SvfFilter
    {
        std::array<std::array<SvfStage, 2>, 2> stages {};

        void reset()
        {
            for (auto& channel : stages)
                for (auto& stage : channel)
                    stage.reset();
        }

        void processSample (int channel, float input, int mode,
                            float cutoff, float resonance, double sampleRate,
                            float& out) noexcept
        {
            const double nyquist = sampleRate * 0.5;
            const double hz = juce::jlimit (20.0, nyquist * 0.98, (double) cutoff);
            const double g = std::tan (kPi * hz / sampleRate);

            const double q = 0.5 + juce::jlimit (0.0f, 1.0f, resonance) * 19.5;
            const double k1 = 1.0 / q;
            const double k2 = 1.0 / 0.70710678;

            const int base = juce::jlimit (0, 5, mode / 2);
            const bool secondStage = (mode % 2) == 1;

            double lp = 0.0, bp = 0.0, hp = 0.0;
            stages[(size_t) channel][0].process (input, g, k1, lp, bp, hp);

            double value = select (base, lp, bp, hp, k1);

            if (secondStage)
            {
                double lp2 = 0.0, bp2 = 0.0, hp2 = 0.0;
                stages[(size_t) channel][1].process (value, g, k2, lp2, bp2, hp2);
                value = select (base, lp2, bp2, hp2, k2);
            }

            out = (float) value;
        }

    private:
        static double select (int base, double lp, double bp, double hp, double k) noexcept
        {
            switch (base)
            {
                case 0: return lp;
                case 1: return hp;
                case 2: return bp;
                case 3: return lp + hp;              // notch
                case 4: return lp - hp;              // peak
                case 5: return lp + hp - k * bp;     // all pass
                default: return lp;
            }
        }
    };

    /** Sample rate reduction state for the distortion. */
    struct HoldState
    {
        float held = 0.0f;
        int counter = 0;
        void reset() noexcept { held = 0.0f; counter = 0; }
    };
}

//==============================================================================
struct MixEffects::Impl
{
    static constexpr int gateFftOrder = 9;
    static constexpr int gateFftSize  = 1 << gateFftOrder;   // 512
    static constexpr int gateHop      = gateFftSize / 2;     // 256
    static constexpr int gateDelay    = 512;                 // wet latency, samples

    double sampleRate = 44100.0;
    int maxBlock = 512;
    FxParams params;

    juce::AudioBuffer<float> work, dry;

    // -------------------------------------------------------------------------
    // Spectral gate.
    juce::dsp::FFT fft { gateFftOrder };
    // normalise must be false: a normalised Hann window has a peak of 2, and
    // two of them would amplify the signal by 4. A plain Hann window sums to
    // exactly 1 at 50% overlap, so the overlap-add below is unity gain.
    juce::dsp::WindowingFunction<float> window { (size_t) gateFftSize,
                                                 juce::dsp::WindowingFunction<float>::hann,
                                                 false };
    static constexpr int gateBins = gateFftSize / 2;

    // One spectrum per channel, so the gate can use a stereo linked gain.
    std::array<std::vector<float>, 2> spectrum { std::vector<float> ((size_t) gateFftSize * 2, 0.0f),
                                                 std::vector<float> ((size_t) gateFftSize * 2, 0.0f) };
    std::array<std::vector<float>, 2> history { std::vector<float> (gateHop, 0.0f),
                                                std::vector<float> (gateHop, 0.0f) };
    std::array<std::vector<float>, 2> hopIn  { std::vector<float> (gateHop, 0.0f),
                                               std::vector<float> (gateHop, 0.0f) };
    std::array<std::vector<float>, 2> emitBuf { std::vector<float> (gateHop, 0.0f),
                                                std::vector<float> (gateHop, 0.0f) };
    // Output accumulator. Each gated frame is added here in full, and two
    // overlapping Hann frames sum to one.
    std::array<std::vector<float>, 2> ola { std::vector<float> ((size_t) gateFftSize, 0.0f),
                                            std::vector<float> ((size_t) gateFftSize, 0.0f) };
    std::array<std::vector<float>, 2> dryDelay { std::vector<float> (gateDelay, 0.0f),
                                                 std::vector<float> (gateDelay, 0.0f) };
    std::vector<float> gateGain = std::vector<float> ((size_t) gateBins, 0.0f);
    std::vector<float> gateLevel = std::vector<float> ((size_t) gateBins, 0.0f);

    int hopCount = 0, emitPos = 0, dryPos = 0;
    bool hasEmit = false;

    // -------------------------------------------------------------------------
    // Filter.
    SvfFilter filter;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterCutoff;

    // Phaser.
    std::array<std::array<float, 6>, 2> phaserState {};
    float phaserPhase = 0.0f;

    // Chorus.
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> chorusDelay { 48000 };
    float chorusPhase = 0.0f;

    // Distortion.
    std::array<HoldState, 2> hold;
    std::array<float, 2> toneLowPass {};

    // EQ.
    static constexpr int numEqBands = 3;
    std::array<std::array<juce::dsp::IIR::Filter<float>, numEqBands>, 2> eqFilters;
    float lastEqGains[numEqBands] { -1000.0f, -1000.0f, -1000.0f };

    // Compressor.
    std::array<std::array<float, 2>, 3> compEnv {};
    juce::dsp::LinkwitzRileyFilter<float> splitLow, splitHigh;

    // Delay.
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine { 48000 };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> delayTime;

    // Reverb.
    juce::Reverb reverb;

    // Flanger.
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> flangerDelay { 48000 };
    std::array<float, 2> flangerFeedback {};
    float flangerPhase = 0.0f;

    // Bit crusher.
    std::array<float, 2> crushHeld {};
    int crushCounter = 0;

    // Hyper.
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> hyperDelay { 48000 };
    float hyperPhase = 0.0f;

    // -------------------------------------------------------------------------
    void prepare (double newSampleRate, int maximumBlockSize)
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
        maxBlock = juce::jmax (64, maximumBlockSize);

        work.setSize (2, maxBlock);
        dry.setSize (2, maxBlock);

        filterCutoff.reset (sampleRate, 0.02);

        chorusDelay.setMaximumDelayInSamples ((int) (sampleRate * 0.08) + 4);
        juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
        chorusDelay.prepare (spec);
        chorusDelay.setDelay (0.015f * (float) sampleRate);

        delayLine.setMaximumDelayInSamples ((int) sampleRate + 8);
        delayLine.prepare (spec);
        delayTime.reset (sampleRate, 0.05);
        delayTime.setCurrentAndTargetValue (0.3f * (float) sampleRate);

        flangerDelay.setMaximumDelayInSamples ((int) (sampleRate * 0.04) + 8);
        flangerDelay.prepare (spec);

        hyperDelay.setMaximumDelayInSamples ((int) (sampleRate * 0.06) + 8);
        hyperDelay.prepare (spec);

        for (auto& channel : eqFilters)
            for (auto& filter : channel)
                filter.prepare (spec);

        splitLow.prepare (spec);
        splitHigh.prepare (spec);
        splitLow.setCutoffFrequency (200.0f);
        splitHigh.setCutoffFrequency (2000.0f);

        reverb.setSampleRate (sampleRate);

        reset();
    }

    void reset()
    {
        for (auto& channel : history)  std::fill (channel.begin(), channel.end(), 0.0f);
        for (auto& channel : hopIn)    std::fill (channel.begin(), channel.end(), 0.0f);
        for (auto& channel : emitBuf)  std::fill (channel.begin(), channel.end(), 0.0f);
        for (auto& channel : ola)      std::fill (channel.begin(), channel.end(), 0.0f);
        for (auto& channel : dryDelay) std::fill (channel.begin(), channel.end(), 0.0f);
        std::fill (gateGain.begin(), gateGain.end(), 0.0f);
        std::fill (gateLevel.begin(), gateLevel.end(), 0.0f);

        hopCount = emitPos = dryPos = 0;
        hasEmit = false;

        filter.reset();

        for (auto& channel : phaserState)
            std::fill (channel.begin(), channel.end(), 0.0f);
        phaserPhase = 0.0f;

        chorusDelay.reset();
        chorusPhase = 0.0f;

        for (auto& state : hold) state.reset();
        toneLowPass.fill (0.0f);

        for (auto& channel : eqFilters)
            for (auto& filter : channel)
                filter.reset();
        for (auto& gain : lastEqGains) gain = -1000.0f;

        for (auto& band : compEnv)
            std::fill (band.begin(), band.end(), 0.0f);

        splitLow.reset();
        splitHigh.reset();

        delayLine.reset();
        delayTime.setCurrentAndTargetValue (juce::jlimit (1.0f, 1000.0f, params.delayTimeMs)
                                              * 0.001f * (float) sampleRate);

        flangerDelay.reset();
        flangerFeedback.fill (0.0f);
        flangerPhase = 0.0f;

        crushHeld.fill (0.0f);
        crushCounter = 0;

        hyperDelay.reset();
        hyperPhase = 0.0f;

        reverb.reset();

        for (int ch = 0; ch < 2; ++ch)
        {
            work.clear (ch, 0, work.getNumSamples());
            dry.clear (ch, 0, dry.getNumSamples());
        }
    }

    //==========================================================================
    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples <= 0 || numChannels <= 0)
            return;

        juce::ScopedNoDenormals noDenormals;

        for (int start = 0; start < numSamples; start += maxBlock)
        {
            const int len = juce::jmin (maxBlock, numSamples - start);

            for (int ch = 0; ch < 2; ++ch)
            {
                const int source = juce::jmin (ch, numChannels - 1);
                work.copyFrom (ch, 0, buffer, source, start, len);
            }

            processChunk (len);

            if (numChannels == 1)
            {
                auto* dst = buffer.getWritePointer (0, start);
                const auto* left = work.getReadPointer (0);
                const auto* right = work.getReadPointer (1);

                for (int i = 0; i < len; ++i)
                    dst[i] = 0.5f * (left[i] + right[i]);
            }
            else
            {
                for (int ch = 0; ch < 2; ++ch)
                    buffer.copyFrom (ch, start, work, ch, 0, len);
            }
        }
    }

    //==========================================================================
    void processChunk (int numSamples)
    {
        for (int i = 0; i < FxRack::numTypes; ++i)
        {
            const int type = params.order[i];

            if (type < 0 || type >= FxRack::numTypes || params.bypass[type])
                continue;

            switch (type)
            {
                case FxRack::gate:       applyGate (numSamples); break;
                case FxRack::filter:     applyFilter (numSamples); break;
                case FxRack::phaser:     applyPhaser (numSamples); break;
                case FxRack::chorus:     applyChorus (numSamples); break;
                case FxRack::distortion: applyDistortion (numSamples); break;
                case FxRack::eq:         applyEq (numSamples); break;
                case FxRack::compressor: applyCompressor (numSamples); break;
                case FxRack::delay:      applyDelay (numSamples); break;
                case FxRack::reverb:     applyReverb (numSamples); break;
                case FxRack::flanger:    applyFlanger (numSamples); break;
                case FxRack::bitcrush:   applyBitCrush (numSamples); break;
                case FxRack::hyper:      applyHyper (numSamples); break;
                default: break;
            }
        }
    }

    //==========================================================================
    /** Amplitude of one FFT bin. A full scale sine reads about 1.0. */
    static float binMagnitude (const std::vector<float>& data, int bin) noexcept
    {
        const float re = data[(size_t) (2 * bin)];
        const float im = data[(size_t) (2 * bin + 1)];
        return std::sqrt (re * re + im * im) * 4.0f / (float) gateFftSize;
    }

    void computeGateHop (float thresholdDb, float release)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& data = spectrum[(size_t) ch];
            std::fill (data.begin(), data.end(), 0.0f);

            for (int i = 0; i < gateHop; ++i)
            {
                data[(size_t) i] = history[(size_t) ch][(size_t) i];
                data[(size_t) (gateHop + i)] = hopIn[(size_t) ch][(size_t) i];
            }

            window.multiplyWithWindowingTable (data.data(), (size_t) gateFftSize);
            fft.performRealOnlyForwardTransform (data.data(), true);
        }

        for (int b = 0; b < gateBins; ++b)
        {
            // Link the channels: the louder side keeps the bin open.
            const float magnitude = juce::jmax (binMagnitude (spectrum[0], b),
                                                binMagnitude (spectrum[1], b));

            // Hold the peak for a short time, so the gate does not chatter.
            float& level = gateLevel[(size_t) b];
            level = magnitude > level ? magnitude : level + release * (magnitude - level);

            // Soft knee of 6 dB around the threshold.
            const float levelDb = juce::Decibels::gainToDecibels (level, -100.0f);
            const float target = juce::jlimit (0.0f, 1.0f,
                                               (levelDb - thresholdDb + 3.0f) / 6.0f);

            float& gain = gateGain[(size_t) b];
            const float coefficient = target > gain ? 0.8f : release;
            gain += coefficient * (target - gain);
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            auto& data = spectrum[(size_t) ch];

            for (int b = 0; b < gateBins; ++b)
            {
                data[(size_t) (2 * b)] *= gateGain[(size_t) b];
                data[(size_t) (2 * b + 1)] *= gateGain[(size_t) b];
            }

            fft.performRealOnlyInverseTransform (data.data());

            auto& acc = ola[(size_t) ch];

            for (int i = 0; i < gateFftSize; ++i)
                acc[(size_t) i] += data[(size_t) i];

            // Take one hop out, then move the rest of the accumulator down.
            for (int i = 0; i < gateHop; ++i)
            {
                emitBuf[(size_t) ch][(size_t) i] = acc[(size_t) i];
                acc[(size_t) i] = acc[(size_t) (i + gateHop)];
                acc[(size_t) (i + gateHop)] = 0.0f;
            }

            std::copy (hopIn[(size_t) ch].begin(), hopIn[(size_t) ch].end(),
                       history[(size_t) ch].begin());
        }
    }

    void applyGate (int numSamples)
    {
        if (params.gateMix <= 0.0001f)
            return;

        const float thresholdDb = juce::jlimit (-100.0f, 0.0f, params.gateThresholdDb);
        const float smooth = juce::jlimit (0.0f, 1.0f, params.gateSmooth);

        // Per hop release. Low smooth closes fast, high smooth holds longer.
        const float release = 0.5f - smooth * 0.45f;
        const float mix = juce::jlimit (0.0f, 1.0f, params.gateMix);

        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const float input = work.getSample (ch, i);

                hopIn[(size_t) ch][(size_t) hopCount] = input;

                const float delayedDry = dryDelay[(size_t) ch][(size_t) dryPos];
                dryDelay[(size_t) ch][(size_t) dryPos] = input;

                const float wet = hasEmit ? emitBuf[(size_t) ch][(size_t) (emitPos % gateHop)] : 0.0f;
                const float out = delayedDry + mix * (wet - delayedDry);

                work.setSample (ch, i, out);
            }

            dryPos = (dryPos + 1) % gateDelay;

            if (++emitPos >= gateHop)
                emitPos = 0;

            if (++hopCount >= gateHop)
            {
                computeGateHop (thresholdDb, release);
                hasEmit = true;
                hopCount = 0;
            }
        }
    }

    //==========================================================================
    void applyFilter (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.filterMix);

        if (mix <= 0.0001f)
            return;

        const int mode = juce::jlimit (0, 11, params.filterMode);
        const float resonance = juce::jlimit (0.0f, 1.0f, params.filterReso);

        filterCutoff.setTargetValue (juce::jlimit (20.0f, 18000.0f, params.filterCutoff));

        for (int i = 0; i < numSamples; ++i)
        {
            const float cutoff = filterCutoff.getNextValue();

            for (int ch = 0; ch < 2; ++ch)
            {
                const float input = work.getSample (ch, i);
                float wet = 0.0f;
                filter.processSample (ch, input, mode, cutoff, resonance, sampleRate, wet);
                work.setSample (ch, i, input + mix * (wet - input));
            }
        }
    }

    //==========================================================================
    void applyPhaser (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.phaserMix);

        if (mix <= 0.0001f)
            return;

        const float rate = juce::jlimit (0.01f, 10.0f, params.phaserRate);
        const float depth = juce::jlimit (0.0f, 1.0f, params.phaserDepth);
        const float increment = rate / (float) sampleRate;
        constexpr float feedback = 0.5f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float lfo = 0.5f + 0.5f * std::sin (phaserPhase * juce::MathConstants<float>::twoPi);
            const float frequency = 200.0f * std::pow (20.0f, depth * lfo);
            const float tangent = std::tan (kPi * juce::jlimit (20.0f, (float) sampleRate * 0.45f, frequency)
                                              / (float) sampleRate);
            const float coefficient = (tangent - 1.0f) / (tangent + 1.0f);

            for (int ch = 0; ch < 2; ++ch)
            {
                const float input = work.getSample (ch, i);
                float value = input + feedback * phaserState[(size_t) ch][5];

                for (int stage = 0; stage < 6; ++stage)
                {
                    const float state = phaserState[(size_t) ch][(size_t) stage];
                    const float out = coefficient * value + state;
                    phaserState[(size_t) ch][(size_t) stage] = value - coefficient * out;
                    value = out;
                }

                work.setSample (ch, i, input + mix * (value - input));
            }

            phaserPhase += increment;
            if (phaserPhase >= 1.0f)
                phaserPhase -= 1.0f;
        }
    }

    //==========================================================================
    void applyChorus (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.chorusMix);

        if (mix <= 0.0001f)
            return;

        const float rate = juce::jlimit (0.01f, 10.0f, params.chorusRate);
        const float depthMs = 2.0f + juce::jlimit (0.0f, 1.0f, params.chorusDepth) * 8.0f;
        const float baseMs = 15.0f;
        const float increment = rate / (float) sampleRate;

        for (int i = 0; i < numSamples; ++i)
        {
            const float leftLfo = 0.5f + 0.5f * std::sin (chorusPhase * juce::MathConstants<float>::twoPi);
            const float rightLfo = 0.5f + 0.5f * std::sin ((chorusPhase + 0.25f)
                                                           * juce::MathConstants<float>::twoPi);

            for (int ch = 0; ch < 2; ++ch)
            {
                const float input = work.getSample (ch, i);
                const float lfo = ch == 0 ? leftLfo : rightLfo;
                const float delaySamples = (baseMs + depthMs * lfo) * 0.001f * (float) sampleRate;

                chorusDelay.setDelay (delaySamples);
                chorusDelay.pushSample (ch, input);
                const float wet = chorusDelay.popSample (ch);

                work.setSample (ch, i, input + mix * (wet - input));
            }

            chorusPhase += increment;
            if (chorusPhase >= 1.0f)
                chorusPhase -= 1.0f;
        }
    }

    //==========================================================================
    float distort (float input, int mode, float drive, int ch) noexcept
    {
        const float gain = 1.0f + drive * 20.0f;
        const float driven = input * gain;

        switch (mode)
        {
            case 0: return std::tanh (driven);
            case 1: return juce::jlimit (-1.0f, 1.0f, driven);
            case 2: return std::sin (juce::jlimit (-8.0f, 8.0f, driven) * kPi * 0.5f);
            case 3: return driven >= 0.0f ? std::tanh (driven) : 0.5f * std::tanh (driven * 0.4f);
            case 4:
            {
                const float bits = 16.0f - drive * 14.0f;
                const float steps = std::pow (2.0f, juce::jmax (2.0f, bits) - 1.0f);
                return std::round (juce::jlimit (-1.0f, 1.0f, driven) * steps) / steps;
            }
            case 5:
            {
                auto& state = hold[(size_t) ch];
                const int holdLength = 1 + (int) (drive * 40.0f);

                if (state.counter <= 0)
                {
                    state.held = input;
                    state.counter = holdLength;
                }

                --state.counter;
                return state.held;
            }
            default: return std::tanh (driven);
        }
    }

    void applyDistortion (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.distMix);

        if (mix <= 0.0001f)
            return;

        const int mode = juce::jlimit (0, 5, params.distMode);
        const float drive = juce::jlimit (0.0f, 1.0f, params.distDrive);
        const float tone = juce::jlimit (-1.0f, 1.0f, params.distTone);
        const float trim = 1.0f / (1.0f + drive * 2.0f);
        constexpr float toneCoefficient = 0.12f;

        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const float input = work.getSample (ch, i);
                const float shaped = distort (input, mode, drive, ch) * trim;

                auto& low = toneLowPass[(size_t) ch];
                low += toneCoefficient * (shaped - low);

                const float dark = low;
                const float bright = shaped + (shaped - low);
                const float toned = tone < 0.0f
                                      ? dark + (shaped - dark) * (1.0f + tone)
                                      : shaped + (bright - shaped) * tone;

                work.setSample (ch, i, input + mix * (toned - input));
            }
        }
    }

    //==========================================================================
    void updateEqCoefficients()
    {
        const float gains[numEqBands] = { params.eqLowDb, params.eqMidDb, params.eqHighDb };

        for (int band = 0; band < numEqBands; ++band)
        {
            if (std::abs (gains[band] - lastEqGains[band]) < 0.01f)
                continue;

            lastEqGains[band] = gains[band];
            const float gain = juce::Decibels::decibelsToGain (gains[band]);

            for (int ch = 0; ch < 2; ++ch)
            {
                auto& filter = eqFilters[(size_t) ch][(size_t) band];

                switch (band)
                {
                    case 0: filter.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowShelf (sampleRate, 200.0f, 0.7f, gain); break;
                    case 1: filter.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sampleRate, 1000.0f, 0.8f, gain); break;
                    default: filter.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighShelf (sampleRate, 4000.0f, 0.7f, gain); break;
                }
            }
        }
    }

    void applyEq (int numSamples)
    {
        updateEqCoefficients();

        if (std::abs (params.eqLowDb) < 0.01f
            && std::abs (params.eqMidDb) < 0.01f
            && std::abs (params.eqHighDb) < 0.01f)
            return;

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* data = work.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                float value = data[i];

                for (auto& filter : eqFilters[(size_t) ch])
                    value = filter.processSample (value);

                data[i] = value;
            }
        }
    }

    //==========================================================================
    float compressSample (float input, float& env, float thresholdDb, float ratio) noexcept
    {
        const float attack = std::exp (-1.0f / (0.005f * (float) sampleRate));
        const float release = std::exp (-1.0f / (0.150f * (float) sampleRate));
        const float level = std::abs (input);

        env = level > env ? attack * env + (1.0f - attack) * level
                          : release * env + (1.0f - release) * level;

        const float levelDb = 20.0f * std::log10 (env + 1.0e-9f);
        const float over = levelDb - thresholdDb;
        constexpr float knee = 3.0f;

        float reduction = 0.0f;

        if (over > knee)
        {
            reduction = over * (1.0f - 1.0f / ratio);
        }
        else if (over > -knee)
        {
            const float t = (over + knee) / (2.0f * knee);
            reduction = over * (1.0f - 1.0f / ratio) * t * t;
        }

        const float makeupDb = reduction * 0.5f;
        return input * juce::Decibels::decibelsToGain (makeupDb - reduction);
    }

    void applyCompressor (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.compMix);

        if (mix <= 0.0001f)
            return;

        const float threshold = juce::jlimit (-60.0f, 0.0f, params.compThresholdDb);
        const float ratio = juce::jlimit (1.0f, 20.0f, params.compRatio);

        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const float input = work.getSample (ch, i);
                float wet = input;

                if (params.compMultiband)
                {
                    float low = 0.0f, high = 0.0f, mid = 0.0f, top = 0.0f;

                    splitLow.processSample (ch, input, low, high);
                    splitHigh.processSample (ch, high, mid, top);

                    low = compressSample (low, compEnv[0][(size_t) ch], threshold, ratio);
                    mid = compressSample (mid, compEnv[1][(size_t) ch], threshold, ratio);
                    top = compressSample (top, compEnv[2][(size_t) ch], threshold, ratio);

                    wet = low + mid + top;
                }
                else
                {
                    wet = compressSample (input, compEnv[0][(size_t) ch], threshold, ratio);
                }

                work.setSample (ch, i, input + mix * (wet - input));
            }
        }
    }

    //==========================================================================
    void applyDelay (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.delayMix);

        if (mix <= 0.0001f)
            return;

        const float feedback = juce::jlimit (0.0f, 0.95f, params.delayFeedback);
        delayTime.setTargetValue (juce::jlimit (1.0f, 1000.0f, params.delayTimeMs)
                                    * 0.001f * (float) sampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            const float delaySamples = delayTime.getNextValue();

            for (int ch = 0; ch < 2; ++ch)
            {
                const float input = work.getSample (ch, i);

                delayLine.setDelay (delaySamples);
                delayLine.pushSample (ch, input + lastDelayOut[(size_t) ch] * feedback);
                const float wet = delayLine.popSample (ch);

                lastDelayOut[(size_t) ch] = wet;
                work.setSample (ch, i, input + mix * (wet - input));
            }
        }
    }

    std::array<float, 2> lastDelayOut {};

    //==========================================================================
    void applyFlanger (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.flangerMix);

        if (mix <= 0.0001f)
            return;

        const float rate = juce::jlimit (0.01f, 10.0f, params.flangerRate);
        const float depth = juce::jlimit (0.0f, 1.0f, params.flangerDepth);
        const float increment = rate / (float) sampleRate;
        const float feedback = 0.25f + depth * 0.45f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float leftLfo = 0.5f + 0.5f * std::sin (flangerPhase
                                                          * juce::MathConstants<float>::twoPi);
            const float rightLfo = 0.5f + 0.5f * std::sin ((flangerPhase + 0.25f)
                                                           * juce::MathConstants<float>::twoPi);

            for (int ch = 0; ch < 2; ++ch)
            {
                const float input = work.getSample (ch, i);
                const float lfo = ch == 0 ? leftLfo : rightLfo;
                const float delaySamples = (0.6f + depth * 7.0f * lfo) * 0.001f
                                             * (float) sampleRate;

                flangerDelay.setDelay (delaySamples);
                flangerDelay.pushSample (ch, input + flangerFeedback[(size_t) ch] * feedback);
                const float wet = flangerDelay.popSample (ch);
                flangerFeedback[(size_t) ch] = wet;

                work.setSample (ch, i, input + mix * 0.7f * (wet - input));
            }

            flangerPhase += increment;
            if (flangerPhase >= 1.0f)
                flangerPhase -= 1.0f;
        }
    }

    //==========================================================================
    void applyBitCrush (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.crushMix);

        if (mix <= 0.0001f)
            return;

        const float bits = juce::jlimit (1.0f, 16.0f, params.crushBits);
        const float steps = std::pow (2.0f, bits - 1.0f);
        const int hold = juce::jlimit (1, 64, juce::roundToInt (params.crushDownsample));

        for (int i = 0; i < numSamples; ++i)
        {
            if (crushCounter <= 0)
            {
                crushHeld[0] = work.getSample (0, i);
                crushHeld[1] = work.getSample (1, i);
                crushCounter = hold;
            }

            for (int ch = 0; ch < 2; ++ch)
            {
                const float input = work.getSample (ch, i);
                const float quantised = std::round (juce::jlimit (-1.0f, 1.0f, crushHeld[(size_t) ch])
                                                      * steps) / steps;
                work.setSample (ch, i, input + mix * (quantised - input));
            }

            --crushCounter;
        }
    }

    //==========================================================================
    void applyHyper (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.hyperMix);

        if (mix <= 0.0001f)
            return;

        const float width = juce::jlimit (0.0f, 1.0f, params.hyperWidth);
        const float rate = juce::jlimit (0.01f, 5.0f, params.hyperRate);
        const float increment = rate / (float) sampleRate;
        const float baseMs = 4.0f + width * 8.0f;
        const float sweepMs = 1.5f + width * 3.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float lfoL = std::sin (hyperPhase * juce::MathConstants<float>::twoPi);
            const float lfoR = std::sin ((hyperPhase + 0.33f) * juce::MathConstants<float>::twoPi);

            const float inputL = work.getSample (0, i);
            const float inputR = work.getSample (1, i);
            const float mid = 0.5f * (inputL + inputR);
            const float side = 0.5f * (inputL - inputR);

            hyperDelay.setDelay ((baseMs + sweepMs * lfoL) * 0.001f * (float) sampleRate);
            hyperDelay.pushSample (0, inputL);
            const float wetL = hyperDelay.popSample (0);

            hyperDelay.setDelay ((baseMs - sweepMs * lfoR) * 0.001f * (float) sampleRate);
            hyperDelay.pushSample (1, inputR);
            const float wetR = hyperDelay.popSample (1);

            const float wideSide = side * (1.0f + width * 1.8f);
            const float tapSide = 0.5f * (wetL - wetR) * width;
            const float outL = mid + wideSide + tapSide;
            const float outR = mid - wideSide - tapSide;

            work.setSample (0, i, inputL + mix * (outL - inputL));
            work.setSample (1, i, inputR + mix * (outR - inputR));

            hyperPhase += increment;
            if (hyperPhase >= 1.0f)
                hyperPhase -= 1.0f;
        }
    }

    //==========================================================================
    void applyReverb (int numSamples)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, params.reverbMix);

        if (mix <= 0.0001f)
            return;

        juce::Reverb::Parameters reverbParams;
        reverbParams.roomSize = juce::jlimit (0.0f, 1.0f, params.reverbSize);
        reverbParams.damping = juce::jlimit (0.0f, 1.0f, params.reverbDamp);
        reverbParams.wetLevel = 1.0f;
        reverbParams.dryLevel = 0.0f;
        reverbParams.width = 1.0f;
        reverbParams.freezeMode = 0.0f;
        reverb.setParameters (reverbParams);

        auto* left = work.getWritePointer (0);
        auto* right = work.getWritePointer (1);

        // Keep the dry signal, then let the reverb replace the buffer.
        for (int i = 0; i < numSamples; ++i)
        {
            dry.setSample (0, i, left[i]);
            dry.setSample (1, i, right[i]);
        }

        reverb.processStereo (left, right, numSamples);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* data = work.getWritePointer (ch);
            const auto* dryData = dry.getReadPointer (ch);

            for (int i = 0; i < numSamples; ++i)
                data[i] = dryData[i] + mix * (data[i] - dryData[i]);
        }
    }
};

//==============================================================================
MixEffects::MixEffects() : impl (std::make_unique<Impl>()) {}
MixEffects::~MixEffects() = default;

void MixEffects::prepare (double sampleRate, int maximumBlockSize)
{
    impl->prepare (sampleRate, maximumBlockSize);
}

void MixEffects::reset()
{
    impl->reset();
}

void MixEffects::setParams (const FxParams& params)
{
    impl->params = params;
}

void MixEffects::process (juce::AudioBuffer<float>& buffer)
{
    impl->process (buffer);
}
