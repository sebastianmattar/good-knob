# Making a release

A release is a version tag. CI builds it on macOS, Windows and Linux, runs the same checks as on
every push (pluginval, clap-validator, the regression test, auval), and publishes the zips on
the Releases page with that version's section of CHANGELOG.md as the notes.

1. **Version.** Set it in `plugin/CMakeLists.txt` (`project(GoodKnob VERSION x.y.z …)`). The
   window, the bundles and the zip names take it from there.
2. **Changelog.** In `CHANGELOG.md`, rename `## Unreleased` to `## x.y.z (YYYY-MM-DD)`. CI
   refuses a tag whose version has no section.
3. **Screenshot.** Commit steps 1 and 2 first, so the window in the screenshot shows the new
   version and a clean commit. Then render the window with the snapshot tool and copy its resting
   capture over the one the README and the website use:

   ```
   cmake -S plugin -B plugin/build -DGOODKNOB_TOOLS=ON
   cmake --build plugin/build --target gksnap
   plugin/build/gksnap_artefacts/Release/gksnap /tmp/good-knob-snap
   cp /tmp/good-knob-snap/window-2x.png docs/window.png
   ```

   The tool also writes every other state of the window (hover, focus, bypass, over, Match
   Loudness, tooltips, the smallest and largest sizes) to the same folder; look through them
   for anything that changed by accident.
4. **Website.** In `docs/index.html`, update the version (the DATASHEET line and the DOWNLOAD
   button), and the formats and install steps if they changed (the first release with the
   installers needs the install steps rewritten for them, as in the README). Update the version in the
   README's Status section too.
5. **Tag.** Commit, then tag and push:

   ```
   git tag vx.y.z
   git push origin main vx.y.z
   ```

   When the release job has finished, check the release page: one zip per system, the macOS
   .pkg and the Windows Setup.exe, and notes
   that match the changelog.
