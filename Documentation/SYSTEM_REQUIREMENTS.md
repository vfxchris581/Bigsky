# System requirements

| | Minimum target |
|---|---|
| macOS | 10.13 High Sierra on Intel, 11 on Apple Silicon. Every 2015 or newer Mac can run 10.13 or later. |
| Windows | Windows 10 version 1607 or Windows 11, x64 |
| CPU | Any 64-bit Intel or AMD processor (SSE2 only, no AVX needed) or Apple Silicon |
| Memory | About 35 MB of audio memory per instance at 48 kHz, about 130 MB at 192 kHz, plus the host |
| Host | Any VST3 host with mono or stereo tracks |

CPU use per engine is in [MEASUREMENTS.md](MEASUREMENTS.md). Higher sample rates cost proportionally more; on a 2015 dual-core laptop prefer 44.1 or 48 kHz.

These are build targets. Automated tests run on the macOS and Windows versions provided by GitHub; see [STATUS.md](STATUS.md) for hardware that still needs a hands-on test.
