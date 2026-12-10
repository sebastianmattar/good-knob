---
name: Good Knob
description: A boxed-software manual's tab rail; one full-strength board per stage, ink controls on milk acetate.
colors:
  milk: "#eeebe3"
  ink: "#16171a"
  ink-quiet: "#5a554c"
  cap-white: "#ffffff"
  vermilion: "#c22d17"
  oxide-orange: "#e2702a"
  chrome-yellow: "#f0c232"
  grass: "#4c9844"
  teal: "#17979a"
  ultramarine: "#2a4bb0"
  violet: "#5f41d6"
  leaf-oxide: "#eddfd0"
  leaf-chrome: "#eee7d1"
  leaf-grass: "#dee3d3"
  leaf-teal: "#d8e3dc"
  leaf-ultramarine: "#dadbde"
  leaf-violet: "#e6e1e2"
typography:
  wordmark:
    fontFamily: "Barlow Semi Condensed, Arial Narrow, sans-serif"
    fontSize: "28px"
    fontWeight: 700
    lineHeight: 1
    letterSpacing: "0.02em"
  tab:
    fontFamily: "Barlow Semi Condensed, Arial Narrow, sans-serif"
    fontSize: "14px"
    fontWeight: 700
    lineHeight: 1
    letterSpacing: "0.06em"
  label:
    fontFamily: "Barlow Semi Condensed, Arial Narrow, sans-serif"
    fontSize: "12px"
    fontWeight: 700
    lineHeight: 1.15
    letterSpacing: "0.08em"
  label-sm:
    fontFamily: "Barlow Semi Condensed, Arial Narrow, sans-serif"
    fontSize: "11px"
    fontWeight: 700
    lineHeight: 1.2
    letterSpacing: "0.08em"
  key:
    fontFamily: "Barlow Semi Condensed, Arial Narrow, sans-serif"
    fontSize: "13px"
    fontWeight: 700
    lineHeight: 1
    letterSpacing: "0.08em"
  row-name:
    fontFamily: "Barlow Semi Condensed, Arial Narrow, sans-serif"
    fontSize: "15px"
    fontWeight: 700
    lineHeight: 1.3
  tip:
    fontFamily: "Barlow Semi Condensed, Arial Narrow, sans-serif"
    fontSize: "14px"
    fontWeight: 500
  value-hero:
    fontFamily: "Overpass Mono, ui-monospace, monospace"
    fontSize: "22px"
    fontWeight: 700
    lineHeight: 1.35
  value:
    fontFamily: "Overpass Mono, ui-monospace, monospace"
    fontSize: "15px"
    fontWeight: 700
    lineHeight: 1.45
  readout:
    fontFamily: "Overpass Mono, ui-monospace, monospace"
    fontSize: "13px"
    fontWeight: 700
    lineHeight: 1.3
  mono-small:
    fontFamily: "Overpass Mono, ui-monospace, monospace"
    fontSize: "12px"
    fontWeight: 500
    lineHeight: 1.3
  scale:
    fontFamily: "Overpass Mono, ui-monospace, monospace"
    fontSize: "9.5px"
    fontWeight: 500
    lineHeight: 1.25
  headline:
    fontFamily: "Literata, Georgia, serif"
    fontSize: "27px"
    fontWeight: 600
    lineHeight: 1.3
  title:
    fontFamily: "Literata, Georgia, serif"
    fontSize: "16px"
    fontWeight: 600
    lineHeight: 1.35
  body:
    fontFamily: "Literata, Georgia, serif"
    fontSize: "14.5px"
    fontWeight: 400
    lineHeight: 1.35
  body-small:
    fontFamily: "Literata, Georgia, serif"
    fontSize: "13px"
    fontWeight: 400
    lineHeight: 1.25
rounded:
  none: "0px"
  tab: "5px"
