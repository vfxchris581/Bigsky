# Status

Version 0.9.1. "Tested" means covered by an automated test that passes.

| Area | State |
|---|---|
| 12 engines with separate structures | Implemented, tested |
| Decay accuracy, stability, freeze, infinite, clicks, block sizes, sample rates, denormals, audio-thread allocation | Tested |
| Spillover, persist, mix modes, peak protection, stereo modes | Implemented, tested |
| Guitar voicing, cabinet filter, ducking | Implemented; voicing and cabinet tested |
| 315 factory presets | Implemented; level, uniqueness and audible difference tested. **Not yet voiced by ear** |
| Preset manager: search, folders, favorites, import, export, backup, A/B, undo | Implemented, tested |
| MIDI learn, CC, curves, program change, bank, tap tempo | Implemented, tested in software; not with a physical pedal |
| VST3 | Passes pluginval level 10 on Linux; CI runs level 8 on macOS and Windows |
| Standalone app | Builds and starts; live audio input not tested on hardware |
| Interface | Implemented; drawing tested for all engines |
| macOS and Windows builds, DMG, installer | Intel, Apple Silicon, universal and Windows x64 all pass every test, pluginval and an install check on GitHub Actions |

## Not done
- **Listening tests** by guitarists. All tuning so far is by measurement, on synthesized guitar signals.
- **DAW tests** in Reaper, Cubase, Studio One, Ableton Live, LUNA.
- **Real older hardware**, such as a 2015 Intel MacBook. CI uses a newer Intel Mac.
- **Comparison with reference recordings.** `Tools/compare.py` is ready; it needs recordings you are entitled to use.
- **Real DI recordings** in the test suite (see `Tests/Audio/README.md`).
- **Code signing and notarization**, which need paid developer accounts.

## Development log
**2026-12-24, 0.9.1.** Renamed from Firmament to Gravewake, with new plugin, bundle and installer IDs, preset folder and file extension (`.gwpreset`). Hosts treat it as a new plugin.

**2026-12-24, 0.9.0.** DSP library, engines, plugin, app, interface, presets, tests, CI and installers written. Found and fixed by the tests: a faulty frequency-shifter state update (+18 dB), a cancellation notch in Plate at 5 kHz, Plate missing its infinite-mode limiter, howling in Nonlinear feedback, audible steps on filter jumps, dry gain settling one rounding step from unity, and preset subfolders not being found on Windows.
