# Architecture

`Source/Parameters/ParameterTable.h` is the single source of truth. Host parameters, GUI, presets, tests and the engine all derive from it.

    Plugin / Standalone (JUCE)  ->  ReverbEngine  ->  two Slots  ->  one of 12 Algorithms
           GUI, Presets, MIDI        dry path, cab,      input filters, guitar voicing,
                                     limiter, bypass     pre-delay, hold tank, tone, width, ducking

- The DSP library (`DSP`, `Algorithms`, `AudioEngine`, `Parameters`) is plain C++17 without JUCE and is testable alone.
- **Control rate:** 32 samples, on a fixed grid, so the host's block size cannot change the sound. Everything audible ramps per sample.
- **Spillover:** loading a preset or changing engine starts the spare slot; the old slot stops listening and rings out with its own settings. Finished engines are wiped in small slices.
- **Presets are atomic:** the audio thread keeps using the last complete parameter set until a load has finished.
- **Stability:** feedback matrices are orthogonal and loop filters can never exceed unity gain. An energy limiter guards infinite accumulation.
- **Freeze is lossless:** modulation fades out and delays land on whole samples, so the loop is a pure permutation and rotation.

| Engine | Structure |
|---|---|
| Room | Image-source early field (one source per input channel) feeding a 16-line network scaled by the room's mean free path |
| Hall | Sparse lateral pattern, six-stage diffusion, 16-line network with a modulated allpass inside every line |
| Plate | Ring of four allpass-delay segments with 24 taps; variable dispersion cascade; 14 plate modes |
| Spring | Four parallel dispersive waveguides, 84 stretched allpass sections each, plus a fast bright path; driven resonant transducer |
| Swell | Pick detector and drawn envelope into two 8-line networks panned against each other |
| Bloom | Eight long modulated allpass stages per side recirculating through a rotation, into an 8-line network |
| Cloud | Up to 40 overlapping grains, single-sideband frequency shifter, long diffusion, 16-line network |
| Chorale | Up to eight vibrato voices, optional second register, morphing five-formant bank, 16-line network |
| Shimmer | Four correlation-aligned pitch voices; regeneration is an in-loop rotation, so it adds no gain |
| Magneto | One tape loop with up to four heads on a shared transport; record-side saturation with antialiasing |
| Nonlinear | Velvet-noise convolution with drawn envelopes and four swept tone segments |
| Reflections | Up to 256 image-source paths with interaural delay, head shadow and three tone classes |

Spring, Magneto, Nonlinear and Reflections cannot hold a sound themselves. They use a shared lossless capture tank for Freeze and Infinite sustain.