spacing:
  focus-offset: "3px"
  board-gap: "6px"
  caption-gap: "8px"
  leaf-inset: "10px"
  foot-inset: "12px"
  panel-inset: "14px"
  gutter: "24px"
  header-gap: "48px"
components:
  stage-board:
    backgroundColor: "{colors.grass}"
    rounded: "{rounded.none}"
    padding: "{spacing.leaf-inset}"
  acetate-leaf:
    backgroundColor: "{colors.leaf-grass}"
    textColor: "{colors.ink}"
    rounded: "{rounded.none}"
  stage-tab:
    backgroundColor: "{colors.grass}"
    textColor: "{colors.ink}"
    typography: "{typography.tab}"
    rounded: "{rounded.tab}"
    height: "28px"
  stage-tab-active:
    height: "34px"
  bypass-key:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.key}"
    rounded: "{rounded.none}"
    height: "26px"
  bypass-key-bypassed:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.milk}"
  header-segment:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.mono-small}"
    rounded: "{rounded.none}"
    width: "39px"
    height: "24px"
  header-segment-selected:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.milk}"
  size-box:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.mono-small}"
    rounded: "{rounded.none}"
    width: "76px"
    height: "24px"
  mode-segment:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.key}"
    rounded: "{rounded.none}"
    width: "72px"
    height: "24px"
  mode-segment-selected:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.milk}"
  ceiling-key:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.key}"
    rounded: "{rounded.none}"
    width: "72px"
    height: "24px"
  ceiling-key-on:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.milk}"
  compare-segment:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.key}"
    rounded: "{rounded.none}"
    width: "31px"
    height: "24px"
  compare-segment-selected:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.milk}"
  copy-key:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.key}"
    rounded: "{rounded.none}"
    width: "76px"
    height: "24px"
  header-bypass-key:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.key}"
    rounded: "{rounded.none}"
    width: "76px"
    height: "24px"
  header-bypass-key-bypassed:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.milk}"
  match-key:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.key}"
    rounded: "{rounded.none}"
    width: "124px"
    height: "24px"
  match-key-on:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.milk}"
  loudness-readout:
    textColor: "{colors.ink}"
    typography: "{typography.readout}"
    height: "16px"
  tooltip:
    backgroundColor: "{colors.milk}"
    textColor: "{colors.ink}"
    typography: "{typography.tip}"
    rounded: "{rounded.none}"
    padding: "6px 10px"
  knob-cap:
    backgroundColor: "{colors.cap-white}"
    textColor: "{colors.ink}"
    typography: "{typography.value}"
  over-flag:
    backgroundColor: "{colors.vermilion}"
    textColor: "{colors.milk}"
    typography: "{typography.label}"
    height: "26px"
  foot-key:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.label-sm}"
    rounded: "{rounded.none}"
  preset-key:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.label-sm}"
    rounded: "{rounded.none}"
  source-link:
    backgroundColor: "transparent"
    textColor: "{colors.ink}"
    typography: "{typography.label-sm}"
    rounded: "{rounded.none}"
---

# Design System: Good Knob

## Overview

**Creative North Star: "The Manual's Tab Rail"**

Good Knob looks like the tabbed section dividers of a boxed-software manual laid flat on a desk. A milk ground carries a row of index tabs, each tab leading into its own full-strength coloured section board, and on each board sits a sheet of milk acetate (the leaf) punched with two binder holes. Every control and every measured value is printed in ink on that acetate. The signal chain reads left to right as the rail itself: In, EQ, Character, Limiter, Out, joined by ink arrows between the tabs.

The system is dense but not crowded: one window, every stage visible at once, the controls leading and the meters confirming beneath them. Colour is structural, never decorative: a hue tells you which stage you are in and nothing else. Type is split three ways by what it says: a condensed grotesk names things, a mono reports what the plugin sets or measures, and a book serif speaks only where the product explains itself at length, which is the web page. The window has no serif: its only sentences are its tooltips, set in the grotesk.

