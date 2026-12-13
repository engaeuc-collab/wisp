#include "Arpeggiator.h"

namespace
{
    // Step length in beats for each rate in the menu.
    const double stepBeats[] { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    constexpr int numRates = (int) (sizeof (stepBeats) / sizeof (stepBeats[0]));
}

//==============================================================================
Arpeggiator::Arpeggiator()
{
    random.setSeed ((juce::int64) (juce::Time::getMillisecondCounterHiRes() * 1000.0));
}

void Arpeggiator::prepare (double sampleRate)
{
    rate = sampleRate > 0.0 ? sampleRate : 44100.0;
    reset();
}

void Arpeggiator::reset()
{
    clearHeld();
    pattern.clear();
    stepIndex = 0;
    displayStep = 0;
    activeNote = -1;
    noteOffCountdown = 0;
    samplesToNextStep = 0.0;
    wasOn = false;
}

void Arpeggiator::setParams (const ArpParams& newParams)
{
    const bool patternChanged = newParams.mode != params.mode
                                  || newParams.octaves != params.octaves;

    params = newParams;
    params.mode = juce::jlimit (0, 4, params.mode);
    params.rate = juce::jlimit (0, numRates - 1, params.rate);
    params.octaves = juce::jlimit (1, 4, params.octaves);
    params.gate = juce::jlimit (0.05f, 1.0f, params.gate);
    params.swing = juce::jlimit (0.0f, 0.45f, params.swing);

    if (patternChanged)
        rebuildPattern();
}

void Arpeggiator::clearHeld()
{
    held.clear();
}

void Arpeggiator::rebuildPattern()
{
    pattern.clear();

    if (held.empty())
        return;

    std::vector<int> base (held);

    if (params.mode != 4)   // 4 is "as played"
        std::sort (base.begin(), base.end());

    std::vector<int> expanded;

    for (int octave = 0; octave < params.octaves; ++octave)
        for (int note : base)
        {
            const int value = note + octave * 12;

            if (value <= 127)
                expanded.push_back (value);
        }

    if (params.mode == 1)   // down
    {
        pattern.assign (expanded.rbegin(), expanded.rend());
        return;
    }

    if (params.mode == 2 && expanded.size() > 1)   // up-down
    {
        pattern = expanded;

        for (int i = (int) expanded.size() - 2; i >= 1; --i)
            pattern.push_back (expanded[(size_t) i]);

        return;
    }

    pattern = std::move (expanded);
}

int Arpeggiator::pickNote()
{
    if (pattern.empty())
        return -1;

    if (params.mode == 3)   // random
        return pattern[(size_t) random.nextInt ((int) pattern.size())];

    return pattern[(size_t) (stepIndex % (int) pattern.size())];
}

void Arpeggiator::stopActiveNote (juce::MidiBuffer& out, int samplePosition)
{
    if (activeNote >= 0)
    {
        out.addEvent (juce::MidiMessage::noteOff (channel, activeNote), samplePosition);
        activeNote = -1;
    }

    noteOffCountdown = 0;
}

void Arpeggiator::startStep (juce::MidiBuffer& out, int samplePosition)
{
    const int note = pickNote();

    if (note < 0)
        return;

    out.addEvent (juce::MidiMessage::noteOn (channel, note, (juce::uint8) 100),
                  samplePosition);
    activeNote = note;
}

void Arpeggiator::process (juce::MidiBuffer& midi, int numSamples, double bpm)
{
    if (numSamples <= 0)
        return;

    juce::MidiBuffer out;
    const bool turningOn = params.on && ! wasOn;
    const bool turningOff = ! params.on && wasOn;

    if (turningOff)
    {
        stopActiveNote (out, 0);
        samplesToNextStep = 0.0;
        stepIndex = 0;
        displayStep = 0;
    }

    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();

        if (message.isNoteOnOrOff())
        {
            const int note = message.getNoteNumber();
            channel = juce::jlimit (1, 16, message.getChannel());

            const bool wasEmpty = held.empty();

            if (message.isNoteOn())
            {
                if (std::find (held.begin(), held.end(), note) == held.end())
                    held.push_back (note);
            }
            else
            {
                held.erase (std::remove (held.begin(), held.end(), note), held.end());
            }

            rebuildPattern();

            if (params.on)
            {
                if (wasEmpty && ! held.empty())
                {
                    // The first note of a new chord starts the pattern again.
                    samplesToNextStep = 0.0;
                    stepIndex = 0;
                }

                if (held.empty())
                {
                    stopActiveNote (out, metadata.samplePosition);
                    samplesToNextStep = 0.0;
                    stepIndex = 0;
                }
            }
            else
            {
                out.addEvent (message, metadata.samplePosition);
            }
        }
        else if (message.isAllNotesOff() || message.isAllSoundOff())
        {
            clearHeld();
            pattern.clear();
            stopActiveNote (out, metadata.samplePosition);
            samplesToNextStep = 0.0;
            stepIndex = 0;
            out.addEvent (message, metadata.samplePosition);
        }
        else
        {
            out.addEvent (message, metadata.samplePosition);
        }
    }

    if (turningOn)
    {
        // Notes that were already sounding went straight to the synth before
        // the arp came on. Stop them, then start the pattern.
        for (const int note : held)
            out.addEvent (juce::MidiMessage::noteOff (channel, note), 0);

        samplesToNextStep = 0.0;
        stepIndex = 0;
        displayStep = 0;
    }

    if (params.on)
    {
        const double beats = stepBeats[params.rate];
        const double base = 60.0 / juce::jlimit (20.0, 300.0, bpm) * beats
                             * rate;

        for (int i = 0; i < numSamples; ++i)
        {
            if (noteOffCountdown > 0 && --noteOffCountdown == 0)
                stopActiveNote (out, i);

            if (samplesToNextStep <= 0.0)
            {
                if (activeNote >= 0)
                    stopActiveNote (out, i);

                if (! pattern.empty())
                {
                    startStep (out, i);

                    const bool swung = (stepIndex % 2) == 1;
                    const double length = base * (swung ? 1.0 + params.swing
                                                       : 1.0 - params.swing);
                    noteOffCountdown = juce::jlimit (1, juce::jmax (1, (int) length - 1),
                                                     (int) (length * params.gate));
                    displayStep = stepIndex % 16;
                }

                const bool swung = (stepIndex % 2) == 1;
                samplesToNextStep += base * (swung ? 1.0 + params.swing
                                                   : 1.0 - params.swing);
                ++stepIndex;
            }

            samplesToNextStep -= 1.0;
        }
    }

    wasOn = params.on;
    midi.swapWith (out);
}
