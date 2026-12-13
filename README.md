# Wisp

A wavetable synth for FL Studio (VST3). It is built with JUCE 8 and C++.
It has three wavetable oscillators with cross FM, a sub and a noise source, a
voice filter with drive, a drawn LFO, an amp envelope, a tempo-synced
arpeggiator and unison. It also has eight factory presets and an FX rack with
twelve effects. You can load your own WAV wavetables. The window has four
season themes.

## What it does

* **Three oscillators (A, B and C).** Each has Shape, Level, Pan, Octave and
  Fine (cents). A and B also have FM. C is an independent third source, off by
  default. The built-in table morphs from a sine to a triangle, a saw, a square
  and a bright saw.
* **Load your own wavetable.** Click **LOAD WAV** in the OSC A panel, or drop a
  WAV or AIFF file anywhere on the window. The file is cut into single cycle
  frames. Up to eight frames are used, spread over the whole file, so a big
  wavetable still moves through all of its sound. The table is normalised and
  band limited for each pitch. **RESET** goes back to the built-in table. The
  loaded table is saved in the FL Studio project.
* **Oscillator on/off.** The round power button in each OSC panel switches that
  oscillator off. An off oscillator makes no sound and cannot modulate another
  one. OSC A, OSC B and OSC C make five sound sources together with SUB and
  NOISE, as in Serum 2.
* **Cross FM.** The FM knob of OSC A sets how much OSC B moves OSC A. The FM
  knob of OSC B sets how much OSC A moves OSC B. Both can run at the same time.
  Both oscillators must be on for FM.
* **WAVE FX.** A menu under each wave display: Clean, Soft Clip, Fold, Asym,
  Crush. These only change the picture of the wave. The sound does not change.
* **3D wave displays.** The frames sit in a glowing stack with depth. The frame
  under the Shape knob is drawn bright in front. The picture moves all the
  time: the wave flows, the glow pulses, the stack breathes and light rings
  turn behind it. The table name is shown in the corner.
* **Sub and noise.** The **SUB** knob adds a sine one octave below the note.
  The **NOISE** knob adds white noise. Both go through the amp envelope and the
  filter.
* **Fine tune.** The **FINE** knob moves each oscillator up to 100 cents up or
  down.
* **Glide.** The **GLIDE** knob makes a new note start at the pitch of the last
  note and slide to its own pitch. 0 ms is off.
* **Pitch bend.** The pitch wheel works with a range of two semitones.
* **Unison.** Up to 8 copies per oscillator per voice, with detune and stereo
  spread.
* **16 voices**, with note stealing when all 16 are busy.
* **Voice filter.** One filter per voice with Cutoff, Reso, LFO amount, Drive
  and Key. Six shapes: Low Pass, Band Pass, Comb, High Pass, High Notch and
  Band Notch. Click the filter curve, or use the menu in the top right of the
  panel, to pick a shape. The power button next to the menu switches the whole
  voice filter off.
* **Filter drive.** **DRIVE** pushes the filter input and adds a warm, thick
  sound.
* **Filter keytrack.** **KEY** moves the cutoff with the note. At 100 % the
  cutoff follows the keyboard one octave for one octave.
* **LFO.** A drawn LFO moves the filter cutoff. The **LFO AMT** knob in the
  FILTER panel sets how far it moves, up to 6 octaves up or down.
* **LFO curve.** Double-click the curve to add a point. Double-click a point to
  remove it. Drag a point to move it. The first and last point stay at the ends.
  The curve runs from left to right and repeats.
* **LFO rate.** **BPM SYNC** is on by default and the rate is 1/4 bar at the
  project tempo. The list runs from 32 bars down to 1/25. Turn BPM SYNC off to
  use the **RATE** knob in Hz: 0.0000 to 100.0, default 6.2. The **FEEL** menu
  makes a synced rate straight, triplet or dotted.
* **LFO modes.** Free runs all the time. Retrigger starts at the start of each
  note. Envelope runs once per note and holds the last value.
* **Eight factory presets.** Pick one in the **PRESET** menu in the top bar, or
  use the **<** and **>** buttons. Init, Warm Pad, Hyper Saw, Pluck, Sub Bass,
  Glass Keys, Growl and Noise Sweep. A preset sets the knobs, the LFO and its
  own FX chain. The chosen preset number is saved with the project.
* **Save and load your own sounds.** The **PRESET** menu also holds **Save
  preset...** and **Load preset...**. A `.wisp` preset file keeps every knob,
  the LFO curve, the wavetable and the FX chain.
