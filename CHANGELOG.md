# Changelog

What changed in each version of Good Knob. The notes of each release on GitHub are taken from
its section here.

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
