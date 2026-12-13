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

    juce::AudioParameterFloatAttributes centsAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (value, 1) + " ct"; });
    }

    juce::AudioParameterFloatAttributes lfoRateAttribute()
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int)
            {
                if (value < 1.0f)  return juce::String (value, 4) + " Hz";
                if (value < 10.0f) return juce::String (value, 2) + " Hz";
                return juce::String (value, 1) + " Hz";
            });
    }

    using FloatParam = juce::AudioParameterFloat;
    using IntParam   = juce::AudioParameterInt;
    using ChoiceParam = juce::AudioParameterChoice;

    const juce::StringArray waveFxNames   { "Clean", "Soft Clip", "Fold", "Asym", "Crush" };
    const juce::StringArray filterModes   { "LP12", "LP24", "HP12", "HP24", "BP12", "BP24",
                                            "Notch12", "Notch24", "Peak12", "Peak24",
                                            "AllPass12", "AllPass24" };
    const juce::StringArray distModes     { "Soft", "Hard", "Fold", "Asym", "Crush", "Downsample" };
    const juce::StringArray voiceFilterModes { "Low Pass", "Band Pass", "Comb", "High Pass",
                                               "High Notch", "Band Notch" };

    const juce::StringArray lfoDivisions { "32 bars", "16 bars", "8 bars", "4 bars", "2 bars",
                                           "1 bar", "1/2", "1/4", "1/8", "1/16", "1/25" };

    // Length of one LFO cycle in bars, for each division above.
    const float lfoDivisionBars[] { 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f,
                                    0.125f, 0.0625f, 0.04f };

    const juce::StringArray lfoFeels { "Straight", "Triplet", "Dotted" };
    const juce::StringArray lfoModes { "Free", "Retrigger", "Envelope" };
    const juce::StringArray arpModes { "Up", "Down", "Up-Down", "Random", "As Played" };
    const juce::StringArray arpRates { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };

    //==========================================================================
    // Factory sounds. A preset is a list of plain parameter values plus an FX
    // chain. Every sound starts from the parameter defaults, so a preset is
    // the same each time you pick it.
    struct PresetValue
    {
        const char* id;
        float value;
    };

    struct FactoryPreset
    {
        const char* name;
        std::vector<PresetValue> values;
        std::vector<int> chain;
    };

    const std::vector<FactoryPreset>& factoryPresets()
    {
        static const std::vector<FactoryPreset> presets {
            { "Init",
              {},
              { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },

            { "Warm Pad",
              { { "a_shape", 30.0f }, { "a_level", 70.0f }, { "a_pan", -15.0f },
                { "b_shape", 55.0f }, { "b_level", 55.0f }, { "b_pan", 15.0f },
                { "b_oct", -1.0f },
                { "c_on", 1.0f }, { "c_shape", 20.0f }, { "c_level", 30.0f },
                { "c_oct", -1.0f }, { "c_pan", 20.0f },
                { "cutoff", 2400.0f }, { "resonance", 22.0f },
                { "attack", 450.0f }, { "decay", 900.0f }, { "sustain", 75.0f },
                { "release", 1400.0f }, { "filterAmount", 18.0f },
                { "lfo_sync", 1.0f }, { "lfo_div", 5.0f }, { "lfo_mode", 1.0f },
                { "unison", 7.0f }, { "detune", 18.0f }, { "spread", 80.0f },
                { "sub_level", 18.0f }, { "volume", -8.0f },
                { "chorus_mix", 45.0f }, { "phaser_mix", 20.0f },
                { "delay_mix", 25.0f }, { "reverb_mix", 45.0f } },
              { 3, 2, 7, 8 } },

            { "Hyper Saw",
              { { "a_shape", 78.0f }, { "a_level", 75.0f },
                { "b_shape", 100.0f }, { "b_level", 45.0f }, { "b_pan", 10.0f },
                { "c_on", 1.0f }, { "c_shape", 100.0f }, { "c_level", 35.0f },
                { "c_oct", 1.0f }, { "c_pan", -20.0f },
                { "cutoff", 11000.0f }, { "resonance", 15.0f },
                { "attack", 5.0f }, { "decay", 400.0f }, { "sustain", 70.0f },
                { "release", 300.0f },
                { "unison", 8.0f }, { "detune", 28.0f }, { "spread", 95.0f },
                { "sub_level", 25.0f }, { "volume", -9.0f },
                { "hyper_width", 80.0f }, { "hyper_mix", 55.0f },
                { "chorus_mix", 25.0f }, { "delay_mix", 15.0f },
                { "reverb_mix", 20.0f } },
              { 9, 3, 7, 8 } },

            { "Pluck",
              { { "a_shape", 45.0f }, { "b_shape", 15.0f }, { "b_level", 30.0f },
                { "b_oct", 1.0f },
                { "cutoff", 3200.0f }, { "resonance", 35.0f },
                { "attack", 1.0f }, { "decay", 220.0f }, { "sustain", 8.0f },
                { "release", 260.0f }, { "filterAmount", 55.0f },
                { "arp_on", 1.0f }, { "arp_mode", 0.0f }, { "arp_rate", 3.0f },
                { "arp_octaves", 2.0f }, { "arp_gate", 45.0f }, { "arp_swing", 10.0f },
                { "lfo_sync", 1.0f }, { "lfo_div", 8.0f }, { "lfo_mode", 1.0f },
                { "unison", 3.0f }, { "detune", 8.0f }, { "spread", 45.0f },
                { "sub_level", 10.0f }, { "volume", -7.0f },
                { "delay_mix", 28.0f }, { "delay_feedback", 35.0f },
                { "reverb_mix", 25.0f } },
              { 7, 8 } },

            { "Sub Bass",
              { { "a_shape", 0.0f }, { "a_level", 85.0f }, { "a_oct", -1.0f },
                { "b_shape", 60.0f }, { "b_level", 30.0f }, { "b_oct", -1.0f },
                { "cutoff", 800.0f }, { "resonance", 25.0f },
                { "attack", 2.0f }, { "decay", 300.0f }, { "sustain", 80.0f },
                { "release", 180.0f }, { "filter_drive", 35.0f },
                { "filter_key", 30.0f },
                { "unison", 2.0f }, { "detune", 6.0f }, { "spread", 20.0f },
                { "sub_level", 95.0f }, { "glide", 35.0f }, { "volume", -5.0f },
                { "dist_mix", 35.0f },
                { "comp_mix", 50.0f }, { "comp_thresh", -18.0f } },
              { 4, 6 } },

            { "Glass Keys",
              { { "a_shape", 10.0f }, { "a_level", 70.0f },
                { "b_shape", 25.0f }, { "b_level", 30.0f }, { "a_fm", 25.0f },
                { "cutoff", 9000.0f }, { "resonance", 12.0f },
                { "attack", 3.0f }, { "decay", 700.0f }, { "sustain", 40.0f },
                { "release", 900.0f },
                { "unison", 3.0f }, { "detune", 9.0f }, { "spread", 60.0f },
                { "sub_level", 12.0f }, { "volume", -8.0f },
                { "chorus_mix", 30.0f }, { "delay_mix", 22.0f },
                { "reverb_mix", 38.0f } },
              { 3, 7, 8 } },

            { "Growl",
              { { "a_shape", 35.0f }, { "a_fm", 55.0f },
                { "b_shape", 60.0f }, { "b_level", 55.0f },
                { "cutoff", 1800.0f }, { "resonance", 45.0f },
                { "attack", 5.0f }, { "decay", 400.0f }, { "sustain", 65.0f },
                { "release", 300.0f }, { "filterAmount", 45.0f },
                { "filter_drive", 65.0f },
                { "lfo_sync", 1.0f }, { "lfo_div", 8.0f }, { "lfo_mode", 1.0f },
                { "unison", 3.0f }, { "detune", 12.0f }, { "sub_level", 30.0f },
                { "volume", -8.0f },
                { "dist_mix", 45.0f }, { "phaser_mix", 30.0f },
                { "fxfilter_cutoff", 4000.0f }, { "fxfilter_mix", 35.0f },
                { "reverb_mix", 18.0f } },
              { 4, 2, 1, 8 } },

            { "Noise Sweep",
              { { "a_shape", 50.0f }, { "a_level", 25.0f },
                { "noise_level", 65.0f }, { "sub_level", 15.0f },
                { "cutoff", 1200.0f }, { "resonance", 30.0f },
                { "filter_mode", 1.0f },
                { "attack", 700.0f }, { "decay", 1500.0f }, { "sustain", 80.0f },
                { "release", 1800.0f }, { "filterAmount", 80.0f },
                { "lfo_sync", 1.0f }, { "lfo_div", 4.0f }, { "lfo_mode", 1.0f },
                { "unison", 2.0f }, { "spread", 70.0f }, { "volume", -9.0f },
                { "reverb_mix", 55.0f }, { "delay_mix", 30.0f } },
              { 8, 7 } }
        };

        return presets;
    }

    juce::String lfoShapeToString (const LfoShape& shape)
    {
        juce::String text;

        for (int i = 0; i < shape.count; ++i)
            text << (i > 0 ? ";" : "")
                 << juce::String (shape.points[i].x, 4) << ","
                 << juce::String (shape.points[i].y, 4);

        return text;
    }

    bool lfoShapeFromString (const juce::String& text, LfoShape& shape)
    {
        if (text.isEmpty())
            return false;

        LfoShape loaded;
        loaded.count = 0;

        for (const auto& pair : juce::StringArray::fromTokens (text, ";", ""))
        {
            const auto numbers = juce::StringArray::fromTokens (pair, ",", "");

            if (numbers.size() != 2 || loaded.count >= LfoShape::maxPoints)
                continue;

            loaded.points[loaded.count++] = { numbers[0].getFloatValue(),
                                              numbers[1].getFloatValue() };
        }

        if (loaded.count < 2)
            return false;

        loaded.sanitise();
        shape = loaded;
        return true;
    }
}