The world rejects the grey graphite hardware panel with a single orange accent. It also owes nothing to the commercial processor the sound is fitted to: any resemblance to that product's window is a defect.

**Key Characteristics:**
- Milk ground, five full-strength stage boards, ink everything else.
- Acetate leaves with two punched holes and one short hard shadow.
- Stepped index tabs with one sloped shoulder; the active stage's tab rises.
- Square corners everywhere except the tabs.
- Condensed caps for names, mono for numbers, serif only for the web page's prose; the window's tooltip sentences are the grotesk in sentence case.
- No easing: every state change lands in two discrete frames.

## Colors

Chalky, full-strength process hues on a warm milk paper, printed over in near-black ink.

### Primary
- **Ink** (`ink`): every control, every value, every meter fill, every outline and focus ring. Knob value arcs, bypass keys, header segments and keys, the size box, peak and gain-reduction bars, the tooltip rule and text are all ink. Track and trough fills are ink at low alpha (0.14 for knob tracks, 0.1 for meter troughs, 0.12 to 0.25 for rules).
- **Milk** (`milk`): the window ground and the text colour on any ink-filled or dark-hue surface (selected header, compare and mode segments, the bypassed keys, the matched key, the Out tab, the over flag). It is also the tooltip slip's ground.

### Secondary: the stage hues
Each hue belongs to exactly one board and its tab.
- **Oxide Orange** (`oxide-orange`): In.
- **Chrome Yellow** (`chrome-yellow`): EQ.
- **Grass** (`grass`): Character, the widest board.
- **Teal** (`teal`): Limiter.
- **Ultramarine** (`ultramarine`): Out. Its tab label flips to milk because ink on ultramarine is too dark.
- **Violet** (`violet`): kept for the web page's measured results; never a stage. The window no longer uses it: its Measured tab and panel were removed on 2026-12-08, and their figures moved to the README.

### Tertiary
- **Vermilion** (`vermilion`): the over state. A 5px cap across the top of the Out level bars, the filled "OVER 0 dBFS" flag in the Out board's foot, and the dBTP readout's value when the true peak is over 0 dBTP. Nothing else.

### Neutral
- **Acetate leaves** (`leaf-oxide` through `leaf-violet`): milk with 10% of the board's hue showing through.
- **Ink Quiet** (`ink-quiet`): secondary text off the stage boards: the version number, the licence notice and the header captions (OVERSAMPLING, SIZE).
- **Stage-quiet ink** (ink mixed 32% toward the board hue, no fixed token): secondary text on a stage leaf such as band frequencies, meter captions, the Out readout captions (LUFS, dBTP), channel letters and scale numbers. It holds 6.6:1 or better against every leaf.
- **Cap White** (`cap-white`): knob caps only.

**The One Board, One Hue Rule.** A stage hue fills that stage's board and tab and nothing else. It never colours a control, a value, a meter fill or a button.

**The Vermilion Means Over Rule.** Vermilion marks an over (or, on future surfaces, an error): the Out meter caps, the OVER flag, and the dBTP value above 0 dBTP, which is an over too. It is never a brand accent, a hover, or a highlight.

**The Never Tinted Prose Rule.** On a violet surface, quiet text is Ink Quiet, never violet: tinted text there reads as a link.

## Typography

**Display / Label Font:** Barlow Semi Condensed 500 and 700 (fallback Arial Narrow, sans-serif); 500 only in tooltips
**Value Font:** Overpass Mono 500 and 700 (fallback ui-monospace)
**Prose Font:** Literata 400 and 600 (fallback Georgia, serif), for the web page's prose; not embedded in the plugin

All six faces are embedded (OFL), so the window renders identically on macOS and Windows; the web page should self-host the same files.

**Character:** A tight, upright grotesk set in tracked caps does the naming like the printed tabs of a manual; a sturdy mono reports numbers like a readout; a warm book serif appears only where the product explains its method, which is the web page, not the window. In the window the grotesk also carries the tooltips' short sentences, at its lighter weight and in sentence case.

