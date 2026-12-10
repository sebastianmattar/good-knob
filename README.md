# Good Knob

A free, open-source mix-bus processor for macOS, Windows and Linux (VST3, AU, CLAP and
Standalone), built with JUCE. Website: https://sebastianmattar.github.io/good-knob/

Input Gain → three-band EQ → Character (three-band mid/side compression with saturation) →
true-peak limiter → Output Gain. Its sound is fitted to a commercial mix-bus processor by
black-box measurement only: test signals in, outputs measured, our own DSP fitted to the
results. Nothing is decompiled or copied; the name, UI and code are our own.

![Good Knob's window: the chain In, EQ, Character, Limiter and Out as five coloured boards, each with its knobs, meters and bypass key](docs/window.png)

## What it does

In plain terms, Good Knob makes a mix denser, more even and a little wider, then makes it
loud without clipping. Apart from the gain and the limiter, that is Character's work. It splits
the sound into three ranges and treats each differently:

- **The bass** (below 160 Hz) is lifted and held steady: turned up by up to 2.8 dB, less as it
  gets louder, and the gain lets go over about 3 seconds, so the low end doesn't pump.
- **The middle** (160 Hz to 2.5 kHz: vocals, guitars, the body of the drums) is levelled slowly.
  Quiet passages come up by up to 3.6 dB and loud ones come down, but it takes about a third of
  a second to react, so drum hits pass through.
- **The top** (above 2.5 kHz: cymbals, sibilance, air) only has its loud peaks caught, within a
  millisecond, and it is widened by 3 dB on the side signal.
- **All three** pass a gentle saturator that rounds off the loudest moments and adds harmonics.
  Quiet material is almost untouched, so you hear more of it the harder you drive Input Gain.

These figures are for the default amount of 100 %. The Character knob scales all of it, and
above 125 % the middle widens too ([Using Good Knob](#using-good-knob) has the details). The EQ
does nothing until you turn it.

## Controls

| Control | Range | Default |
|---|---|---|
| Input Gain, Output Gain | ±12 dB | 0 dB |
| EQ Low (shelf, 180 Hz), Mid (peak, 637 Hz), High (shelf, 10 kHz) | ±6 dB each | 0 dB |
| Character | 0–200 % | 100 % |
| Limiter Input Gain | 0–12 dB | 5 dB |
| Limiter Mode | Fitted, Clean | Fitted |
| Limiter Ceiling (after Fitted) | Off, On | On |
| Oversampling (Character) | 1×, 2× | 2× |
| Match Loudness | Off, On | Off |
| Bypass (the whole plugin) | Off, On | Off |

EQ, Character and Limiter each have a bypass key, and Limiter Mode is the FITTED | CLEAN switch
on the Limiter board, with the CEILING key below it. Compare A | B, Bypass, Match Loudness and Oversampling are in the header.
In automation lanes, Character shows as 0–1 (0.5 = 100 %).

## Using Good Knob

Put it last on your mix bus or master; it is stereo only. **Input Gain decides how hard it
works**: quiet material passes almost untouched. The mid band starts compressing at about
−40 dBFS, the low band at −27 dBFS and the high band at −13 dBFS (levels within each band).
Output Gain only sets the level that comes out.

**EQ** comes before Character, so a boost also drives that band of Character harder.

**Character** fades in compression, saturation and width:

- At 0 % there is none, and the response is flat within 0.1 dB from 20 Hz to 20 kHz. Up to
  100 % compression and saturation fade in together; from 100 to 200 % the saturation stays
  full and the compression grows.
- It also turns quiet material up: at 100 % by +2.8 dB in the lows, +3.6 dB in the mids and
  +1.0 dB in the highs, at 200 % by +4.1, +6.1 and +3.0 dB. Compare settings with Match
  Loudness on, since louder tends to sound better.
- The highs (above 2.5 kHz) widen from the first percent, up to +3.8 dB on the side signal at
  200 %; the mids only above 125 %, up to +1.2 dB. The lows keep their width.
- Above 0 dBFS into Character, its saturator folds over and distorts hard: at +12 dBFS a low
  tone's third harmonic is louder than the tone. Keep the level below 0 dBFS unless you want
  that.

![What the Character amount sets in each band, from 0 to 200 %: makeup gain, how much of the compression curve applies, the saturation mix and the side width](docs/diagrams/character-knob.png)

**The limiter** is driven by Limiter Input Gain (0–12 dB, default 5 dB) and has two modes.
Switching crossfades, and both have the same latency.

- **Fitted** (the default) is the limiter of the processor Good Knob is fitted to: loud and
  punchy, with sample peaks at −0.1 dBFS. Its shortcomings:
  - **Bass distortion.** Its gain dips on every peak of a low note, so from 3 dB of gain
    reduction a 40–100 Hz tone picks up about 3 % distortion (−30 dB).
  - **Pumping.** Loud bass modulates the rest of the mix (sidebands at −30 dB), and one loud
    hit leaves the mix about 1 dB down for half a second.
  - **Inter-sample overs.** True peaks pass its ceiling, by up to +1.9 dBTP on loud noise.
    The CEILING key, on by default, catches them with a true-peak limiter after it, so they
    stay at or below −0.1 dBTP. It takes up to 2 dB off loud noise and 1 dB off a loud mix, and
    adds no latency. Off, Fitted is the limiter exactly as fitted.
- **Clean** is our own design, for the end of a mastering chain, and fixes all three: 25–100 Hz
  tones at 6 dB of gain reduction come out with no measurable distortion (below −140 dB),
  after a loud hit the mix is back within 0.05 dB by 100 ms, and true peaks stay at or below
  −0.1 dBTP on a BS.1770-4 meter. For a −1 dBTP delivery, lower Output Gain by 0.9 dB, as the
  Streaming master preset does.

![Fitted and Clean measured on the plugin: the gain through a loud 40 Hz note, where Fitted dips on every peak and Clean holds still, and the level of the rest of the mix around one loud hit, where Fitted stays about 1 dB down for most of a second and Clean is back within about 50 ms](docs/diagrams/limiter.png)

**Oversampling** at 2×, the default, runs Character's saturators at twice the sample rate, so
loud treble doesn't fold back into the audible band. It matters most at 44.1 kHz: a 10 kHz
tone at −12 dBFS aliases at −85 dB with 2× instead of −42 dB with 1×. 2× costs 31 samples of
latency, and at 44.1 kHz the response falls to −0.6 dB at 20 kHz. 1× is the fitted sound, and
sessions from 0.2.0 and earlier keep the setting they were saved with. Switching it makes your
DAW re-align, so set it before you play.

**Match Loudness** turns the output down to the input's short-term loudness (ITU-R BS.1770,
over 3 seconds), following it over about a second, so the BYPASS key compares the processing,
not the level. It only turns down, by up to 24 dB. It also applies when you render, so switch
it off for the final mix.

**Compare A | B** holds two sets of settings: click A or B to switch, COPY TO B (or A) to copy
the current set over the other. Oversampling, Match Loudness and Bypass belong to neither, and
both sets are saved with your project.

**Presets** are in the PRESET menu at the bottom left, and in your DAW's preset menu for AU
and VST3: Default, Gentle glue, Warm, Bright, Loud master, Clean master, Streaming master (Clean
master with true peaks at −1 dBTP) and Character only (no limiter, for one of your own). A
preset sets the sound, not Oversampling, Match Loudness or Bypass, and can be undone. While your
settings equal a preset, the key names it.

**The readouts** on the In and Out boards measure as BS.1770 says. LUFS is the short-term
loudness (3 seconds) of the input and the output; INT is the integrated loudness since
playback started, and holds when you stop; OUT−IN is how much louder the output is right now,
in LU; dBTP is the output's highest true peak, red above 0 dBTP. Click the readouts to measure
INT and dBTP from now.

**Undo and redo** are the keys at the bottom left, or Cmd+Z and Cmd+Shift+Z (Ctrl+Z and Ctrl+Y
on Windows and Linux). They cover the changes made in the window, A | B and presets included,
but not Bypass, Match Loudness or automation.

**Bypass**, of a stage or of the whole plugin, crossfades over 20 ms, and the other controls
glide to a new setting just as smoothly, so neither switching nor automation clicks. The
whole-plugin bypass keeps the latency, so nothing shifts in time, and in VST3, AU and CLAP hosts
it is the same switch as your DAW's bypass. While it is on, every board's leaf turns face down.

**Latency** is 245 samples at 48 kHz (5.1 ms; 214 with Oversampling 1×), which DAWs compensate
for. The chain uses about 2.6 % of one CPU core at 48 kHz on an Apple M1 Pro (1.8 % at 1×).
Sample rates from 44.1 to 384 kHz work; the sound was fitted at 48 kHz.

## How it works

![The signal chain: Input Gain, then the three-band EQ, Character, the Limiter (Fitted or Clean) and Output Gain](docs/diagrams/chain.png)

**EQ.** Three second-order filters in double precision: a low shelf at 180 Hz, a bell at
637 Hz (Q 0.5) and a high shelf at 10 kHz.

**Character.** Mid and side are split into three bands at 163 Hz and 2.52 kHz by a
subtractive Linkwitz–Riley crossover, so the bands add back up to the input. In each band a
detector on the mid signal (a peak detector in the lows and highs, an RMS-like one in the mids)
sets a soft-knee gain reduction for mid and side. Left and right then pass a sine saturator,
y = sin(kx)/k, and the side is widened before the bands are added together. How each of these
changes with the amount was measured at nine settings from 0 to 200 % and joined with a smooth
curve.

![Inside Character: mid/side, a three-band crossover, and per band a detector, the gain, the saturator and the side width, then the bands summed](docs/diagrams/character.png)

**Limiter.** Both modes are stereo-linked look-ahead limiters that measure true peaks.
Fitted lowers the gain in a straight line over 0.44 ms to meet each peak, with a slower stage
(25 ms attack, 378 ms release) for loud passages. Clean holds its gain for 21 ms, half a cycle
of 25 Hz, so it stays put through a bass note, then recovers over 15 ms; its slower stage only
takes on limiting that lasts more than 50 ms, and every change is an S-shaped ramp over its
1 ms look-ahead. Fitted needs less latency but is delayed to match Clean, so switching modes
never shifts the timing. Fitted's ceiling uses that delay as its look-ahead: it is a limiter
like Clean, with a 2 ms hold and a 5 ms release, and nothing slower.

## How closely it matches

How deeply Good Knob nulls against renders of the processor it's fitted to: the level of the
difference between the two outputs, relative to the output. At −60 dB the difference is a
thousandth of the signal. All renders are at 48 kHz, with Oversampling at 1× and the ceiling off.

| Stage | Null depth | Notes |
|---|---|---|
| Bypass path | −127 dB | Latency and fractional delay. |
| EQ | −124 to −128 dB | Each band, across ±6 dB. |
| Limiter, Fitted mode | −107 dB | Default drive. At +12 dB: −98 dB on tones, −51 dB on noise. |
| Character | −48 to −61 dB | Four test renders. Each amount from 0 to 200 %: −56 to −61 dB. |

The Clean limiter mode is our own design, so it has no null depth.

## Status

Version 0.2.0, still in development; what changed is in [CHANGELOG.md](CHANGELOG.md). Every
push is built for macOS, Windows and Linux and checked with pluginval (strictness 10),
clap-validator, Apple's auval and a regression test of the sound, and the installers are
installed on each runner. The macOS builds have been used in DAWs; the Windows, Linux and CLAP
builds haven't been tried in one yet.

## Installing

The [Releases page](https://github.com/sebastianmattar/good-knob/releases) has installers for
macOS (VST3, AU, CLAP and Standalone; Apple Silicon and Intel) and Windows (VST3, CLAP and
Standalone), and zips for macOS, Windows and Linux. The installers start with the release
after 0.2.0.

**macOS installer.** Open `Good-Knob-x.y.z-macOS.pkg`. It isn't notarized, so the first time
open System Settings, Privacy & Security, and click Open Anyway (on macOS 14 and earlier,
Control-click the file and choose Open). Customize lets you leave formats out; installing for
your user only needs no administrator password. Then restart your DAW or rescan its plugins.

**Windows installer.** Run `Good-Knob-x.y.z-Windows-Setup.exe`. It's unsigned, so if Windows
says "Windows protected your PC", click More info, then Run anyway. It installs the plugins into
`C:\Program Files\Common Files` (VST3 and CLAP) and the app into `C:\Program Files\Good Knob`;
uninstall it from Apps & features.

**macOS zip.** Signed ad hoc but not notarized, so clear the download flag. From the unzipped
folder, in Terminal:

```
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/CLAP
cp -R "Good Knob.vst3" ~/Library/Audio/Plug-Ins/VST3/
cp -R "Good Knob.component" ~/Library/Audio/Plug-Ins/Components/
cp -R "Good Knob.clap" ~/Library/Audio/Plug-Ins/CLAP/
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Good Knob.vst3" ~/Library/Audio/Plug-Ins/Components/"Good Knob.component" ~/Library/Audio/Plug-Ins/CLAP/"Good Knob.clap"
```

If Logic doesn't list the AU, run `killall -9 AudioComponentRegistrar` and open Logic again.
For the app, move `Good Knob.app` to Applications and run
`xattr -dr com.apple.quarantine "/Applications/Good Knob.app"`.

**Windows zip.** Copy the `Good Knob.vst3` folder into `C:\Program Files\Common Files\VST3` and
`Good Knob.clap` into `C:\Program Files\Common Files\CLAP`.

**Linux** (x86-64, built on Ubuntu 22.04). Copy the `Good Knob.vst3` folder into `~/.vst3` and
`Good Knob.clap` into `~/.clap` (create them if needed).

## Building

You need CMake 3.25 or newer, a C++20 compiler and Git; Ninja is optional. JUCE 9.0.7 and the
CLAP extensions for JUCE are downloaded on the first configure. On Linux, install JUCE's
dependencies first (Ubuntu or Debian):

```
sudo apt install ninja-build libasound2-dev libjack-jackd2-dev libfreetype-dev libfontconfig1-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev \
  libxrender-dev libxi-dev libegl-dev libglu1-mesa-dev mesa-common-dev
```

```
cmake -S plugin -B plugin/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build plugin/build
```

The builds land in `plugin/build/GoodKnob_artefacts/Release/`. On macOS,
`-DGOODKNOB_COPY_AFTER_BUILD=ON` also copies the plugins into `~/Library/Audio/Plug-Ins`.
`-DGOODKNOB_WARNINGS_AS_ERRORS=ON` fails the build on a compiler warning in Good Knob's own
code, as CI does.

**The regression test** renders a test signal through Good Knob at eleven settings and fails when
any output differs from the one in `plugin/tests/golden/` by more than −100 dB. It also checks
Compare A | B across saving and loading, undo and redo, the integrated loudness, that jumps of
the controls and EQ automation don't click, that the presets load as they should, and that
older sessions keep their Oversampling and ceiling settings:

```
cmake --build plugin/build --target gkregress
plugin/build/gkregress_artefacts/Release/gkregress check plugin/tests/golden
```

After an intentional change to the sound, run it with `write` and commit the new files.

**The bench** measures what the ear notices: true peaks, the ceiling's effect, aliasing,
distortion, clicks when a control jumps, consistency across sample rates, silence, CPU (also
stage by stage) and what each preset does to a mix. It prints a report and checks nothing, so
run it before and after a change and compare:

```
cmake --build plugin/build --target gkbench
plugin/build/gkbench_artefacts/Release/gkbench          # --quick for a shorter run
```

Releases follow [RELEASING.md](RELEASING.md). The signal processing is in `plugin/Source/dsp/`,
and every fitted constant in `ModelConfig.h`.

## Licence

Good Knob is released under the GNU Affero General Public License v3; see [LICENSE](LICENSE).
It is built with [JUCE](https://juce.com), used under the AGPLv3.

Made by Sebastian Mattar.