* **Arpeggiator.** The **ARP** page turns held notes into a tempo-synced
  pattern. Pick Up, Down, Up-Down, Random or As Played, set 1 to 4 octaves,
  and use the rate list from 1/4 to 1/32, with triplets. **GATE** sets how long
  each note sounds. **SWING** pushes the off beats. The display shows the 16
  step clock. The arp follows the project tempo.
* **FX rack.** Add up to twelve effects: Spectral Gate, Filter, Phaser, Chorus,
  Distortion, EQ, Compressor, Delay, Reverb, Flanger, Bit Crusher and Hyper.
  Click **+ ADD FX** and pick one. The new effect goes on top and the others
  move down.
* **Order matters.** The list runs from top to bottom, and the sound goes
  through the effects in that order. Drag a row up or down to change the order.
  Distortion before Filter sounds different from Filter before Distortion.
* **Bypass and remove.** Each row has a power button to bypass the effect and an
  X to remove it. A bypassed effect is skipped, so it uses no CPU.
* **Effect panel.** Click a row to show its knobs in the big panel on the right.
  Each effect has a MIX knob (except the EQ). At 0 % the effect is off.
* **Season themes.** Spring, Summer, Autumn and Winter. Pick one in the top bar.
  All colours fade to the new theme, and the knobs get their own small season
  mark. The choice is saved with the FL Studio project.
* **Three pages.** The OSC button shows the oscillators, filter, LFO and amp
  envelope. The ARP button shows the arpeggiator. The FX button shows the effect
  rack and the selected effect.
* All knobs are saved with the FL Studio project. Double-click a knob to reset
  it to its default value.

## Wavetables

Wisp reads standard WAV and AIFF files.

* A file of 2048 samples is one cycle. A file of 4096 samples is two cycles.
  Wisp uses the first up to eight cycles. When the file has more than eight
  cycles, Wisp picks eight cycles spread over the whole file.
* A file shorter than 2048 samples is stretched to one cycle.
* Each cycle becomes one frame of the table. The **SHAPE** knob moves through
  the frames.
* Stereo files are mixed to mono for the table.
* Use clean single cycle waves for the best sound. A long sample of a full song
  will not make a useful wavetable.

## Controls

### OSC page

| Group   | Knobs                                                     |
| ------- | --------------------------------------------------------- |
| OSC A   | SHAPE, LEVEL, PAN, OCT (octaves), FINE (cents), FM         |
| OSC B   | SHAPE, LEVEL, PAN, OCT (octaves), FINE (cents), FM         |
| OSC C   | SHAPE, LEVEL, PAN, OCT (octaves), FINE (cents), on/off     |
| VOICE FILTER | CUTOFF, RESO, LFO AMT, DRIVE, KEY, shape menu, on/off |
| AMP ENV | ATTACK, DECAY, SUSTAIN, RELEASE                           |
| LFO     | curve, MODE, RATE or division, BPM SYNC, FEEL             |
| UNISON  | UNISON (1-8), DETUNE (cents), SPREAD (%)                  |
| OUTPUT  | SUB (%), NOISE (%), GLIDE (ms), VOLUME (master level)     |
| Wavetable | LOAD WAV, RESET (in the OSC A panel)                    |

### ARP page

| Control | What it does                                                |
| ------- | ----------------------------------------------------------- |
| on/off  | Switch in the panel header                                  |
| MODE    | Up, Down, Up-Down, Random, As Played                        |
| RATE    | 1/4, 1/8, 1/8 T, 1/16, 1/16 T, 1/32 at the project tempo    |
| OCTAVES | 1 to 4 octaves                                              |
| GATE    | Note length as a part of one step                            |
| SWING   | Moves the off beats, 0 to 45 %                               |

### FX page

The left side is the chain. The top bar is **+ ADD FX**. Each row below it is one
effect: name, bypass and X. Drag a row to move it. Click a row to select it.

The right side shows the selected effect.

| Effect        | Knobs              | Extra             |
| ------------- | ------------------ | ----------------- |
| Spectral Gate | THRESH, SMOOTH, MIX |                  |
| Filter        | CUTOFF, RESO, MIX  | 12 modes          |
| Phaser        | RATE, DEPTH, MIX   |                   |
| Chorus        | RATE, DEPTH, MIX   |                   |
| Distortion    | DRIVE, TONE, MIX   | 6 modes           |
| EQ            | LOW, MID, HIGH     | always on         |
| Compressor    | THRESH, RATIO, MIX | MULTI-BAND button |
| Delay         | TIME, FEEDBACK, MIX |                  |
| Reverb        | SIZE, DAMP, MIX    |                   |
| Flanger       | RATE, DEPTH, MIX   |                   |
| Bit Crusher   | BITS, RATE, MIX    |                   |
| Hyper         | WIDTH, RATE, MIX   |                   |

