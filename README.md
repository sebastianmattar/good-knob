# Good Knob

A free, open-source mix-bus processor: VST3, AU, CLAP and Standalone, for macOS, Windows and
Linux, built with JUCE.
Website: https://sebastianmattar.github.io/good-knob/

Input gain → three-band EQ → Character (three-band mid/side compression with saturation)
→ true-peak limiter → output gain.

Its behaviour is fitted to a commercial mix-bus processor by black-box measurement only:
test signals in, outputs measured, our own DSP fitted to the results. Nothing is decompiled
or copied; the name, UI and code are our own.

![Good Knob's window: the chain In, EQ, Character, Limiter and Out as five coloured boards, each with its knobs, meters and bypass key](docs/window.png)

## Controls

| Control | Range | Default |
|---|---|---|
| Input Gain, Output Gain | ±12 dB | 0 dB |
| EQ Low (shelf, 180 Hz), Mid (peak, 637 Hz), High (shelf, 10 kHz) | ±6 dB each | 0 dB |
| Character | 0–200 % | 100 % |
| Limiter Input Gain | 0–12 dB | 5 dB |
| Limiter Mode | Fitted, Clean | Fitted |
| Oversampling (Character) | 1×, 2× | 1× |
| Match Loudness | Off, On | Off |
| Bypass (the whole plugin) | Off, On | Off |

EQ, Character and Limiter each have their own bypass. Limiter Mode is the FITTED | CLEAN
switch on the Limiter board. Compare A | B, Bypass, Match Loudness and Oversampling are in the header. In your DAW's automation lanes, Character shows as 0–1
(0.5 = 100 %).

## Using Good Knob

Put Good Knob last on your mix bus or master. It is stereo only.

**Level decides how hard it works.** Input Gain sets how hard the signal hits Character and
the limiter; Output Gain only changes the level that comes out. Quiet material passes almost
untouched. The mid band starts compressing first, from about −40 dBFS, the low band from about
−27 dBFS and the high band from about −13 dBFS (levels within each band).

**EQ** comes first: a low shelf at 180 Hz, a wide bell at 637 Hz and a high shelf at 10 kHz,
±6 dB each. Because it sits before Character, a boost also drives that band of Character harder.

**Character** sets how much compression, saturation and width you get:

- At 0 % there is no compression and no saturation, and the response is flat within 0.1 dB
  from 20 Hz to 20 kHz.
- Up to 100 % (the default), compression and saturation fade in together.
- From 100 % to 200 %, the saturation stays fully on and the compression grows to its full
  strength.
- Character also turns quiet material up: at 100 % by +2.8 dB in the lows, +3.6 dB in the
  mids and +1.0 dB in the highs, and at 200 % by +4.1, +6.1 and +3.0 dB. Louder tends to sound
  better, so compare settings at matched loudness: switch on Match Loudness (below).
- The highs (above 2.5 kHz) get wider from the first percent, up to +3.8 dB on the side
  signal at 200 %. The mids widen only above 125 %, up to +1.2 dB. The lows keep their width.

![What the Character amount sets in each band, from 0 to 200 %: makeup gain, how much of the compression curve applies, the saturation mix and the side width](docs/diagrams/character-knob.png)

**Above 0 dBFS into Character** (Input Gain up on an already loud mix), its saturator folds
over and distorts hard: at +12 dBFS, a low tone's third harmonic gets louder than the tone
itself. Use that on purpose, or keep the level into Character below 0 dBFS.

**Limiter Input Gain** drives the limiter (0–12 dB, default 5 dB). **Limiter Mode** picks how
it limits:

- **Fitted** (the default) is the limiter of the processor Good Knob is fitted to: loud and
  punchy, with sample peaks at −0.1 dBFS. It is not clean on bass. From 3 dB of gain reduction
  on, a 40–100 Hz tone picks up about 3 % distortion (−30 dB), and loud bass modulates the rest
  of the mix (sidebands at −30 dB). One loud hit leaves the mix about 1 dB down for half a
  second. True peaks between samples pass the ceiling, by up to +2 dBTP on loud noise.
- **Clean** is our own design, for the end of a mastering chain. Steady bass keeps a steady
  gain, so 25–100 Hz tones at 6 dB of gain reduction come out with no measurable distortion
  (below −140 dB). After one loud hit the rest of the mix is back within 0.05 dB by 100 ms.
  True peaks stay at or below −0.1 dBTP on a BS.1770-4 meter, so for a −1 dBTP delivery lower
  Output Gain, which comes after the limiter, by 0.9 dB.

Switching modes crossfades, and both modes have the same latency.

![Fitted and Clean measured on the plugin: the gain through a loud 40 Hz note, where Fitted dips on every peak and Clean holds still, and the level of the rest of the mix around one loud hit, where Fitted stays about 1 dB down for most of a second and Clean is back within about 50 ms](docs/diagrams/limiter.png)

**Oversampling** (in the header) runs Character's saturators at twice the sample rate. That
matters mostly at 44.1 kHz, where loud treble otherwise folds back into the audible band: a
10 kHz tone at −12 dBFS through Character aliases at −83 dB with 2× instead of −42 dB with 1×.
2× adds 31 samples of latency (0.7 ms at 44.1 kHz), and at 44.1 kHz the response falls slightly
above 19 kHz (−0.6 dB at 20 kHz). Switching it fades the sound out and back in over about 12 ms
and makes your DAW re-align, so set it before you play. 1× is the fitted sound.

**Match Loudness** (in the header) turns the output down to the loudness of the input, so
that switching Good Knob in and out with its BYPASS key compares the processing, not the
level. Both are measured as short-term loudness (ITU-R BS.1770, over the last 3 seconds), and
the output follows the difference over about a second; through silence it holds. It only turns
down, by up to 24 dB, and its key shows how much. It also applies to what you render, so switch
it off for the final mix.

**Compare A | B** (in the header) holds two sets of settings. Click A or B to switch between
them; COPY TO B (or A) copies the current set over the other. The first time you switch, the
other set starts as a copy of this one. Oversampling, Match Loudness and Bypass belong to
neither set, and both sets are saved with your project.

**The loudness readouts** on the In and Out boards measure as ITU-R BS.1770 says:

- **LUFS** is the short-term loudness, over the last 3 seconds, of the input (In board) and
  the output (Out board).
- **INT** is the integrated loudness, gated as the standard says, from when playback started.
  Play a song from the start and INT at the end is its loudness. It holds when you stop.
- **OUT−IN** (In board) is how much louder the output is than the input right now, in LU.
- **dBTP** (Out board) is the output's highest true peak. It turns red above 0 dBTP.

Click either board's readouts to measure INT and dBTP from now. The Out meters measure what
leaves Good Knob, so while it is bypassed they show the input.

**Undo and redo** are the UNDO and REDO keys at the bottom left, or Cmd+Z and Cmd+Shift+Z
(Ctrl+Z and Ctrl+Y on Windows and Linux) when your DAW passes the keys to the window. They
step back through the changes you made in the window, including A | B switches and copies,
but not Bypass or Match Loudness, and not automation. Their tooltips name the step.

**Bypassing** a stage, or the whole plugin with the BYPASS key in the header, crossfades over
20 ms, so it doesn't click, and the whole-plugin bypass keeps the plugin's delay, so nothing
shifts in time. In VST3 and AU hosts the key is the same switch as your DAW's bypass for the
plugin, so the two stay in step; in CLAP hosts the DAW's bypass is its own. While Good Knob is
bypassed, every board's leaf turns face down, as a bypassed stage's does, and the
gain-reduction meters rest. Bypassed stages keep running in the background, so CPU
use doesn't drop.

**Latency** is about 4.5 ms (214 samples at 48 kHz, 245 with Oversampling 2×), slightly less at
higher sample rates; DAWs compensate for it automatically. The whole chain uses about 1.5 % of
one CPU core at 48 kHz on an Apple M1 Pro, 2.3 % with Oversampling 2×.

**Sample rates** from 44.1 to 384 kHz all work. The sound was measured and fitted at 48 kHz;
at other rates Good Knob runs the same design, but it hasn't been compared there with the
processor it's fitted to.

## How it works

![The signal chain: Input Gain, then the three-band EQ, Character, the Limiter (Fitted or Clean) and Output Gain](docs/diagrams/chain.png)

**EQ.** Three second-order filters in double precision: low shelf 180 Hz, bell 637 Hz (Q 0.5),
high shelf 10 kHz.

**Character**, per sample:

![Inside Character: mid/side, a three-band crossover, and per band a detector, the gain, the saturator and the side width, then the bands summed](docs/diagrams/character.png)

1. Left and right become mid and side, and each is split into three bands at 163 Hz and
   2.52 kHz. The split is subtractive (Linkwitz–Riley filters), so the bands add back up to the
   input.
2. Each band has a level detector that listens to the band's mid signal only. The lows use a
   peak detector (0.6 ms attack, 3 s release), the mids an RMS-like one (300 ms attack, 90 ms
   release) and the highs a peak detector (0.8 ms attack, 118 ms release).
3. The level gives a gain reduction. In the lows and mids it grows with the square of how far
   the level is above the threshold, which makes a very soft knee; the highs compress at about
   3.2:1 above −13 dB. The Character amount sets how much of that gain reduction applies, and
   the makeup gain.
4. The band's mid and side get that gain. The band's left and right then pass through a sine
   saturator, y = sin(kx)/k, gentle at normal levels; beyond its peak, the curve folds back down.
   Below 100 %, the saturated signal is partly mixed with the clean one. With Oversampling 2×,
   the saturators run at twice the sample rate between linear-phase filters.
5. Then the band's side signal is widened, and the three bands are added together.

How much each band's makeup, compression, saturation and width change with the amount was
measured at nine settings from 0 to 200 %, and Good Knob joins them with a smooth curve.

**Limiter, Fitted mode.** A stereo-linked look-ahead limiter. It estimates each sample's true
peak at 16× oversampling and lowers the gain in a straight line over 21 samples (0.44 ms) to
reach each peak in time. A slower stage (25 ms attack, 378 ms release) holds the gain down
through sustained loud passages. The output is trimmed to −0.1 dBFS.

**Limiter, Clean mode.** Also stereo-linked, with all gain maths in dB:

1. For each sample it works out how far the true peak is over −0.1 dBTP. It uses the larger of
   two estimates: an accurate 8× one, and the BS.1770-4 meter's own 4× one, so a standard
   meter reads at or below the ceiling.
2. It holds the largest of those over the last 21 ms (1 ms of look-ahead plus 20 ms of hold).
   That covers half a cycle of a 25 Hz note, so the gain stays put through a bass note instead
   of dipping on each peak of the wave.
3. After the hold the gain recovers with a 15 ms release. A slower stage (100 ms attack, 250 ms
   release) only takes on limiting that has lasted 50 ms, so dense passages get a steady floor
   while a single hit leaves no tail.
4. Two moving averages that together span the 1 ms look-ahead turn each change into an
   S-shaped ramp that reaches the needed gain exactly when the peak comes out.

**Latency.** Character's band split accounts for 150 samples at 48 kHz, and the limiter for 64:
the Clean mode's 1 ms of look-ahead plus 16 for its true-peak estimate; Oversampling 2× adds 31
to Character. The Fitted mode needs
only 29 (179 in all, as the processor Good Knob is fitted to reports), but it is delayed to
match the Clean mode, so switching modes never shifts the timing.

## How closely it matches

Each figure is how deeply Good Knob nulls against renders of the processor it's fitted to:
the level of the difference between the two outputs, relative to the output. Lower is closer;
at −60 dB the difference is a thousandth of the signal. All renders are at 48 kHz.

| Stage | Null depth | Notes |
|---|---|---|
| Bypass path | −127 dB | Latency and fractional delay. |
| EQ | −124 to −128 dB | Each band, across ±6 dB. |
| Limiter, Fitted mode | −107 dB | Default drive. At +12 dB: −98 dB on tones, −51 dB on noise. |
| Character | −48 to −61 dB | Four test renders. Each amount from 0 to 200 %: −56 to −61 dB. |

The Clean limiter mode is our own design, so it has no null depth.

## Status

Version 0.2.0, still in development. Download it from the
[Releases page](https://github.com/sebastianmattar/good-knob/releases), or build from source.
What changed in each version is in [CHANGELOG.md](CHANGELOG.md).
The plugin window (above) shows the whole chain at once: a board per stage with its controls,
level and gain-reduction meters, and the Limiter Mode switch, under a header with Compare A | B,
Bypass, Match Loudness and Oversampling. The In and Out boards show short-term and integrated
loudness. It scales from 75 to 200 %, and
every control explains itself in a tooltip.
The build workflow (`.github/workflows/build.yml`) builds macOS, Windows and Linux on every
push and checks each build with pluginval at strictness 10, clap-validator, a regression test
of the sound and, on macOS, Apple's AU validation (auval). It also builds the macOS and
Windows installers and installs each one on its runner to check it. The macOS builds have been used in
DAWs; the Windows and Linux builds, and the CLAP builds, haven't been tried in one yet.

## Installing

Each release on the [Releases page](https://github.com/sebastianmattar/good-knob/releases) has
an installer for macOS (VST3, AU, CLAP and Standalone, for Apple Silicon and Intel) and one for
Windows (VST3, CLAP and Standalone), and zips of the same builds for macOS, Windows and Linux.
The installers start with the release after 0.2.0; until then, use the zips.

**macOS installer.** Open `Good-Knob-x.y.z-macOS.pkg`. It isn't notarized by Apple, so the
first time macOS says it can't check it: open System Settings, Privacy & Security, and click
Open Anyway next to the message about Good Knob (on macOS 14 and earlier, Control-click the
file and choose Open). The installer puts every format in place; click Customize to leave some
out. It installs for all users, or choose your own user only, which installs into `~/Library`
and `~/Applications` and needs no administrator password. Then restart your DAW, or rescan
its plugins.

**Windows installer.** Run `Good-Knob-x.y.z-Windows-Setup.exe`. It's unsigned, so Windows may
show "Windows protected your PC": click More info, then Run anyway. Choose the formats; it
installs the VST3 into `C:\Program Files\Common Files\VST3`, the CLAP into
`C:\Program Files\Common Files\CLAP` and the app into `C:\Program Files\Good Knob`. Good Knob
appears in Apps & features, where you can uninstall it.

**macOS zip.** The builds are signed ad hoc but not notarized by Apple, so macOS blocks them until
you clear the flag it puts on downloaded files. Unzip, then in Terminal, from the unzipped folder:

```
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/CLAP
cp -R "Good Knob.vst3" ~/Library/Audio/Plug-Ins/VST3/
cp -R "Good Knob.component" ~/Library/Audio/Plug-Ins/Components/
cp -R "Good Knob.clap" ~/Library/Audio/Plug-Ins/CLAP/
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Good Knob.vst3" ~/Library/Audio/Plug-Ins/Components/"Good Knob.component" ~/Library/Audio/Plug-Ins/CLAP/"Good Knob.clap"
```

Then restart your DAW, or rescan its plugins. If Logic doesn't list the AU, run
`killall -9 AudioComponentRegistrar` and open Logic again. For the Standalone app, move
`Good Knob.app` to Applications and run `xattr -dr com.apple.quarantine "/Applications/Good Knob.app"`.

**Windows zip.** Copy the `Good Knob.vst3` folder into `C:\Program Files\Common Files\VST3`, and
`Good Knob.clap` into `C:\Program Files\Common Files\CLAP`. The builds are unsigned, so
Windows may warn before running the Standalone app.

**Linux.** Copy the `Good Knob.vst3` folder into `~/.vst3` and `Good Knob.clap` into `~/.clap`
(create them if they don't exist). The builds are for x86-64, made on Ubuntu 22.04.

## Building

You need CMake 3.25 or newer, a C++20 compiler and Git. Ninja is optional. JUCE 9.0.7 and
the CLAP extensions for JUCE are downloaded during the first configure. On Linux, install JUCE's
dependencies first; on Ubuntu or Debian:

```
sudo apt install ninja-build libasound2-dev libjack-jackd2-dev libfreetype-dev libfontconfig1-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev \
  libxrender-dev libxi-dev libegl-dev libglu1-mesa-dev mesa-common-dev
```

```
cmake -S plugin -B plugin/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build plugin/build
```

The builds land in `plugin/build/GoodKnob_artefacts/Release/`: `VST3/Good Knob.vst3`,
`CLAP/Good Knob.clap`, `AU/Good Knob.component` (macOS) and the Standalone app in
`Standalone/`. On macOS, add `-DGOODKNOB_COPY_AFTER_BUILD=ON` to the first command to copy the
plugins into `~/Library/Audio/Plug-Ins`.

**The regression test** renders a fixed test signal through Good Knob at ten settings and
compares each output with the one stored in `plugin/tests/golden/`. It fails when any output
differs by more than −100 dB (different compilers and systems differ by about −140 dB). It
also checks that both Compare A | B sets survive saving and loading a project:

```
cmake --build plugin/build --target gkregress
plugin/build/gkregress_artefacts/Release/gkregress check plugin/tests/golden
```

After an intentional change to the sound, run it with `write` instead of `check`, and commit
the new files with the change. Releases are made as described in [RELEASING.md](RELEASING.md).

`plugin/Source/dsp/` holds the signal processing. Every fitted constant is in
`ModelConfig.h`.

## Licence

Good Knob is released under the GNU Affero General Public License v3; see [LICENSE](LICENSE).
It is built with [JUCE](https://juce.com), used under the AGPLv3.

Made by Sebastian Mattar.
