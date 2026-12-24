# Gravewake

A guitar-first reverb with twelve independently designed engines, as a VST3 plugin and a standalone application for macOS and Windows.

![Play page](Documentation/play.png)

- **Twelve engines, twelve structures:** Room, Hall, Plate, Spring, Swell, Bloom, Cloud, Chorale, Shimmer, Magneto, Nonlinear, Reflections
- **Freeze** (hold the tail, play over it) and **Infinite sustain** (keep adding notes to it)
- **Spillover** between presets and **persist** on bypass
- 315 factory presets, unlimited user presets, folders, favorites, search, A/B, undo, backup
- MIDI learn, program change, and expression pedals that move several controls with their own ranges and curves
- Zero added latency, 44.1 to 192 kHz, no allocation or locks on the audio thread

All DSP here is original code written from published reverberation theory. Nothing is taken or reverse-engineered from any commercial product, and the project is not affiliated with any pedal maker.

| | |
|---|---|
| [User guide](Documentation/USER_GUIDE.md) | Controls, engines, MIDI |
| [Status](Documentation/STATUS.md) | What is implemented, tested, and not done |
| [Architecture](Documentation/ARCHITECTURE.md) | How each engine works |
| [Measurements](Documentation/MEASUREMENTS.md) | Generated test results |
| [Building](Documentation/BUILDING.md) | Compile, test, package, sign, release |
| [System requirements](Documentation/SYSTEM_REQUIREMENTS.md) | macOS, Windows, CPU, memory |
| [Licensing](Documentation/LICENSING.md) | Read before distributing |