### Hierarchy
- **Wordmark** (700, 28px, tracking 0.02em, caps): "GOOD KNOB" in the header.
- **Tab** (700, 14px, tracking 0.06em, caps): stage tab labels.
- **Label** (700, 12px, tracking 0.08em, caps): control captions (GAIN, AMOUNT, INPUT GAIN, LOW / MID / HIGH) and the source line.
- **Label Small** (700, 11px, tracking 0.08em, caps): meter captions, channel and band letters, column headers, the header captions (OVERSAMPLING, SIZE), the Out readout captions. Units keep their case (dBTP).
- **Key** (700, 13px, tracking 0.08em, caps): bypass keys (the stages' and the header's), mode and compare segments, the copy and match keys. On the matched key the correction beside MATCHED is mono 700 at 12px, on the same baseline as the caps.
- **Tip** (500, 14px, no tracking, sentence case): tooltip sentences, the window's only prose.
- **Value Hero** (mono 700, 22px): the Character amount, the one oversized value.
- **Value** (mono 700, 14 to 16px): knob values; 15px for gains, 14px for EQ, 16px for limiter drive.
- **Readout** (mono 700, 13px): peak and gain-reduction numbers under the meters, the Out leaf's LUFS and dBTP values, null depths at 13.5px.
- **Mono Small** (mono 500, 11 to 12px): version, band frequencies, header segments, the size box.
- **Scale** (mono 500, 9.5px): meter scale numbers. Small print never renders below 8.5 screen pixels, whatever the window scale.
- **Headline / Title / Body / Body Small** (Literata 600 27px, 600 16px, 400 14.5px, 400 13px): the web page's headings and explanatory prose; not used in the window.

**The Three Voices Rule.** Grotesk names, mono reports, serif explains. A number the plugin sets or measures is always mono; serif never appears on a stage board. The window has no serif, so its only sentences, the tooltips, are the grotesk at 500 in sentence case; names stay in 700 caps.

**The True Minus Rule.** Negative numbers use the minus sign (U+2212), never a hyphen; signed gains carry an explicit "+"; a level below the meter floor is an em dash. Units keep their own case inside caps captions (dB, dBFS, Hz, kHz).

## Layout

A fixed 960 x 600 canvas at 8:5, scaled as a whole between 75% and 200% (a size menu with presets 75 / 100 / 150 / 200, plus a free corner resize locked to the aspect ratio). Nothing reflows; the window is one composition.

- **Header** (0 to 60px; controls at y 20, 24px tall): wordmark at the 24px gutter; at the right, four groups: A | B with COPY TO B, then BYPASS with MATCH LOUDNESS, then OVERSAMPLING 1× | 2×, then SIZE and its box, which ends flush with the Out board's right edge. The groups are placed right to left from the size box, each ending 48px clear of the next group's first mark (a caption's measured text or a key's edge). A caption (label small, Ink Quiet) sits 8px before its control; the copy key sits 8px after the compare segments, and BYPASS 8px before MATCH LOUDNESS, the pair you compare with. Since 2026-12-08 (the BYPASS key) the compare segments have no caption: the header had no room for one more key and the COMPARE caption, and the copy key beside them names the pair; their tooltips and accessible titles say "Compare A / B". One 48px rhythm across the header; since 2026-12-08 the oversampling segments are placed from the SIZE caption's measured width rather than a fixed 24px from its label box.
- **Corner** (below the boards, baseline 592): the version and the licence notice (AGPL-3.0), both mono in Ink Quiet, and the SOURCE CODE link, 14px apart, ending flush with the Out board's right edge, clear of the resize corner.
- **Tab rail** (above the boards, from y 60): five stage tabs, stepped up toward Character (28 / 32 / 38 / 32 / 28px tall). Ink arrows (1.5px, 7px heads) run from each tab's shoulder to the next board, 12px above the board tops.
- **Boards** (y 98 to 576): widths 118 / 196 / 260 / 196 / 118 with 6px gaps inside the 24px gutter. Character is the widest board and carries the largest knob (116px). Leaves inset 10px from their board.
- **Shared rows**: every board places caption, knob, meter caption, meter (158px tall), names, readout and bypass foot on the same y lines, so the chain reads as one row of instruments. One extra row, at y 276 to 300, holds the Limiter's mode segments: no existing row could take a 24px control there, so it sits in the controls zone between the drive value and the meter caption, level with Character's amount value. The Limiter's Ceiling key takes no row either: it stands in the meter zone, in the column under CLEAN that the single gain-reduction bar leaves empty, its top on the meter's top (y 330). The In and Out leaves' loudness readouts take a band around it (three rows, y 254 to 308, centred between the gain value and the meter caption) rather than rows of their own; on both leaves the rows mean the same thing (short-term, then integrated loudness), so input and output read across the chain.

