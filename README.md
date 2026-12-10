# Wisp

A small wavetable synth for FL Studio (VST3). It is built with JUCE 8 and C++.
It has two wavetable oscillators with cross FM, a voice filter, a drawn LFO,
an amp envelope, unison and an FX rack with nine effects. The window has four season themes.

## What it does

* **Two oscillators (A and B)** with five wavetables each: sine, triangle, saw,
  square and bright saw. Each has Shape, Level, Pan, Octave and FM.
* **Oscillator on/off.** The round power button in each OSC panel switches that
  oscillator off. An off oscillator makes no sound and cannot modulate the other
  one.
* **Cross FM.** The FM knob of OSC A sets how much OSC B moves OSC A. The FM
  knob of OSC B sets how much OSC A moves OSC B. Both can run at the same time.
  FM changes the pitch of the carrier at audio rate, so it adds side bands above
  the note. A sine or triangle on the modulator gives clear FM tones; a bright
  saw gives a rough, metallic sound. Both oscillators must be on for FM.
* **WAVE FX.** A menu under each wave display: Clean, Soft Clip, Fold, Asym,
  Crush. These only change the picture of the wave. The sound does not change.
* **3D wave displays.** The five wavetables sit in a glowing stack with depth.
  The frame under the Shape knob is drawn bright in front. The picture moves all
  the time: the wave flows, the glow pulses, the stack breathes and light rings
  turn behind it.
* **Unison.** Up to 8 copies per oscillator per voice, with detune and stereo
  spread.
* **16 voices**, with note stealing when all 16 are busy.
* **Voice filter.** One filter per voice with Cutoff, Reso and an LFO amount.
  Six shapes: Low Pass, Band Pass, Comb, High Pass, High Notch and Band Notch.
  Click the filter curve, or use the menu in the top right of the panel, to pick
  a shape. The power button next to the menu switches the whole voice filter
  off.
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
* **FX rack.** Add up to nine effects: Spectral Gate, Filter, Phaser, Chorus,
  Distortion, EQ, Compressor, Delay and Reverb. Click **+ ADD FX** and pick one.
  The new effect goes on top and the others move down.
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
* **Two pages.** The OSC button shows the oscillators, filter, LFO and amp
  envelope. The FX button shows the effect rack and the selected effect.
* All knobs are saved with the FL Studio project. Double-click a knob to reset
  it to its default value.

## Controls

### OSC page

| Group   | Knobs                                                     |
| ------- | --------------------------------------------------------- |
| OSC A   | SHAPE, LEVEL, PAN, OCT (octaves), FM                      |
| OSC B   | SHAPE, LEVEL, PAN, OCT (octaves), FM                      |
| VOICE FILTER | CUTOFF, RESO, LFO AMT, shape menu, on/off button      |
| AMP ENV | ATTACK, DECAY, SUSTAIN, RELEASE                           |
| LFO     | curve, MODE, RATE or division, BPM SYNC, FEEL             |
| UNISON  | UNISON (1-8), DETUNE (cents), SPREAD (%)                  |
| OUTPUT  | VOLUME (master level)                                     |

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

Filter modes: LP12, LP24, HP12, HP24, BP12, BP24, Notch12, Notch24, Peak12,
Peak24, AllPass12, AllPass24.

Distortion modes: Soft, Hard, Fold, Asym, Crush, Downsample.

The Compressor works on one band. Turn on MULTI-BAND to split the sound into
three bands (below 200 Hz, 200 Hz to 2 kHz, above 2 kHz) and compress each band.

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
Source/SynthEngine.h / .cpp     sound engine: wavetables, two oscillators, FM, voices
Source/MixEffects.h / .cpp      FX rack: the nine effects
Source/PluginProcessor.h/.cpp   plugin wrapper: knobs, MIDI, effects chain, save and load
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

* More wavetables and a wavetable import.
* A preset browser.
* A modulation matrix (more LFOs and extra envelopes).
* A second filter and more distortion models.

## License

This project is licensed under the **GNU AGPL v3.0**. See `LICENSE`.

JUCE 8 is free under the AGPL v3 for open-source projects, or under a paid
commercial license. If you want to keep your source private, buy a JUCE
license and change this license text.
