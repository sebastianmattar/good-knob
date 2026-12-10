# Product

<!-- impeccable:product-schema 1 -->

## Platform

web

## Stack

Two surfaces, two stacks (decided 2026-12-07):

- **Plugin window:** JUCE Components with a custom LookAndFeel, inside the existing JUCE 9.0.7 CMake project (`plugin/`). A JUCE WebView UI was considered and declined; `JUCE_WEB_BROWSER` stays 0. This surface is not HTML. The web detector and browser tools don't apply to it. Verify it by building the Standalone target and capturing its window.
- **Web page:** static HTML/CSS, no build step, hosted on GitHub Pages. That page and the GitHub repository are the product's only web presence: no other site or domain (decided 2026-12-07).
- **Repository and releases:** one public GitHub repository named `good-knob`. The page is served from its `docs/` folder. GitHub Actions builds macOS (VST3, AU, CLAP), Windows and Linux (VST3, CLAP) from the same CMake project on every push, validates them (pluginval, clap-validator, auval, and a regression test of the sound against `plugin/tests/golden/`), and on each release tag publishes the zips to GitHub Releases with that version's section of `CHANGELOG.md` as the notes (`RELEASING.md`). CLAP comes from the clap-juce-extensions, pinned in `plugin/CMakeLists.txt` (added 2026-12-08). `LICENSE` holds the AGPL-3.0 text.
- **Measurement harness:** `measure/` (Python harness, renders, Live set) stays local and is gitignored as a whole. It is never published.

## Users

Musicians and engineers who mix in a DAW and want one processor on the mix bus that does EQ, multiband compression with saturation, and true-peak limiting. Good Knob will be released publicly and for free, so these users are strangers who install it from the web page. Nothing more specific about the audience (genre, experience level, DAW) has been established yet.

## Product Purpose

Good Knob is a free, open-source (AGPLv3) mix-bus processor for macOS (VST3, AU, CLAP, Standalone), Windows and Linux (VST3, CLAP, Standalone). Its signal chain is input gain → 3-band EQ → Character (a 3-band mid/side compressor with per-band sine saturation, amount 0–200 %) → true-peak limiter → output gain. Its sound is fitted to a reference commercial plugin by black-box measurement only: test signals go in, the outputs are measured, and Good Knob's own DSP is fitted to the results. Nothing is decompiled or copied.

For the project, success means the plugin nulls deeply against renders of the reference, stage by stage and for the whole chain, and that the stages still open get closed (see Capabilities and Constraints).

## Positioning

Every stage is fitted by measurement, and the fit is published as a number: the null depth against the reference for each stage. The plugin's source is open, while the measurement harness that produced the numbers stays private. A neighbouring "analog-style bus processor" can't truthfully claim measured null depths per stage and open source together.

Public material never names the reference plugin (decided 2026-12-07). The positioning stands on the method and the numbers alone: "fitted to a commercial mix-bus processor by measurement", never which one.

## Operating Context

- Runs inside a DAW host or as the Standalone app, on macOS (VST3, AU, CLAP), Windows and Linux (VST3, CLAP); macOS and Windows are target platforms (decided 2026-12-07), Linux and CLAP were added 2026-12-08. Only the macOS VST3 and AU builds have been used in a DAW so far; every build passes pluginval at strictness 10 and clap-validator in CI, and macOS passes auval. The window has to look the same everywhere, so fonts are embedded rather than taken from the system.
- Sits on the mix bus. The host shows and automates the parameters with its own generic display: Character appears there as 0–1, while the plugin window shows it as amount 0–200 % (amount = 200 × parameter).
- Reports its stages' latency to the host.
- The development loop runs through Ableton Live at 48 kHz: render the test reel through the reference, analyse, fit one stage, rebuild, match the plugin against every render, then null-test on real music. `measure/RENDERING.md` documents it (local only, like all of `measure/`).

## Capabilities and Constraints

**Controls** (parameter names, ranges and defaults are fixed by the fit and by saved sessions; UI work never changes IDs, ranges, tapers or defaults):

| Control | Range | Default |
|---|---|---|
| Input Gain | ±12 dB | 0 |
| Output Gain | ±12 dB | 0 |
| EQ Low / Mid / High Gain | ±6 dB each | 0 |
| EQ Bypass | on/off | off |
| Character | 0–1, shown as amount 0–200 % | 0.5 (100 %) |
| Character Bypass | on/off | off |
| Limiter Input Gain | 0–12 dB, exponential taper `12·(e^(0.629x)−1)/(e^0.629−1)` | 5 dB |
| Limiter Bypass | on/off | off |
| Limiter Mode | Fitted / Clean | Fitted |
| Limiter Ceiling | on/off | on |
| Oversampling | 1x / 2x | 2x |
| Match Loudness | on/off | off |
| Bypass | on/off | off |

Host-facing values are formatted to three decimals with no unit label, which the measurement harness depends on. The plugin window may show units itself.