**The Shared Rows Rule.** Controls, meters, readouts and bypass keys sit on the same horizontal rows across all boards. A new stage element takes an existing row before it invents one; the readout band holds the Limiter's mode segments and the In and Out loudness readouts, and the Limiter's meter zone holds its Ceiling key.

For the web page: keep the 24px gutter, the 6px board gap and the 10px leaf inset; below roughly 960px the rail should stack boards vertically in chain order rather than shrink them.

**The web page** (`docs/index.html`, GitHub Pages) is a printed datasheet in this world: a 460px spec column (wordmark, DATASHEET line, a Literata lede, DOWNLOAD as an ink block beside an outlined SOURCE, ruled CONTROLS and PERFORMANCE tables) behind one 1.5px ink column rule, then a reading column of numbered figures (FIG. 1 is the window) and ruled tables. Section heads are 17px ink caps under a full-width 1.5px ink rule; table rules are ink at 18%; explanatory sentences are Literata, numbers Overpass Mono. Stage hues appear only inside figures. Below 1000px the spec column stacks on top; below 640px each figure switches to its narrow, stacked variant (`docs/diagrams/*-narrow.png`, drawn by `measure/make_diagrams.py`) and the null table stacks name and value over the note.

## Elevation & Depth

Flat paper with exactly one depth device. Boards, tabs and the ground are flat colour. Each acetate leaf casts one short hard shadow: a 2px down-right offset of its board hue darkened (no blur). The two punched holes show the board through, with the same darkened hue as an inner rim at the upper left. The bypassed leaf has no lift; it lies face down (see Components). The tooltip slip is flat too: a 1px ink rule, no shadow.

### Shadow Vocabulary
- **Leaf edge** (2px x, 2px y, 0 blur, board hue at 71% brightness): only under an acetate leaf on its own board.

**The One Short Shadow Rule.** Only an acetate leaf casts a shadow, and only its own 2px edge. No soft shadows, glows or stacked elevation anywhere; this device is the acetate's thickness and never transfers to buttons, cards or the ground.

## Shapes

Everything is rectangular with square corners: boards, leaves, bypass keys, header segments and keys, the size box, meter bars, the over flag, the tooltip slip. Circles appear only where a physical object is round: knob caps and tracks, and the two punched holes. The only rounded corners belong to the index tabs (5px), each with one flush edge and one sloped shoulder (12px run) whose foot tucks under its board. Stage tabs slope to the right.

**The Square Except Tabs Rule.** Corner radius is 0 everywhere except index tabs (5px). A rounded button or card breaks the paper-divider illusion.

## Components

