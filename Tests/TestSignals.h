// Deterministic test signals. The guitar material is synthesised (plucked-string model, then a simple amp model),
// so nothing here depends on third-party recordings. Drop your own DI files into Tests/Audio for extra coverage.
#pragma once
#include <vector>
#include "../Source/AudioEngine/ReverbEngine.h"
namespace test {
using namespace firm; using Buf = std::vector<float>;
inline Buf silence (double fs, double s) { return Buf ((size_t) (fs * s), 0.0f); }
inline Buf impulse (double fs, double s, float a = 0.5f) { auto b = silence (fs, s); b[64] = a; return b; }
inline Buf sine (double fs, double s, double hz, float a = 0.25f) { auto b = silence (fs, s); for (size_t i = 0; i < b.size(); ++i) b[i] = a * (float) std::sin (2 * kPi * hz * i / fs); return b; }
inline Buf noise (double fs, double s, float a = 0.1f, uint32_t seed = 3) { auto b = silence (fs, s); Rng r (seed); for (auto& v : b) v = a * r.bi(); return b; }
inline void pluck (Buf& b, double fs, double at, double hz, float amp, double t60 = 5, uint32_t seed = 5)
{   // Karplus-Strong with fractional tuning
    const double period = fs / hz - 0.5; const int N = (int) period; const float fr = (float) (period - N); Buf d ((size_t) N + 2, 0.0f); Rng r (seed); float lp = 0;
    for (int i = 0; i < N; ++i) { lp += 0.55f * (r.bi() - lp); d[(size_t) i] = lp; } const float g = (float) std::pow (0.001, 1 / (hz * t60)); size_t w = 0; float z = 0, y1 = 0;
    for (size_t i = (size_t) (at * fs); i < b.size(); ++i) { const float x = d[w], a = 0.5f * (x + z); z = x; const float y = a * (1 - fr) + y1 * fr; y1 = a; d[w] = y * g; w = (w + 1) % (size_t) N; b[i] += amp * x; }
}
inline Buf guitarDI (double fs, double s) { auto b = silence (fs, s); const double n[] = { 82.41, 110, 146.83, 196, 246.94, 329.63, 440, 659.26 }; int i = 0; for (double t = 0.05; t < s - 0.3; t += 0.42, ++i) pluck (b, fs, t, n[(i * 3) % 8], 0.45f, 2.2, (uint32_t) i + 1); return b; }
inline Buf chords (double fs, double s) { auto b = silence (fs, s); const double c[2][5] = { { 82.41,123.47,164.81,207.65,246.94 }, { 110,164.81,220,277.18,329.63 } }; int i = 0; for (double t = 0.05; t < s - 0.5; t += 1.4, ++i) for (int k = 0; k < 5; ++k) pluck (b, fs, t + k * 0.012, c[i & 1][k], 0.22f, 3.5, (uint32_t) (i * 7 + k)); return b; }
inline Buf amp (Buf b, double fs, float gain)
{   // tight high-pass, two clipping stages, speaker roll-off
    Biquad hp, md, lp1, lp2, rs; hp.highpass (110, 0.7, fs); md.peak (750, 0.8, 6, fs); lp1.lowpass (4800, 0.7, fs); lp2.lowpass (5200, 1.1, fs); rs.peak (105, 1.5, 4, fs); Saturator a, c;
    for (auto& v : b) { float x = md.tick (hp.tick (v)); x = a.tick (x * gain); x = c.tick (x * 4); v = 0.32f * lp2.tick (lp1.tick (rs.tick (x))); } return b;
}
inline Buf highGain (double fs, double s)
{   // palm-muted drop-A chugs with ringing power chords
    auto b = silence (fs, s); int i = 0; for (double t = 0.05; t < s - 0.2; t += 0.15, ++i) { const bool ring = i % 8 == 7; const double r = 55.0; for (double m : { 1.0, 1.4983, 2.0 }) pluck (b, fs, t, r * m, 0.4f, ring ? 1.6 : 0.16, (uint32_t) i + 9); } return amp (b, fs, 60);
}
inline Buf transients (double fs, double s) { auto b = silence (fs, s); Rng r (4); for (double t = 0.05; t < s - 0.1; t += 0.11) { const size_t p = (size_t) (t * fs); for (int k = 0; k < (int) (0.004 * fs) && p + k < b.size(); ++k) b[p + k] += 0.9f * r.bi() * std::exp (-k / (float) (0.0008 * fs)); } return b; }
struct Stereo { Buf l, r; };
struct Rig {
    ReverbEngine e; std::vector<float> t = std::vector<float> (kNumParams); uint32_t gen = 0; double fs;
    explicit Rig (double f, int engine = Hall) : fs (f) { defaults (engine); e.prepare (f); }
    void defaults (int engine) { for (int i = 0; i < kNumParams; ++i) t[(size_t) i] = paramDef (i).def; t[P::Engine] = (float) engine; t[P::Mix] = 100; }
    Stereo run (const Buf& l, const Buf& r, int block = 256) { Stereo o { Buf (l.size()), Buf (l.size()) }; for (size_t p = 0; p < l.size(); p += (size_t) block) { const int n = (int) std::min ((size_t) block, l.size() - p); e.process (&l[p], &r[p], &o.l[p], &o.r[p], n, t.data(), gen, 120); } return o; }
    Stereo run (const Buf& m, int block = 256) { return run (m, m, block); }
};
inline double rms (const Buf& b, size_t a = 0, size_t z = 0) { if (! z) z = b.size(); double s = 0; for (size_t i = a; i < z; ++i) s += (double) b[i] * b[i]; return std::sqrt (s / (double) std::max<size_t> (1, z - a)); }
inline double db (double x) { return 20 * std::log10 (std::max (x, 1e-15)); }
inline double peak (const Buf& b) { double p = 0; for (float v : b) p = std::max (p, (double) std::abs (v)); return p; }
inline double corr (const Stereo& s, size_t a, size_t z) { double x = 0, l = 1e-20, r = 1e-20; for (size_t i = a; i < z; ++i) { x += (double) s.l[i] * s.r[i]; l += (double) s.l[i] * s.l[i]; r += (double) s.r[i] * s.r[i]; } return x / std::sqrt (l * r); }
}