//==============================================================================
WispProcessor::WispProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    defaultWavetable = WavetableData::builtIn();
    wavetable = defaultWavetable;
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

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "a_fine", 1 }, "Fine A",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, centsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "a_on", 1 }, "OSC A On", true));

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

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "b_fine", 1 }, "Fine B",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, centsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "b_on", 1 }, "OSC B On", true));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "b_wavefx", 1 }, "Wave FX B", waveFxNames, 0));

    // ---- Oscillator C --------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "c_shape", 1 }, "Shape C",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 25.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "c_level", 1 }, "Level C",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 40.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "c_pan", 1 }, "Pan C",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, panAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "c_oct", 1 }, "Octave C",
        juce::NormalisableRange<float> (-2.0f, 2.0f, 1.0f), 0.0f, octaveAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "c_fine", 1 }, "Fine C",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, centsAttribute()));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "c_on", 1 }, "OSC C On", false));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "c_wavefx", 1 }, "Wave FX C", waveFxNames, 0));

    // ---- Voice filter and envelopes -----------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "cutoff", 1 }, "Cutoff",
        juce::NormalisableRange<float> (20.0f, 18000.0f, 0.0f, 0.30f), 6000.0f, hertzAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "resonance", 1 }, "Resonance",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 10.0f, percentAttribute()));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "filter_mode", 1 }, "Filter Shape", voiceFilterModes, 0));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "filter_on", 1 }, "Filter On", true));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "filterAmount", 1 }, "LFO Amount",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "filter_drive", 1 }, "Filter Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "filter_key", 1 }, "Filter Keytrack",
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

    // ---- LFO ----------------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "lfo_rate", 1 }, "LFO Rate",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f, 3.0f), 6.2f, lfoRateAttribute()));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "lfo_sync", 1 }, "LFO BPM Sync", true));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "lfo_div", 1 }, "LFO Division", lfoDivisions, 7));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "lfo_feel", 1 }, "LFO Feel", lfoFeels, 0));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "lfo_mode", 1 }, "LFO Mode", lfoModes, 0));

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
        juce::ParameterID { "sub_level", 1 }, "Sub Level",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "noise_level", 1 }, "Noise Level",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "glide", 1 }, "Glide",
        juce::NormalisableRange<float> (0.0f, 2000.0f, 0.0f, 0.35f), 0.0f, millisecondsAttribute()));

    // ---- Arpeggiator ---------------------------------------------------------
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "arp_on", 1 }, "Arpeggiator On", false));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "arp_mode", 1 }, "Arp Mode", arpModes, 0));

    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { "arp_rate", 1 }, "Arp Rate", arpRates, 3));

    layout.add (std::make_unique<IntParam> (
        juce::ParameterID { "arp_octaves", 1 }, "Arp Octaves", 1, 4, 1));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "arp_gate", 1 }, "Arp Gate",
        juce::NormalisableRange<float> (5.0f, 100.0f, 1.0f), 60.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "arp_swing", 1 }, "Arp Swing",
        juce::NormalisableRange<float> (0.0f, 45.0f, 1.0f), 0.0f, percentAttribute()));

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

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "fxfilter_on", 1 }, "Filter Section On", true));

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

    // ---- MIX: flanger --------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "flanger_rate", 1 }, "Flanger Rate",
        juce::NormalisableRange<float> (0.05f, 8.0f, 0.01f, 0.4f), 0.30f, rateAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "flanger_depth", 1 }, "Flanger Depth",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "flanger_mix", 1 }, "Flanger Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    // ---- MIX: bit crusher ----------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "crush_bits", 1 }, "Crush Bits",
        juce::NormalisableRange<float> (1.0f, 16.0f, 1.0f), 8.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return juce::String (juce::roundToInt (value)) + " bit"; })));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "crush_rate", 1 }, "Crush Rate",
        juce::NormalisableRange<float> (1.0f, 64.0f, 1.0f), 4.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int) { return "1/" + juce::String (juce::roundToInt (value)); })));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "crush_mix", 1 }, "Crush Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    // ---- MIX: hyper width ----------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "hyper_width", 1 }, "Hyper Width",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, percentAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "hyper_rate", 1 }, "Hyper Rate",
        juce::NormalisableRange<float> (0.05f, 2.0f, 0.01f, 0.5f), 0.20f, rateAttribute()));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "hyper_mix", 1 }, "Hyper Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percentAttribute()));

    // ---- FX rack ------------------------------------------------------------
    // Slot 0 is the first effect in the chain. A value of 0 is an empty slot.
    // The value is the effect type plus one.
    for (int i = 0; i < FxRack::numTypes; ++i)
        layout.add (std::make_unique<IntParam> (
            juce::ParameterID { "fx_slot" + juce::String (i), 1 },
            "FX Slot " + juce::String (i + 1), 0, FxRack::numTypes, 0));

    // Bypass for each effect. fxfilter_on already exists above.
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "gate_on", 1 }, "Spectral Gate On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "phaser_on", 1 }, "Phaser On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "chorus_on", 1 }, "Chorus On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "dist_on", 1 }, "Distortion On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "eq_on", 1 }, "EQ On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "comp_on", 1 }, "Compressor On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "delay_on", 1 }, "Delay On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "reverb_on", 1 }, "Reverb On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "flanger_on", 1 }, "Flanger On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "crush_on", 1 }, "Bit Crusher On", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "hyper_on", 1 }, "Hyper On", true));

    return layout;
}