### Stage Board and Acetate Leaf
- **Board:** full-strength stage hue, square, the tab growing out of its top-left.
- **Leaf:** the hue's leaf tint, inset 10px, one 2px hard shadow, two 9px punched holes 18px apart centred near the top.
- **Face down (bypassed):** the leaf turns over. It becomes hue mixed 68% toward milk, hatched with 1px diagonal lines at 9px pitch in the darkened hue at 22% alpha, and its contents dim to 86% opacity but stay live and editable. The stage's tab drops 6px.

### Stage Tab
- **Shape:** hue fill, 5px corners, one sloped shoulder, label 12px from the flush edge.
- **States:** the active stage (hovered or holding keyboard focus) rises 6px in two 3px steps. A bypassed stage cannot be active.
- **Label:** ink, except milk on ultramarine.

### Knob
- **Construction:** an ink value arc over an ink-at-14% track (stroke 7.5% of diameter, minimum 4px), a cap-white cap at 64% of the radius with a 1.5px ink outline, an ink pointer with a rounded end. 270-degree sweep.
- **Bipolar knobs** (gains, EQ) draw the arc from 12 o'clock; unipolar ones (amount, drive) from the start.
- **Hover:** the cap outline thickens to 2.5px. **Focus:** a 1.5px ink ring 3px outside the track.
- **Value:** mono, centred below, editable in place (white field, ink outline when editing). Double-click resets to default; arrow keys step in useful units, Shift for fine.

### Bypass Key
- **Shape:** square, 1.5px ink outline, full leaf width less 12px each side, sits in the foot row.
- **Engaged:** "BYPASS" in ink. **Bypassed:** ink fill, "BYPASSED" in milk.
- **Hover / Pressed:** outline thickens to 2.25px. **Focus:** 1.5px ink ring 3px outside.

### App Icon
- **Composition:** the five stage tabs as a stepped rail (In, EQ, Character tallest, Limiter, Out, in their hues) resting on an ink rule, over the knob exactly as the window draws it: ink value arc on an ink-14% track, white cap with an ink outline, ink pointer. Milk ground, flat, no gradients or shadows.
- **Shape:** the platform's rounded app square (824px with 185px corners on a 1024 canvas): the one rounding outside the index tabs, because macOS asks for it.
- **Source:** `plugin/Resources/icon/icon.svg`, drawn by `plugin/tools/make_icon.py`; `icon-1024.png` is the CMake `ICON_BIG` that JUCE turns into the macOS and Windows icons of the Standalone app.

### Header Segments (Oversampling)
- **Style:** two abutting 39 x 24px ink-outlined segments, mono labels (1×, 2×), with the OVERSAMPLING caption 8px before them.
- **Selected / Pressed:** ink fill, milk label. **Hover:** ink at 10%. **Focus:** inner ring, milk on the selected segment.
- The same segment component draws the compare segments and the Limiter's mode segments; only the label face and width change.

### Compare Segments and Copy Key
- **Use:** two complete settings, A and B, in the header's first group. Switching leaves Oversampling, Match Loudness and Bypass as they are.
- **Segments:** two abutting 31 x 24px segments (A | B) in key type caps, the same component and states as the mode segments. No caption (since 2026-12-08): the copy key names them.
- **Copy key:** 8px after the segments, a 76 x 24px ink-outlined key in key type. It reads COPY TO B, or COPY TO A when B is selected, and COPIED for 1.2s after a click. **Hover:** ink at 10%. **Pressed:** ink fill, milk label. **Focus:** inner ring.

### Header Bypass Key
- **Use:** the whole plugin's bypass, the host's bypass parameter. It sits 8px before the match key, the two forming the header's second group: bypass to compare, Match Loudness to compare at equal loudness.
- **Off:** a 76 x 24px ink-outlined key reading BYPASS in key type, worded like the stage bypass keys. **Hover:** ink at 10%, as the other header keys (the stage keys thicken their outline instead).
- **Bypassed:** ink fill, "BYPASSED" in milk. **Pressed:** ink fill. **Focus:** inner ring, milk when filled.
- While the whole plugin is bypassed, every leaf, In and Out included, lies face down, flipping in the same two frames as a stage bypass: the window's one sign for "not heard", now across the chain, rather than a new grey state. The stage bypass keys stay crisp and keep their own BYPASS / BYPASSED, so each stage's own setting still shows. The gain-reduction meters rest, and the Out meters and readouts show the input, because they measure what leaves the plugin.

