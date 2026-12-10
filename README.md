# Wisp

A small wavetable synth for FL Studio (VST3). It is built with JUCE 8 and C++.
It has two wavetable oscillators with cross FM, a voice filter, two envelopes,
unison and a MIX section with nine effects. The window has four season themes.

## What it does

* **Two oscillators (A and B)** with five wavetables each: sine, triangle, saw,
  square and bright saw. Each has Shape, Level, Pan, Octave and FM.
* **Cross FM.** The FM knob of OSC A sets how much OSC B moves OSC A. The FM
  knob of OSC B sets how much OSC A moves OSC B. Both can run at the same time.
* **WAVE FX.** A menu under each wave display: Clean, Soft Clip, Fold, Asym,
  Crush. These only change the picture of the wave. The sound does not change.
* **3D wave displays.** The five wavetables sit in a glowing stack with depth.
  The frame under the Shape knob is drawn bright in front.
* **Unison.** Up to 8 copies per oscillator per voice, with detune and stereo
  spread.
* **16 voices**, with note stealing when all 16 are busy.
* **Voice filter.** Low pass filter per voice, with Cutoff, Reso and an envelope
  amount. A second ADSR moves the cutoff.
* **MIX section.** Nine effects in one chain, in this order: Spectral Gate,
  Filter, Phaser, Chorus, Distortion, EQ, Compressor, Delay, Reverb. Each effect
  has a MIX knob (except the EQ). At 0 % the effect is off.
* **Season themes.** Spring, Summer, Autumn and Winter. Pick one in the top bar.
  All colours fade to the new theme, and the knobs get their own small season
  mark. The choice is saved with the FL Studio project.
* **Two pages.** The OSC button shows the oscillators, filter and envelopes.
  The MIX button shows the effects cards.
* All knobs are saved with the FL Studio project. Double-click a knob to reset
  it to its default value.

## Controls

### OSC page

| Group   | Knobs                                                     |
| ------- | --------------------------------------------------------- |
| OSC A   | SHAPE, LEVEL, PAN, OCT (octaves), FM                      |
| OSC B   | SHAPE, LEVEL, PAN, OCT (octaves), FM                      |
| VOICE FILTER | CUTOFF, RESO, ENV AMT                                |
| AMP ENV | ATTACK, DECAY, SUSTAIN, RELEASE                           |
| FILTER ENV | ATTACK, DECAY, SUSTAIN, RELEASE                        |
| UNISON  | UNISON (1-8), DETUNE (cents), SPREAD (%)                  |
| OUTPUT  | VOLUME (master level)                                     |

### MIX page

| Card            | Knobs                            | Extra              |
| --------------- | -------------------------------- | ------------------ |
| Spectral Gate   | THRESH, SMOOTH, MIX              |                    |
| Filter          | CUTOFF, RESO, MIX                | 12 modes           |
| Phaser          | RATE, DEPTH, MIX                 |                    |
| Chorus          | RATE, DEPTH, MIX                 |                    |
| Distortion      | DRIVE, TONE, MIX                 | 6 modes            |
| EQ              | LOW, MID, HIGH                   | always on          |
| Compressor      | THRESH, RATIO, MIX               | MULTI-BAND button  |
| Delay           | TIME, FEEDBACK, MIX              |                    |
| Reverb          | SIZE, DAMP, MIX                  |                    |

Filter modes: LP12, LP24, HP12, HP24, BP12, BP24, Notch12, Notch24, Peak12,
Peak24, AllPass12, AllPass24.

Distortion modes: Soft, Hard, Fold, Asym, Crush, Downsample.

The Compressor works on one band. Turn on MULTI-BAND to split the sound into
three bands (below 200 Hz, 200 Hz to 2 kHz, above 2 kHz) and compress each band.

The Spectral Gate has a short FFT delay (512 samples, about 11 ms at 48 kHz)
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
Source/MixEffects.h / .cpp      MIX section: the nine effects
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
* A modulation matrix (LFOs and extra envelopes).
* A second filter and more distortion models.

## License

This project is licensed under the **GNU AGPL v3.0**. See `LICENSE`.

JUCE 8 is free under the AGPL v3 for open-source projects, or under a paid
commercial license. If you want to keep your source private, buy a JUCE
license and change this license text.