//==============================================================================
SynthParams WispProcessor::readSynthParams() const
{
    SynthParams p;

    p.aOn = apvts.getRawParameterValue ("a_on")->load() > 0.5f;
    p.shapeA = apvts.getRawParameterValue ("a_shape")->load() * 0.01f;
    p.levelA = apvts.getRawParameterValue ("a_level")->load() * 0.01f;
    p.panA   = apvts.getRawParameterValue ("a_pan")->load() * 0.01f;
    p.octA   = apvts.getRawParameterValue ("a_oct")->load();
    p.fineA  = apvts.getRawParameterValue ("a_fine")->load();
    p.fmA    = apvts.getRawParameterValue ("a_fm")->load() * 0.01f;

    p.bOn = apvts.getRawParameterValue ("b_on")->load() > 0.5f;
    p.shapeB = apvts.getRawParameterValue ("b_shape")->load() * 0.01f;
    p.levelB = apvts.getRawParameterValue ("b_level")->load() * 0.01f;
    p.panB   = apvts.getRawParameterValue ("b_pan")->load() * 0.01f;
    p.octB   = apvts.getRawParameterValue ("b_oct")->load();
    p.fineB  = apvts.getRawParameterValue ("b_fine")->load();
    p.fmB    = apvts.getRawParameterValue ("b_fm")->load() * 0.01f;

    p.cOn    = apvts.getRawParameterValue ("c_on")->load() > 0.5f;
    p.shapeC = apvts.getRawParameterValue ("c_shape")->load() * 0.01f;
    p.levelC = apvts.getRawParameterValue ("c_level")->load() * 0.01f;
    p.panC   = apvts.getRawParameterValue ("c_pan")->load() * 0.01f;
    p.octC   = apvts.getRawParameterValue ("c_oct")->load();
    p.fineC  = apvts.getRawParameterValue ("c_fine")->load();

    p.cutoff    = apvts.getRawParameterValue ("cutoff")->load();
    p.resonance = 0.05f + apvts.getRawParameterValue ("resonance")->load() * 0.009f;
    p.filterMode = (int) apvts.getRawParameterValue ("filter_mode")->load();
    p.filterOn   = apvts.getRawParameterValue ("filter_on")->load() > 0.5f;
    p.attack    = apvts.getRawParameterValue ("attack")->load() * 0.001f;
    p.decay     = apvts.getRawParameterValue ("decay")->load() * 0.001f;
    p.sustain   = apvts.getRawParameterValue ("sustain")->load() * 0.01f;
    p.release   = apvts.getRawParameterValue ("release")->load() * 0.001f;

    p.filterAmount = apvts.getRawParameterValue ("filterAmount")->load() * 0.01f;
    p.filterDrive = apvts.getRawParameterValue ("filter_drive")->load() * 0.01f;
    p.filterKeytrack = apvts.getRawParameterValue ("filter_key")->load() * 0.01f;

    // The rate knob holds Hz, or a note division when BPM sync is on.
    if (apvts.getRawParameterValue ("lfo_sync")->load() > 0.5f)
    {
        const int div  = juce::jlimit (0, 10, (int) apvts.getRawParameterValue ("lfo_div")->load());
        const int feel = (int) apvts.getRawParameterValue ("lfo_feel")->load();

        float periodBars = lfoDivisionBars[div];

        if (feel == 1)       periodBars *= 2.0f / 3.0f;   // triplet: shorter
        else if (feel == 2)  periodBars *= 1.5f;          // dotted: longer

        // A bar is four beats, so there are bpm / 240 bars per second.
        const double bpm = juce::jlimit (20.0, 300.0, hostBpm.load());
        p.lfoHz = (float) ((bpm / 240.0) / periodBars);
    }
    else
    {
        p.lfoHz = apvts.getRawParameterValue ("lfo_rate")->load();
    }

    p.lfoMode = (int) apvts.getRawParameterValue ("lfo_mode")->load();

    {
        const juce::SpinLock::ScopedLockType lock (shapeLock);
        p.lfo = lfoShape;
        p.table = wavetable;
    }

    p.unison = (int) apvts.getRawParameterValue ("unison")->load();
    p.detune = apvts.getRawParameterValue ("detune")->load();
    p.spread = apvts.getRawParameterValue ("spread")->load() * 0.01f;

    p.subLevel   = apvts.getRawParameterValue ("sub_level")->load() * 0.01f;
    p.noiseLevel = apvts.getRawParameterValue ("noise_level")->load() * 0.01f;
    p.glide      = apvts.getRawParameterValue ("glide")->load() * 0.001f;

    return p;
}

ArpParams WispProcessor::readArpParams() const
{
    ArpParams a;

    a.on = apvts.getRawParameterValue ("arp_on")->load() > 0.5f;
    a.mode = (int) apvts.getRawParameterValue ("arp_mode")->load();
    a.rate = (int) apvts.getRawParameterValue ("arp_rate")->load();
    a.octaves = (int) apvts.getRawParameterValue ("arp_octaves")->load();
    a.gate = apvts.getRawParameterValue ("arp_gate")->load() * 0.01f;
    a.swing = apvts.getRawParameterValue ("arp_swing")->load() * 0.01f;

    return a;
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

    fx.flangerRate  = apvts.getRawParameterValue ("flanger_rate")->load();
    fx.flangerDepth = apvts.getRawParameterValue ("flanger_depth")->load() * 0.01f;
    fx.flangerMix   = apvts.getRawParameterValue ("flanger_mix")->load() * 0.01f;

    fx.crushBits = apvts.getRawParameterValue ("crush_bits")->load();
    fx.crushDownsample = juce::jmax (1.0f, apvts.getRawParameterValue ("crush_rate")->load());
    fx.crushMix = apvts.getRawParameterValue ("crush_mix")->load() * 0.01f;

    fx.hyperWidth = apvts.getRawParameterValue ("hyper_width")->load() * 0.01f;
    fx.hyperRate  = apvts.getRawParameterValue ("hyper_rate")->load();
    fx.hyperMix   = apvts.getRawParameterValue ("hyper_mix")->load() * 0.01f;

    // The rack order and the bypass switches.
    for (int i = 0; i < FxRack::numTypes; ++i)
    {
        const auto* slot = apvts.getRawParameterValue ("fx_slot" + juce::String (i));
        fx.order[i] = slot != nullptr ? (int) slot->load() - 1 : -1;
    }

    for (int i = 0; i < FxRack::numTypes; ++i)
        fx.bypass[i] = apvts.getRawParameterValue (FxRack::bypassParameter (i))->load() > 0.5f;

    return fx;
}