**Oversampling** (added 2026-12-08) is also Good Knob's own: 2x runs Character's saturators at twice the rate (linear-phase filters, 31 samples more latency while on, so the host re-aligns when it's switched). The window shows it as 1x | 2x segments in the header. 2x is the default since 0.3.0 (the user's decision, 2026-12-09); 1x stays the fitted sound, and sessions store the value, so older ones keep theirs (gkregress checks this).

**Match Loudness** (added 2026-12-08) is Good Knob's own: it turns the output down by the difference between the input's and the output's short-term loudness (BS.1770, 3 s), never up, by at most 24 dB, gliding over about 1 s and held through silence, so the DAW bypass compares at equal loudness. The window shows it as a toggle key in the header, with the correction in mono when on. The Out board also shows the output's short-term LUFS, its integrated LUFS and its highest true peak (dBTP); the In board shows the input's short-term and integrated LUFS and OUT−IN, the output's short-term loudness minus the input's (added 2026-12-08). Integrated loudness is gated as BS.1770 says (checked against EBU Tech 3341 test 4 in the regression test); it and the true peak measure from the start of playback, or from a click on the readouts.

**Bypass** (added 2026-12-08) is the whole plugin's bypass, a parameter the plugin reports as its bypass parameter, so VST3, AU and CLAP hosts switch it with their own bypass. For CLAP, plugin/CMakeLists.txt patches clap-juce-extensions to flag it CLAP_PARAM_IS_BYPASS, which the wrapper doesn't do (upstream issue #15; added 2026-12-08). It crossfades over 20 ms to the input delayed by the latency, like the stage bypasses. The window shows it as a BYPASS key in the header, left of Match Loudness; while it is on, every leaf lies face down, as a bypassed stage's does. The Out meters and readouts measure the plugin's output after the bypass, so while bypassed they show the input; the gain-reduction meters rest.

**Undo and redo** (added 2026-12-08) cover the changes made in the window, recorded from parameter gestures, so automation and the host's own controls are left out; A | B switches and copies are steps too, Bypass and Match Loudness are not. The history lives in the processor, so it survives closing the window, and is cleared when the host loads a state.

**Installers** (added 2026-12-08): a macOS .pkg (one choice per format, for all users or the current user) and an Inno Setup installer for Windows, built and test-installed in CI (`packaging/`). Both unsigned; notarizing the macOS one would need a paid Apple Developer account.

**Compare A | B** (added 2026-12-08) is not a parameter: two stored sets of the sound's settings (everything but Oversampling, Match Loudness and Bypass), switched in the header and saved in the plugin state. A switch moves the parameters as gestures, so the host sees it like a change of the controls.

**Presets** (added 2026-12-09, the user's "do 7"): eight factory presets in `plugin/Source/Presets.h` (Default, Gentle glue, Warm, Bright, Loud master, Clean master, Streaming master at −1 dBTP, Character only). A preset sets every compare-slot setting, unlisted ones to their defaults, never Oversampling, Match Loudness or Bypass; loading is one undo step. Hosts see them as programs (AU factory presets, VST3 program list; CLAP has none through the wrapper). The current program is the last loaded and is saved with the state; a host asking for the current program again does nothing, a host's program change loads on the message thread after its call returns, and a state loaded before then cancels it (an immediate load inside the host's call made pluginval's state-restoration test fail at random). The window's PRESET foot key names the preset the settings equal (DESIGN.md, Preset Key). gkbench's presets section measures each on a mix.

**Limiter Mode** (added 2026-12-08) is Good Knob's own, not the reference's: Fitted is the measured limiter, Clean an own design for mastering (steady gain on bass, no tail after a single hit, true peaks ≤ −0.1 dBTP on a BS.1770-4 meter). The window shows it as two mode segments, FITTED | CLEAN, on the Limiter board (DESIGN.md, Mode Segments).

**Limiter Ceiling** (added 2026-12-09) is also Good Knob's own: a true-peak limiter after the Fitted mode, holding −0.1 dBTP (Clean has its own). It is the Clean limiter with a 2 ms hold, a 5 ms release and no slow stage, and its look-ahead is the delay Fitted already has to match Clean's latency, so it adds none. It is a switch, on by default, by the user's decision (2026-12-09): always on, it moved Fitted's nulls against the reference from −107 to about −50 dB on loud material, so off keeps the limiter exactly as fitted. Sessions saved before it existed load with it off. The reference nulls are measured with it off and Oversampling at 1x (the harness sets both). It costs about 0.55 % of a CPU core at 48 kHz on an M1 Pro (1.2 % before the limiters' true-peak estimators were vectorized across phases, 2026-12-09, bit-identical). The window shows it as the CEILING key under the CLEAN segment, disabled in Clean mode (DESIGN.md, Ceiling Key).

**Metering data available:** the Character stage exposes gain reduction for the low, mid and high bands (`Character::gainReductionDb()`), and the limiter exposes its gain reduction (`FittedLimiter::gainReductionDb()` plus the ceiling's, or `CleanLimiter`'s in Clean mode). Both reach the plugin window through lock-free atomics the editor reads at 30 Hz, together with left and right sample peaks before and after the chain.

**Not implemented:** Good Knob has no external sidechain, so the window shows no sidechain control.

**Current window:** the designed editor in `plugin/Source/PluginEditor.cpp`, with its palette and type, layout, look and controls in `plugin/Source/ui/` (direction in `.impeccable/surfaces/`).

**Terminology:** Character, amount, Limiter Input Gain (the limiter's drive), bypass (per stage), null / null depth, render, reel.

**Open model facts:** Character amounts are fitted at 0, 25 … 200 % and null −56 to −61 dB at every amount. Still open: content above 20 kHz (−50.5 dB), a 250 Hz pump (−40 dB), the attack of a 5 kHz level step, and the high band's release (a compromise). Input above 0 dBFS into Character nulls −24 to −38 dB at +12 dBFS, although the harmonics match within about 1 dB. In Fitted mode the limiter's true peaks overshoot its −0.1 dBFS ceiling (up to +0.7 dBTP on the measurement signals, +2 dBTP on loud white noise), as the reference's do (+0.71 dBTP in its render 16); the ceiling (on by default) and the Clean mode don't let them. Latency is 214 samples at 48 kHz in both modes at 1x, 245 at 2x (the Fitted mode alone would need the reference's 179). Not measured yet: the reference at 44.1 and 96 kHz, and real music. Constants given in samples were measured at 48 kHz only.

**Licensing:** JUCE is used under AGPLv3, so the release is AGPLv3 (`LICENSE`), and the plugin's source must be available to users. The local measurement harness is not part of the plugin and is not published.

**Repository:** https://github.com/sebastianmattar/good-knob, public since 2026-12-08. The window's bottom-right corner links to it, next to the version and the AGPL-3.0 notice. The per-stage null depths are in the README (the window's Measured panel was removed on 2026-12-08).

**Undecided product facts:** code signing and notarization for release.

## Brand Commitments

- **Own name, UI and code.** Nothing of the reference's name, window, layout or code is copied. If the plugin window resembles the reference's window, that is a defect.
- **The public name is "Good Knob"** (decided 2026-12-07). It is what users see in the plugin window, on the web page and in the release. The code was renamed from the working name "BusModel" the same day: CMake target `GoodKnob`, `PRODUCT_NAME "Good Knob"`, plugin code `Gdkn`, state tag `GoodKnob`.
- **The maker is Sebastian Mattar** (decided 2026-12-07): `COMPANY_NAME "Sebastian Mattar"`, manufacturer code `Smtr`, bundle ID `com.sebastianmattar.goodknob`.
- **The reference is never named** in anything public: the plugin window, the web page, the repository (code, file names, git history), release notes (decided 2026-12-07).

## Evidence on Hand

- **Null-test results per stage** (README; `measure/results/match/*.json`, `measure/results/fit/*.json`): bypass path −127 dB (render 02); EQ −124 to −128 dB (renders 03, 06–11); limiter −107 dB (renders 05, 14) and, at +12 dB drive, −107 dB on level steps, −98 dB on tones, −51 dB on noise (render 15); Character −51 / −48 / −61 / −51 dB overall (renders 04 / 13 / 12 / 01), −57 to −68 dB per test on tones, level steps and stereo noise; on the Character reel at nine amounts from 0 to 200 %, −56 to −61 dB overall.
- **Measurement plots** of the plugin (`measure/results/clone/*.png`): frequency response, dynamics, multiband, stereo and static curves. They are regenerable and gitignored (local only).
- **Renders of the reference** (`measure/renders/*.wav`): local and gitignored. They are audio produced by a commercial plugin; publishing them is not approved.
- **Absent, never to be fabricated:** a designed UI, a logo or wordmark, audio demos or before/after examples, users, testimonials, reviews, download counts, a Windows build, and any listening or blind-test results.

## Product Principles

1. **Measured, not claimed.** Any statement about how close Good Knob gets cites a null depth the repository actually measured, at the depth measured. Public material says that Good Knob is close and was made by measuring; it does not list the remaining gaps (decided 2026-12-08). Those stay in the local measurement notes.
2. **Its own instrument.** Good Knob's identity owes nothing to the reference. Resemblance is a defect, not a tribute.
3. **Only what exists.** The window and the page show the controls, meters and stages the plugin really implements, and no more.
4. **Sessions don't break.** Parameter IDs, ranges, tapers and defaults are fixed by the fit and by users' saved projects. UI and naming changes never touch them.
5. **Open by licence.** The plugin's source is part of what is released, and the web page and the window point to it. The measurement harness is not released; only its numbers are.