### Match Key
- **Use:** Match Loudness, a toggle in the header's second group, after BYPASS. It turns the output down to the input's loudness; it never turns it up.
- **Off:** a 124 x 24px ink-outlined key reading MATCH LOUDNESS in key type. **Hover:** ink at 10%.
- **On:** ink fill; "MATCHED" in key type and the correction applied now in mono 700 at 12px (true minus, e.g. "−6.7 dB"), 6px apart, centred together on one baseline. It mirrors the bypass keys' BYPASS / BYPASSED. **Focus:** inner ring, milk when filled.

### Loudness Readouts
- **Place:** on the In and Out leaves in the readout band, three rows 18px apart (y 254, 272, 290), each 16px, inset 12px from the leaf; 12px clear of the gain value above and of the meter caption below. (Two rows on Out in the mode-row band until 2026-12-08, when integrated loudness and the In readouts came.)
- **Row:** caption left (LUFS, INT, OUT−IN, dBTP; label small caps, stage-quiet ink, units keep their case, a true minus in OUT−IN), value right (readout, mono 700 13px, ink), on one shared baseline.
- **In:** LUFS, the input's short-term loudness; INT, its integrated loudness; OUT−IN, the output's short-term loudness minus the input's, signed, in LU. **Out:** LUFS; INT; dBTP, the highest true peak, vermilion above 0 dBTP. An em dash below −70 LUFS (−60 dBTP). INT and dBTP measure from the start of playback; clicking either board's readouts starts them again.

### Tooltip Slip
- **Use:** every control has one, and its text is also the control's accessible description. One or two plain sentences; numbers keep their units and ranges keep both ends on one line (no-break spaces).
- **Style:** milk ground, 1px ink rule, square, no shadow; tip type (grotesk 500, 14px, sentence case, ink); 10px side and 6px top and bottom padding. At most 240px wide with balanced lines (the narrowest width that needs no more lines), sized to its widest line.
- **Placement:** above the pointer, so it never covers the value under a knob; below only where there is no room above (the header). The readouts' slips sit under their zone and beside their board, 6px clear of it: left of the Out board, right of the In board, covering neither the numbers nor the meters. It appears after 700ms and is a child of the scaled content, so it scales with the window.

### Size Box
- **Style:** one 76 x 24px ink-outlined box: the current size in mono ("100 %") and a drawn chevron (1.5px ink, never a font glyph). It opens a menu of 75, 100, 150 and 200 %: milk ground, 1px ink border, mono items, ink highlight with milk text, a tick on the current size. The corner still resizes freely; the box is the keyboard's way to resize, the way to an exact (pixel-crisp) size, and the way back. Replaced four always-visible size segments on 2026-12-08: a set-once setting shouldn't outweigh Oversampling.
- **Hover:** ink at 10%. **Pressed:** ink fill, milk label. **Focus:** inner ring.

### Mode Segments
- **Use:** the Limiter's mode, FITTED or CLEAN, on its leaf in the mode row.
- **Style:** two abutting 72 x 24px ink-outlined segments sharing their middle edge, together exactly as wide as the bypass key below. Key type in caps, because the modes are names, not numbers (the oversampling segments are mono).
- **Selected / Pressed / Hover / Focus:** as the header segments. Face down, they dim with the leaf and stay live, like the knobs.
- **Below them:** the leaf splits into the segments' two columns: the gain-reduction meter stands under FITTED, the Ceiling key under CLEAN.

