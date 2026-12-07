# Good Knob

A free, open-source mix-bus processor: VST3, AU and Standalone, built with JUCE.

Input gain → three-band EQ → Character (three-band mid/side compression with saturation)
→ true-peak limiter → output gain.

Its behaviour is fitted to a commercial mix-bus processor by black-box measurement only:
test signals in, outputs measured, our own DSP fitted to the results. Nothing is decompiled
or copied; the name, UI and code are our own.

## Controls

| Control | Range | Default |
|---|---|---|
| Input Gain, Output Gain | ±12 dB | 0 dB |
| EQ Low (shelf, 180 Hz), Mid (peak, 637 Hz), High (shelf, 10 kHz) | ±6 dB each | 0 dB |
| Character | 0–200 % | 100 % |
| Limiter Input Gain | 0–12 dB | 5 dB |

EQ, Character and Limiter each have their own bypass. In your DAW's automation lanes,
Character shows as 0–1 (0.5 = 100 %).

## Status

Version 0.1.0, in development. There are no release builds yet, so build from source.
The plugin window is still JUCE's generic slider editor; a designed window is in progress.
So far only macOS builds have been tested. Windows (VST3) is planned.

## Building

You need CMake 3.25 or newer, a C++20 compiler and Git. Ninja is optional. JUCE 9.0.7 is
downloaded during the first configure.

```
cmake -S plugin -B plugin/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build plugin/build
```

The builds land in `plugin/build/GoodKnob_artefacts/Release/`: `VST3/Good Knob.vst3`,
`AU/Good Knob.component` and `Standalone/Good Knob.app`. On macOS, add
`-DGOODKNOB_COPY_AFTER_BUILD=ON` to the first command to copy the plugins into
`~/Library/Audio/Plug-Ins`.

`plugin/Source/dsp/` holds the signal processing. Every fitted constant is in
`ModelConfig.h`.

## Licence

Good Knob is released under the GNU Affero General Public License v3; see [LICENSE](LICENSE).
It is built with [JUCE](https://juce.com), used under the AGPLv3.

Made by Sebastian Mattar.
