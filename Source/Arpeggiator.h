#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <vector>

//==============================================================================
/** Settings for the arpeggiator. */
struct ArpParams
{
    bool  on = false;
    int   mode = 0;       // 0 up, 1 down, 2 up-down, 3 random, 4 as played
    int   rate = 3;       // index into the step table below, default 1/16
    int   octaves = 1;    // 1 .. 4
    float gate = 0.6f;    // 0.05 .. 1
    float swing = 0.0f;   // 0 .. 0.45, 0 is straight
};

//==============================================================================
/** Turns held notes into a tempo sync pattern.

    The arp takes the note events out of the MIDI stream and puts its own note
    events back in. All other events pass through. The step clock uses the host
    tempo, so the pattern follows the song.
*/
class Arpeggiator
{
public:
    Arpeggiator();

    void prepare (double sampleRate);
    void reset();

    void setParams (const ArpParams& newParams);
    void process (juce::MidiBuffer& midi, int numSamples, double bpm);

    /** Step counter for the display, 0 .. 15. */
    int getStep() const noexcept { return displayStep; }

    /** Number of notes in the current pattern. */
    int getPatternSize() const noexcept { return (int) pattern.size(); }

private:
    void rebuildPattern();
    int pickNote();
    void startStep (juce::MidiBuffer& out, int samplePosition);
    void stopActiveNote (juce::MidiBuffer& out, int samplePosition);
    void clearHeld();

    ArpParams params;
    double rate = 44100.0;

    std::vector<int> held;       // in the order the keys went down
    std::vector<int> pattern;    // the notes the arp plays, with octaves
    int stepIndex = 0;
    int displayStep = 0;
    int activeNote = -1;
    int noteOffCountdown = 0;
    double samplesToNextStep = 0.0;
    int channel = 1;
    bool wasOn = false;
    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Arpeggiator)
};
