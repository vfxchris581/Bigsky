# Building

Needs CMake 3.22+ and Xcode 12.4+ (macOS), Visual Studio 2019+ (Windows) or GCC/Clang (Linux, for development). JUCE 8.0.15 is downloaded automatically.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    ctest --test-dir build -C Release --output-on-failure -j 4

DSP and its tests only, without JUCE: add `-DFIRMAMENT_BUILD_PLUGIN=OFF`. On Linux the plugin test needs a display (`xvfb-run`).

Universal macOS binary: `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`. Output is in `build/Firmament_artefacts/Release`.

## Useful commands
- `dsp_tests --report Documentation/MEASUREMENTS.md` regenerates the measurements
- `dsp_tests --long` runs ten minutes of audio per engine and two-minute freezes
- `dsp_tests --render folder` writes impulse responses and guitar examples as WAV
- `python3 Tools/compare.py reference.wav candidate.wav plot.png` compares two recordings
- `python3 Tools/build_presets.py` rebuilds the factory bank from `Tools/factory_presets.txt`

## Continuous integration and releases
Every push builds macOS Intel, Apple Silicon, universal and Windows x64, runs all tests and pluginval, builds the installers, and test-installs them. Pushing a tag such as `v0.9.0` also creates a draft GitHub release with the installers attached.

## Signing
Builds are ad-hoc signed on macOS and unsigned on Windows, so both systems show a warning. To remove it you need an Apple Developer ID (set `SIGN_APP` and `SIGN_PKG` for `Installer/mac/package.sh`, then notarize) and a Windows code-signing certificate.

## Product name
Name, company and codes are in `CMakeLists.txt`. Do not change the plugin or manufacturer code after release: saved sessions refer to them.