//==============================================================================
void WispProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto rate = sampleRate > 0.0 ? sampleRate : 44100.0;

    engine.allNotesOff();
    engine.prepare (rate, samplesPerBlock);
    engine.setParams (readSynthParams());

    arp.prepare (rate);
    arp.setParams (readArpParams());
    arpStep.store (0);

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
    arp.reset();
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

    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            if (const auto bpm = position->getBpm())
                hostBpm.store (*bpm);

    arp.setParams (readArpParams());
    arp.process (midiMessages, numSamples, hostBpm.load());
    arpStep.store (arp.getStep());

    engine.setParams (readSynthParams());
    engine.process (buffer, midiMessages);

    lfoPhase.store ((float) engine.getLfoPhase());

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
int WispProcessor::getNumPrograms()
{
    return (int) factoryPresets().size();
}

void WispProcessor::setCurrentProgram (int index)
{
    loadFactoryPreset (juce::jlimit (0, getNumPrograms() - 1, index));
}

const juce::String WispProcessor::getProgramName (int index)
{
    const auto& presets = factoryPresets();

    if (index < 0 || index >= (int) presets.size())
        return {};

    return presets[(size_t) index].name;
}

void WispProcessor::setParameterValue (const char* id, float value)
{
    if (auto* param = apvts.getParameter (id))
    {
        const auto range = param->getNormalisableRange();
        const float clamped = range.snapToLegalValue (
            juce::jlimit (range.start, range.end, value));
        param->setValueNotifyingHost (param->convertTo0to1 (clamped));
    }
}

