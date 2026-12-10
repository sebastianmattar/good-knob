# Changelog

What changed in each version of Good Knob. The notes of each release on GitHub are taken from
its section here.

## 0.3.0 (2026-12-10)

### Added

- **Installers**: a .pkg for macOS, in which each format (VST3, AU, CLAP, Standalone) is a
  choice and which can install for all users or just you, and a Setup.exe for Windows (VST3,
  CLAP, Standalone) with an uninstaller. Neither needs Terminal or copying by hand. The zips
  stay for those who prefer them.
- **Undo and redo**, as keys at the bottom left and as Cmd+Z / Cmd+Shift+Z (Ctrl+Z / Ctrl+Y on
  Windows and Linux). They cover the changes made in the window, A | B switches and copies
  included, but not Bypass, Match Loudness or automation.
- **Integrated loudness** (INT) on the In and Out boards, gated as ITU-R BS.1770 says and
  measured from the start of playback, and the input's short-term loudness on the In board,
  with OUT−IN: how much louder the output is than the input.
- **A ceiling for the Fitted limiter**: the CEILING key, on by default. Fitted's true peaks,
  which passed its ceiling by up to +1.9 dBTP on loud noise, now stay at or below −0.1 dBTP on
  a BS.1770-4 meter. It takes up to 2 dB off loud noise and 1 dB off a loud mix, and adds no
  latency. Off, Fitted is the limiter exactly as fitted; sessions saved with earlier versions
  load with it off, in both A and B.
- **Presets**: Default, Gentle glue, Warm, Bright, Loud master, Clean master, Streaming master
  (true peaks at −1 dBTP) and Character only, in the PRESET menu at the bottom left and in the
  DAW's preset menu (AU factory presets, VST3 programs). A preset sets the sound, not
  Oversampling, Match Loudness or Bypass, and loading one can be undone.
- **gkbench**, a measuring tool for the source build: true peaks, aliasing, distortion, clicks,
  sample rates and CPU, in one report.

### Changed

- **Oversampling 2× is now the default**, so Character's saturation aliases far less at 44.1
  and 48 kHz. It adds 31 samples of latency (245 in all at 48 kHz) and about 0.8 % of a CPU
  core. 1× is still there, and is still the fitted sound; sessions saved with earlier versions
  keep their setting.
- The true peak on the Out board now also measures from the start of playback; clicking
  either board's readouts starts INT and dBTP again.
- In CLAP hosts, the Bypass key is now the same switch as the DAW's bypass for the plugin, as
  it already was in VST3 and AU hosts.
- The limiters' true-peak estimators take half the CPU time they did, with the same output to
  the bit. At its defaults Good Knob uses about 2.6 % of a CPU core at 48 kHz on an Apple M1
  Pro.

### Fixed

- Automating an EQ gain clicked, because the filters changed in one step per block. A change
  now glides over 20 ms, with the filter designed anew for every sample: a 12 dB jump leaves a
  −33 dB click no more, only the steady floor above 5 kHz.
- Switching Oversampling, a bypass, Limiter Mode or Match Loudness, and jumps of Output Gain or
  Character, left faint clicks, up to −59 dB above 5 kHz (Oversampling), because their fades
  were straight lines, whose corners click. Every fade and glide now follows one smooth curve,
  which keeps moving smoothly when automation changes its target midway; all of them stay
  below −100 dB, at the floor of the steady sound.

## 0.2.0 (2026-12-08)

### Added

- **CLAP** builds on macOS, Windows and Linux, and **Linux** builds (VST3, CLAP, Standalone).
- **Match Loudness**, in the header. It turns the output down to the loudness of the input, so
  switching Good Knob in and out with your DAW's bypass compares like with like. Loudness is
  measured as in ITU-R BS.1770 (short-term, over the last 3 seconds). The correction only turns
  down, follows the music over about a second, and switching Match Loudness on or off takes
  20 ms. It is off by default.
- **Bypass**, in the header: bypasses the whole plugin, crossfading over 20 ms and keeping the
  latency, so nothing shifts in time. While it is on, every board turns face down. In VST3 and
  AU hosts it is the same switch as your DAW's bypass for the plugin.
- **Compare A | B**, in the header: two sets of settings to switch between, and a key that
  copies the current set to the other. Oversampling and Match Loudness stay as they are when you
  switch. Both sets are saved with your project.
- **LUFS and dBTP readouts** on the Out board: the output's short-term loudness, and its
  highest true peak since you last clicked the readouts. The true peak turns red above 0 dBTP.
  Like the Out meters, they measure what leaves the plugin, so while it is bypassed they show
  the input.
- **Tooltips** on every control.
- A regression test of the sound, run on every build in CI on all three systems.

### Fixed

- At unusual sample rates, some filters were designed above the Nyquist frequency and could
  output NaN. Every filter frequency now stays below 0.45 times the sample rate.
- Screen readers read the Clean limiter mode's description with a garbled minus sign.
- macOS, when built from source: the VST3 bundle's signature was broken, because a file is
  added after JUCE signs it. Every bundle is now signed again as the last build step.

## 0.1.1 (2026-12-08)

### Fixed

- macOS: the bundles are signed (ad hoc), so macOS no longer reports them as damaged. Version
  0.1.0's bundles had broken or missing signatures.
- The macOS install instructions, which now include clearing the download quarantine.

## 0.1.0 (2026-12-08)

The first release, for macOS (VST3, AU, Standalone; Apple Silicon and Intel) and Windows (VST3,
Standalone).

- Input and output gain, a three-band EQ, Character (three-band compression with saturation and
  width) and a true-peak limiter, fitted by measurement to a commercial mix-bus processor.
- A Clean limiter mode of our own design, for the end of a mastering chain.
- Optional 2× oversampling for Character's saturators.
- Bypasses and limiter mode switches that crossfade, and a DAW bypass that keeps the latency.
- The window: five stage boards with their meters, scalable from 75 to 200 %.
