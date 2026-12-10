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

<!-- impeccable:design-map -->
Name: Good Knob
Colors: primary: ink #16171a; secondary: oxide-orange #e2702a; tertiary: vermilion #c22d17; neutral: milk #eeebe3; secondary: chrome-yellow #f0c232; secondary: grass #4c9844; secondary: teal #17979a (+10 more in the sidecar)
Fonts: Barlow Semi Condensed (wordmark, tab, label, label-sm, key, row-name, tip); Overpass Mono (value-hero, value, readout, mono-small, scale); Literata (headline, title, body, body-small)
Spacing: focus-offset 3px, board-gap 6px, caption-gap 8px, leaf-inset 10px, foot-inset 12px, panel-inset 14px, gutter 24px, header-gap 48px
Radius: none 0px, tab 5px
North Star: "The Manual's Tab Rail"
Rules:
- The One Board, One Hue Rule. A stage hue fills that stage's board and tab and nothing else.
- The Vermilion Means Over Rule. Vermilion marks an over (or, on future surfaces, an error): the Out meter caps, the OVER flag, and the dBTP value above 0 dBTP.
- The Never Tinted Prose Rule. On a violet surface, quiet text is Ink Quiet, never violet: tinted text there reads as a link.
- The Three Voices Rule. Grotesk names, mono reports, serif explains. The window has no serif, so its only sentences, the tooltips, are the grotesk at 500 in sentence case.
- The True Minus Rule. Negative numbers use the minus sign (U+2212), never a hyphen; signed gains carry an explicit "+"; a level below the meter floor is an em dash.
- The Shared Rows Rule. Controls, meters, readouts and bypass keys sit on the same horizontal rows across all boards. The readout band (y 254 to 308), around the Limiter's mode row, holds the Limiter's mode segments and the In and Out loudness readouts.
- The One Short Shadow Rule. Only an acetate leaf casts a shadow, and only its own 2px edge.
- The Square Except Tabs Rule. Corner radius is 0 everywhere except index tabs (5px).
- The Two Frames Rule. No easing anywhere.
Elevation:
- Leaf edge (2px x, 2px y, 0 blur, board hue at 71% brightness): only under an acetate leaf on its own board.
Don't:
- Don't build a grey graphite panel with a single orange accent.
- Don't let the window or page resemble the commercial processor the sound is fitted to, or name it.
- Don't use vermilion for anything but overs and errors.
- Don't put serif type in the plugin window, or colour quiet text violet.
- Don't round corners outside the index tabs, or add soft shadows, glows or gradients.
- Don't put small caps eyebrows or kickers above headings; captions name a control or a meter directly.
Do:
- Do give each stage one board hue, used for its board and tab only.
- (+6 more)
Full: .impeccable/design-full.md (read a section when you need its detail)
