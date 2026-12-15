# Pathogen UI

One web UI for both targets: the plugin (JUCE `WebBrowserComponent`) and the Move
(Schwung Remote UI, `web_ui.html`). Open `index.html` in a browser to work on it
standalone: it runs against a mock bridge. No build step, no network.

| URL | Layout |
|---|---|
| `index.html` | 1200 × 720 panel, scaled to fit the window (the plugin) |
| `index.html?layout=stacked` | narrow scrolling column (Move remote UI, phones); automatic under 760 px or on Schwung |
| `index.html?selftest=1` | runs `selftest.js` against the bridge and logs the results |

## Files
- `parameters.json` / `parameters.js`: **generated**, do not edit. Run `scripts/gen-ui-data.sh`
  after changing parameters, options or presets. It contains every parameter (ranges, options,
  full option names, display formulas, whether Infect blends it), the Move pages, what each
  mod-matrix destination moves, and the values of every strain (factory preset).
- `bridge.js`: the only code that talks to a host. Three adapters: mock (browser), JUCE
  (relays and native functions in `plugin/PluginEditor.cpp`) and Schwung (`schwungRemote`).
- `fmt.js`: integer → Hz / ms / % / semitones per parameter.
- `viz.js`: oscillator, envelope, filter and routing graphics, computed from parameter values.
- `app.js`: builds the controls. The layout is the `LAYOUT` array; a parameter missing from it
  is added to a "More" panel rather than dropped.
- `tokens.css` (the "Specimen Sheet" design tokens), `style.css`, `fonts/` (Anton, Fira Sans,
  Anonymous Pro; all OFL).

## Where it ships
- **Plugin:** every file here is compiled in (`juce_add_binary_data` in `plugin/CMakeLists.txt`)
  and served by file name, so names must stay unique. JUCE's frontend helper is served as
  `juce/index.js`. Script errors are logged through the plugin; run the standalone app with
  `PATHOGEN_UI_SELFTEST=1` to exercise the bridge inside JUCE.
- **Move:** `scripts/build-move.sh` copies the files to `dist/pathogen/ui/` and writes
  `web_ui.html` from `index.html` (paths into `ui/`, Schwung's bridge script added).
