# Wisp

A small wavetable synth for FL Studio (VST3). It is built with JUCE 8 and C++.
It starts simple: one wavetable oscillator, one filter, two envelopes and
unison, with 16 voices. More parts can be added later.

## What it does

| Knob       | Range          | What it does                                                    |
| ---------- | -------------- | --------------------------------------------------------------- |
| **Shape**  | 0 … 100 %      | Moves through five wavetables: sine, triangle, saw, square, bright. |
| **Cutoff** | 20 Hz … 18 kHz | Low pass filter cutoff.                                          |
| **Reso**   | 0 … 100 %      | Filter resonance.                                                |
| **Unison** | 1 … 8          | Number of detuned oscillator copies per voice.                   |
| **Detune** | 0 … 50 cents   | Total pitch spread between the copies. 0 cent keeps them in tune. |
| **Spread** | 0 … 100 %      | Stereo width of the copies. 0 % is mono.                         |
| **Volume** | -60 … 0 dB     | Output level.                                                    |
| **Attack** | 1 ms … 2 s     | Volume envelope attack time.                                     |
| **Decay**  | 10 ms … 3 s    | Volume envelope decay time.                                      |
| **Sustain**| 0 … 100 %      | Volume envelope level while the key is held.                     |
| **Release**| 10 ms … 5 s    | Volume envelope release time.                                    |
| **Env Amt**| -100 … 100 %   | How far the filter envelope moves the cutoff. 100 % is 6 octaves up, -100 % is 6 octaves down. |
| **F.Atk**  | 1 ms … 2 s     | Filter envelope attack time.                                     |
| **F.Dec**  | 10 ms … 3 s    | Filter envelope decay time.                                      |
| **F.Sus**  | 0 … 100 %      | Filter envelope level while the key is held.                     |
| **F.Rel**  | 10 ms … 5 s    | Filter envelope release time.                                    |

* 16 voices, with note stealing when all 16 are busy.
* Every voice can run up to 8 oscillator copies for unison. Detune sets the
  pitch spread and Spread sets the stereo width.
* Each voice has its own low pass filter.
* The filter envelope starts again with each note and moves the cutoff. A high
  Env Amt with a short decay gives a plucked sound. Set Env Amt to 0 % and the
  filter stays at the Cutoff knob.
* The wavetable has mip levels, so high notes do not alias.
* The window shows the current wavetable shape and has a keyboard for mouse
  playing. FL Studio also sends MIDI notes to the plugin.
* All knobs are saved with the FL Studio project.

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
Source/SynthEngine.h / .cpp     sound engine: wavetables, voices, filter, envelopes
Source/PluginProcessor.h/.cpp   plugin wrapper: knobs, MIDI, save and load
Source/PluginEditor.h / .cpp    window: wave display, knobs, keyboard
```

The engine does not use any GUI code, so it can be tested alone.
To change the sound, edit `Source/SynthEngine.cpp`. To add a knob, add a
parameter in `createParameterLayout()`, add its ID to the arrays in
`Source/PluginEditor.cpp`, and add one more `knob` slot.

Change `PRODUCT_NAME`, `PLUGIN_NAME` and the 4 letter codes in `CMakeLists.txt`
before you share a build, so FL Studio does not mix it up with another plugin.

## Ideas for the next steps

These are not in the plugin yet:

* A second oscillator and a sub oscillator.
* Built-in effects (drive, chorus, delay, reverb).
* A preset browser.

## License

This project is licensed under the **GNU AGPL v3.0**. See `LICENSE`.

JUCE 8 is free under the AGPL v3 for open-source projects, or under a paid
commercial license. If you want to keep your source private, buy a JUCE
license and change this license text.
