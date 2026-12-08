#!/usr/bin/env bash
# Builds the macOS installer: one package per format (VST3, AU, CLAP, the Standalone app),
# combined into one .pkg in which each format is a choice. It installs for all users
# (/Library/Audio/Plug-Ins, /Applications) or, if the user picks that, just for them (the same
# folders under ~). The bundles must already be signed (the build signs them ad hoc). The .pkg
# itself is unsigned and not notarized, so macOS asks once before opening it (README, Installing).
#
# Usage: make-pkg.sh <version> <dir with VST3/ AU/ CLAP/ Standalone/> <out.pkg>
set -euo pipefail

version=$1
built=$(cd "$2" && pwd)
out=$3
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
id=com.sebastianmattar.goodknob
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# name|bundle|install location|title|description
formats=(
  "vst3|VST3/Good Knob.vst3|/Library/Audio/Plug-Ins/VST3|VST3|The VST3 plug-in, for most DAWs."
  "au|AU/Good Knob.component|/Library/Audio/Plug-Ins/Components|Audio Unit|The Audio Unit, for Logic Pro, GarageBand and other AU hosts."
  "clap|CLAP/Good Knob.clap|/Library/Audio/Plug-Ins/CLAP|CLAP|The CLAP plug-in, for Bitwig Studio, REAPER and other CLAP hosts."
  "app|Standalone/Good Knob.app|/Applications|Standalone app|Good Knob on its own, with your audio interface's input and output."
)

choices="" outline="" refs=""
for f in "${formats[@]}"; do
  IFS='|' read -r name bundle location title description <<< "$f"
  mkdir -p "$work/root-$name"
  ditto "$built/$bundle" "$work/root-$name/$(basename "$bundle")"
  codesign --verify --deep --strict "$work/root-$name/$(basename "$bundle")"

  # installed where it says, never "relocated" to another copy of the bundle on the disk
  pkgbuild --analyze --root "$work/root-$name" "$work/$name.plist" > /dev/null
  plutil -replace 0.BundleIsRelocatable -bool NO "$work/$name.plist"
  scripts=()
  if [[ $name == au ]]; then
    # macOS caches the list of Audio Units: make it look again
    mkdir -p "$work/scripts-au"
    printf '#!/bin/sh\nkillall -9 AudioComponentRegistrar 2>/dev/null\nexit 0\n' > "$work/scripts-au/postinstall"
    chmod +x "$work/scripts-au/postinstall"
    scripts=(--scripts "$work/scripts-au")
  fi
  pkgbuild --quiet --root "$work/root-$name" --component-plist "$work/$name.plist" ${scripts[@]+"${scripts[@]}"} \
           --identifier "$id.pkg.$name" --version "$version" --install-location "$location" "$work/$name.pkg"

  outline+="        <line choice=\"$name\"/>"$'\n'
  choices+="    <choice id=\"$name\" title=\"$title\" description=\"$description\"><pkg-ref id=\"$id.pkg.$name\"/></choice>"$'\n'
  refs+="    <pkg-ref id=\"$id.pkg.$name\" version=\"$version\" onConclusion=\"none\">$name.pkg</pkg-ref>"$'\n'
done

mkdir -p "$work/resources"
cp "$root/LICENSE" "$work/resources/LICENSE.txt"
cat > "$work/resources/welcome.txt" << EOF
Good Knob $version, a free mix-bus processor.

This installs Good Knob as a VST3, an Audio Unit, a CLAP plug-in and a Standalone app. Click Customize to leave out the formats you don't need.

Good Knob is free software under the GNU Affero General Public License v3. The source code is at https://github.com/sebastianmattar/good-knob
EOF
cat > "$work/resources/conclusion.txt" << 'EOF'
Restart your DAW, or rescan its plug-ins, and Good Knob is in its effects list.
EOF

cat > "$work/distribution.xml" << EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Good Knob $version</title>
    <welcome file="welcome.txt" mime-type="text/plain"/>
    <license file="LICENSE.txt" mime-type="text/plain"/>
    <conclusion file="conclusion.txt" mime-type="text/plain"/>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_anywhere="false" enable_currentUserHome="true" enable_localSystem="true"/>
    <allowed-os-versions><os-version min="11.0"/></allowed-os-versions>
    <choices-outline>
$outline    </choices-outline>
$choices$refs</installer-gui-script>
EOF

mkdir -p "$(dirname "$out")"
productbuild --quiet --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$out"
echo "wrote $out"