void WispProcessor::setFxChain (const std::vector<int>& chain)
{
    for (int i = 0; i < FxRack::numTypes; ++i)
        setParameterValue (("fx_slot" + juce::String (i)).toRawUTF8(), 0.0f);

    for (size_t i = 0; i < chain.size() && i < (size_t) FxRack::numTypes; ++i)
        setParameterValue (("fx_slot" + juce::String ((int) i)).toRawUTF8(),
                           (float) (chain[i] + 1));
}

void WispProcessor::loadFactoryPreset (int index)
{
    const auto& presets = factoryPresets();

    if (index < 0 || index >= (int) presets.size())
        return;

    // Start from the defaults, so no value stays from the old sound.
    for (auto* param : getParameters())
        param->setValueNotifyingHost (param->getDefaultValue());

    setLfoShape (LfoShape());

    for (const auto& value : presets[(size_t) index].values)
        setParameterValue (value.id, value.value);

    setFxChain (presets[(size_t) index].chain);
    currentProgram = index;
}

//==============================================================================
juce::AudioProcessorEditor* WispProcessor::createEditor()
{
    return new WispEditor (*this);
}

//==============================================================================
void WispProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // The curve and the wavetable have no parameter IDs, so they travel as
    // state properties. The built-in table is not saved: it is always there.
    std::shared_ptr<const WavetableData> tableCopy;
    bool custom = false;

    {
        const juce::SpinLock::ScopedLockType lock (shapeLock);
        tableCopy = wavetable;
        custom = customWavetable;
    }

    apvts.state.setProperty ("lfoShape", lfoShapeToString (getLfoShape()), nullptr);
    apvts.state.setProperty ("wavetable", custom && tableCopy != nullptr
                                               ? tableCopy->toBase64() : juce::String(),
                            nullptr);
    apvts.state.setProperty ("program", currentProgram, nullptr);

    if (auto state = apvts.copyState().createXml())
        copyXmlToBinary (*state, destData);
}

void WispProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    // Projects from before the FX rack have no chain. Give them the full chain
    // in the old order, so their effects keep working.
    bool hasRack = false;

    for (auto* child : xml->getChildIterator())
        if (child->hasTagName ("PARAM") && child->getStringAttribute ("id") == "fx_slot0")
            hasRack = true;

    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    currentProgram = juce::jlimit (0, getNumPrograms() - 1,
                                   (int) apvts.state.getProperty ("program", 0));

    if (! hasRack)
        for (int i = 0; i < FxRack::numTypes; ++i)
            if (auto* param = apvts.getParameter ("fx_slot" + juce::String (i)))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) (i + 1)));

    LfoShape loaded;
    if (lfoShapeFromString (apvts.state.getProperty ("lfoShape").toString(), loaded))
        setLfoShape (loaded);

    const auto storedTable = apvts.state.getProperty ("wavetable").toString();
    auto table = storedTable.isNotEmpty() ? WavetableData::fromBase64 (storedTable) : nullptr;
    const bool custom = table != nullptr;

    if (table == nullptr)
        table = defaultWavetable;

    {
        const juce::SpinLock::ScopedLockType lock (shapeLock);
        wavetable = table;
        customWavetable = custom;
    }

    wavetableVersion.fetch_add (1);
}

//==============================================================================
LfoShape WispProcessor::getLfoShape() const
{
    const juce::SpinLock::ScopedLockType lock (shapeLock);
    return lfoShape;
}

void WispProcessor::setLfoShape (const LfoShape& shape)
{
    auto copy = shape;
    copy.sanitise();

    {
        const juce::SpinLock::ScopedLockType lock (shapeLock);
        lfoShape = copy;
    }

    shapeVersion.fetch_add (1);
}

//==============================================================================
std::shared_ptr<const WavetableData> WispProcessor::getWavetable() const
{
    const juce::SpinLock::ScopedLockType lock (shapeLock);
    return wavetable;
}

juce::String WispProcessor::getWavetableName() const
{
    const juce::SpinLock::ScopedLockType lock (shapeLock);
    return wavetable != nullptr ? wavetable->getName() : juce::String();
}

juce::String WispProcessor::loadWavetableFile (const juce::File& file)
{
    juce::String error;
    auto loaded = WavetableData::fromWavFile (file, error);

    if (loaded == nullptr)
        return error.isNotEmpty() ? error : juce::String ("Cannot read this file");

    {
        const juce::SpinLock::ScopedLockType lock (shapeLock);
        wavetable = loaded;
        customWavetable = true;
    }

    wavetableVersion.fetch_add (1);
    return {};
}

void WispProcessor::resetWavetable()
{
    {
        const juce::SpinLock::ScopedLockType lock (shapeLock);
        wavetable = defaultWavetable;
        customWavetable = false;
    }

    wavetableVersion.fetch_add (1);
}

//==============================================================================
// The VST3 and Standalone wrappers call this to make the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WispProcessor();
}