### Ceiling Key
- **Use:** the true-peak ceiling after the Fitted mode (on by default, since 0.3.0).
- **Place:** under the CLEAN segment, as wide (72 x 24px), its top on the meter's top (y 330), beside the Limiter's gain-reduction meter, whose ceiling reduction it adds to. No new row: it sits in the meter zone's empty column.
- **Style:** a toggle key like the bypass keys: CEILING in key caps, ink outline; on, ink-filled with milk type. In Clean mode, which has a ceiling of its own, it can't be pressed and draws at 30% ink. Face down, it dims with the leaf and stays live, like the mode segments.

### Foot Keys (Undo, Redo)
- **Place:** the bottom strip's left end, on the corner's baseline (592), from the 24px gutter, 14px apart like the corner's items: the window's commands at the left, its provenance (version, licence, source) at the right.
- **Style:** UNDO and REDO in label caps (11px), ink; no underline at rest, so they don't read as links; a 1px underline on hover (1.5px pressed). With nothing to undo or redo, ink at 30%. **Focus:** 1.5px ink ring 3px outside. Tooltips name the step ("Undoes the last change: EQ Low Gain (Cmd+Z).").

### Preset Key
- **Place:** in the bottom strip after REDO, 14px on, on the same baseline: with undo and redo, the window's commands for its settings.
- **Style:** a foot key whose text names the preset the settings equal, "PRESET: LOUD MASTER", or reads "PRESETS" when they equal none; its width follows the text. A drawn chevron (7px, 1.5px ink) 6px after the text says it opens a menu; the hover underline runs under the text only. **Menu:** the size menu's slip (milk, 1px ink rule, mono 12px), the eight presets in order, the one the settings equal ticked. **Focus:** 1.5px ink ring 3px outside.

### Source Link
- **Style:** "SOURCE CODE" in label caps (11px), ink, underlined 1px (1.5px on hover or press). In the bottom-right corner after the licence notice; opens the repository in the browser. **Focus:** 1.5px ink ring 3px outside.
- The Measured tab and panel that used to hold the licence, the source and the null depths were removed on 2026-12-08; the null depths are in the README.

### Meters
- **Level (In, Out):** two 14px bars, ink fill on an ink-10% trough, scale −60 to 0 dBFS with leaf-tint notches across the bars, peak readout below. The bar falls about 39 dB/s; the number holds a new peak 1.5s. The over state latches until the Out meter is clicked.
- **Gain reduction (Character x3, Limiter x1):** 30px bars on a 62px pitch, drawn down from the top, 0 to 12 dB, readouts in mono. The Limiter's bar stands centred under the FITTED segment, leaving the column under CLEAN to the Ceiling key.

**The Two Frames Rule.** No easing anywhere. Tab rise, leaf flip (face up, edge-on, face down) and the panel's open/close each move in two discrete steps 45ms apart (90ms total). Mid-flip the leaf is a narrow edge carrying nothing.

## Do's and Don'ts

### Do:
- **Do** give each stage one board hue, used for its board and tab only.
- **Do** print every control and value in ink on the acetate; use milk only as ink's reverse.
- **Do** use mono for any number the plugin sets or measures, with a true minus sign.
- **Do** show bypass by turning the leaf face down, keeping its settings readable and live.
- **Do** move state in two discrete frames 45ms apart.
- **Do** give every control a tooltip that is also its accessible description, placed so it covers neither the control's value nor a meter.
- **Do** embed or self-host the three families; never fall back silently to system faces.

### Don't:
- **Don't** build a grey graphite panel with a single orange accent.
- **Don't** let the window or page resemble the commercial processor the sound is fitted to, or name it.
- **Don't** use vermilion for anything but overs and errors.
- **Don't** put serif type in the plugin window, or colour quiet text violet.
- **Don't** round corners outside the index tabs, or add soft shadows, glows or gradients.
- **Don't** put small caps eyebrows or kickers above headings; captions name a control or a meter directly.
