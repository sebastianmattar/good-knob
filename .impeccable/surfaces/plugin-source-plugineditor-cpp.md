---
version: 1
slug: "plugin-source-plugineditor-cpp"
primary_target: "plugin/Source/PluginEditor.cpp"
related_targets: ["plugin/Source/ui/Style.h", "plugin/Source/ui/Layout.h", "plugin/Source/ui/Look.cpp", "plugin/Source/ui/Controls.cpp"]
---

# Plugin window (Operate)

Scope: custom JUCE editor for Good Knob replacing GenericAudioProcessorEditor. Mode: Operate. Set-then-close use; controls lead, meters confirm. 960x600 base, 8:5, scalable 75-200%.

## Direction contract
THESIS: The window is a boxed-software manual's tab rail: each stage is its own full-strength section board with its controls on a milk-acetate leaf. Refuses the grey graphite panel with one orange accent.
OWN-WORLD: Milk ground #eeebe3; boards oxide orange (In), chrome yellow (EQ), grass (Character), teal (Limiter), ultramarine (Out); vermilion only for errors/overs. Acetate leaf = translucent near-white with punched holes and one short hard shadow. Ink black controls. Condensed grotesk headings/values, mono for machine values, no serif in the window. No easing: 90ms two-frame steps.
STORY: User sees the whole chain In>EQ>Character>Limiter>Out at once, sets EQ, Character amount and limiter drive, picks the limiter mode (and Fitted's true-peak ceiling), starts from a preset, compares settings A and B, and the whole plugin against its bypass, with Match Loudness on, reads band/limiter gain reduction, levels, short-term and integrated loudness in and out and true peak, undoes a change if needed, closes. Every control explains itself in a tooltip. The bottom-right corner carries the version, AGPL-3.0 and a source link; the per-stage null depths live in the README (the Measured panel was removed 2026-12-08); the reference is never named.
FIRST VIEWPORT: Header (name Good Knob; at the right, on one 48 px group rhythm: A | B with its copy key, Bypass with Match Loudness, oversampling and size); version, AGPL-3.0 and source link in the bottom-right corner, UNDO, REDO and the PRESET menu at the bottom left. Stepped tab rail of five stage tabs (heights vary; active extends). Below, five boards 118/196/flex/196/118 wide; Character widest with largest knob, 100% value and three GR bars; In and Out carry three loudness readout rows (In: LUFS, INT, OUT−IN; Out: LUFS, INT, dBTP) in a band around the Limiter's mode row. The Limiter's GR bar stands under FITTED, its CEILING key under CLEAN. Bypass = leaf face-down.
FORM: Tab Board (rw-manual-acetate-tab-board), challenger win. seed:908cad218f209d74
FINISH: unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance
