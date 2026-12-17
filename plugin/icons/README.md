# Pathogen icon

Variant A4, "Mutate": a synth knob that is also a virus, in the orange of the Mutate button.
These are finished assets from the icon handoff. Use them as they are; do not redraw or regenerate.

| File | Used by |
|---|---|
| `Pathogen.icns` | macOS: AU, VST3 and Standalone bundles (`plugin/CMakeLists.txt` puts it in place of the icon JUCE generates) |
| `Pathogen.ico` | Windows: Standalone .exe, the VST3 folder icon, the installer (`scripts/installer-windows.iss`) |
| `icon-1024.png` | Only switches on JUCE's icon handling (`ICON_BIG`); its output is replaced by the files above |
| `svg/` | Vector masters per platform: `full` (over 40 px), `small` (17 to 40 px), `tiny` (16 px or less) |
| `preview.png` | How the set should look |

The plugin's web UI uses the `windows-small` drawing as its header logo, inlined in
`plugin/ui/app.js` with only its size attributes removed.

macOS: an ink virion with an orange arc on an orange tile. Windows: an orange virion with an ink
arc and no tile. Colors: ink `#1b1c17`, cream `#efe7d0`, knob cap `#e5dcbc`, track `#cfc49c`,
orange `#e8582a`, macOS tile gradient `#f26a35` to `#c9431b`.