Filter modes: LP12, LP24, HP12, HP24, BP12, BP24, Notch12, Notch24, Peak12,
Peak24, AllPass12, AllPass24.

Distortion modes: Soft, Hard, Fold, Asym, Crush, Downsample.

The Compressor works on one band. Turn on MULTI-BAND to split the sound into
three bands (below 200 Hz, 200 Hz to 2 kHz, above 2 kHz) and compress each band.

The Bit Crusher lowers the bit depth and holds each sample, for a rough, digital
sound. The Flanger adds a short moving delay with feedback. Hyper makes the
sound wider with a slow stereo movement.

The FX chain and the order are saved with the FL Studio project.

The Spectral Gate cuts or keeps each frequency band on its own. It compares
 every band with THRESH and fades the band with a soft knee, so loud parts stay
and quiet parts go. SMOOTH sets how long a band stays open after the sound
 falls. The gate adds a short FFT delay (512 samples, about 11 ms at 48 kHz)
while its MIX knob is above 0 %.

## 1. Download a ready build

You do not need to compile anything.

1. Open the **Actions** tab of this repository.
2. Open the newest green **Build Wisp VST3** run.
3. Download `Wisp-Windows-VST3` (or the artifact for your OS).
4. Unzip it. You get a folder named `Wisp.vst3`.

## 2. Install the plugin in FL Studio

### Windows

1. Copy the folder `Wisp.vst3` to `C:\Program Files\Common Files\VST3\`.
2. Open FL Studio.
3. Open **Options ▸ Manage plugins** and click **Find more plugins**.
4. Wisp appears as an instrument. Add it in the Channel Rack with
   **+ ▸ More plugins… ▸ Wisp**.

### macOS

1. Copy `Wisp.vst3` to `/Library/Audio/Plug-Ins/VST3/`.
2. Restart FL Studio, then scan plugins as above.

### Linux

FL Studio does not run natively on Linux. The Linux build is for other VST3
hosts, for example Ardour, Reaper or Bitwig. Copy the `Wisp.vst3` folder to
`~/.vst3/`.

## 3. Build it yourself

You need git and CMake 3.22 or newer. CMake downloads JUCE 8.0.6 on the first
build.

```bash
git clone https://github.com/<your-name>/<your-repo>.git
cd <your-repo>

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

* **Windows:** install Visual Studio 2022 with *Desktop development with C++*.
* **macOS:** run `xcode-select --install`. For a Universal binary add
  `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` to the configure command.
* **Linux:** install the packages listed in `.github/workflows/build.yml`.

Where the files go:

| OS      | File                                                    |
| ------- | ------------------------------------------------------- |
| Windows | `build\Wisp_artefacts\Release\VST3\Wisp.vst3`             |
| macOS   | `build/Wisp_artefacts/Release/VST3/Wisp.vst3`             |
| Linux   | `build/Wisp_artefacts/Release/VST3/Wisp.vst3`             |
| All     | `build/…/Release/Standalone/…` is a test program, no DAW needed. |

You can also use `cmake --preset release` and `cmake --build --preset release`.
Put a JUCE folder next to `CMakeLists.txt` to build offline with that copy.

## 4. How the code is arranged

```
Source/SynthEngine.h / .cpp     sound engine: wavetables, import, voices, sub, noise
Source/Arpeggiator.h / .cpp     arp clock, chord pattern, modes and swing
Source/MixEffects.h / .cpp      FX rack: the twelve effects
Source/PluginProcessor.h/.cpp   plugin wrapper: knobs, presets, MIDI, FX, save and load
Source/PluginEditor.h / .cpp    window: themes, pages, wave displays, knobs, keyboard
```

The engine and the effects do not use GUI code, so they can be tested alone.
To change the sound, edit `Source/SynthEngine.cpp` or `Source/MixEffects.cpp`.
To add a knob, add a parameter in `createParameterLayout()`, add its ID to the
arrays in `Source/PluginEditor.cpp`, and add one more `knob` slot.

Change `PRODUCT_NAME`, `PLUGIN_NAME` and the 4 letter codes in `CMakeLists.txt`
before you share a build, so FL Studio does not mix it up with another plugin.

## Ideas for the next steps

These are not in the plugin yet:

* A wavetable editor and a wavetable save button.
* A modulation matrix with more LFOs and extra envelopes.
* A second voice filter with serial and parallel routing.
* Granular and spectral oscillator modes, a chord mode and oscillator warp
  modes.
* A clip player with a step sequencer.

## License

This project is licensed under the **GNU AGPL v3.0**. See `LICENSE`.

JUCE 8 is free under the AGPL v3 for open-source projects, or under a paid
commercial license. If you want to keep your source private, buy a JUCE
license and change this license text.
