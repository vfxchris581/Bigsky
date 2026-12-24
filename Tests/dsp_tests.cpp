// Automated DSP test suite. Usage: dsp_tests [--only name] [--long] [--calibrate] [--report file.md] [--render dir] [--audio dir]
#include "TestSignals.h"
#include <chrono>
#include <cstdarg>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <new>
#include <string>

static thread_local bool gGuard = false; static std::atomic<int> gAllocs { 0 };
void* operator new (size_t n) { if (gGuard) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[] (size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { if (gGuard) ++gAllocs; std::free (p); }
void operator delete[] (void* p) noexcept { operator delete (p); }
void operator delete (void* p, size_t) noexcept { operator delete (p); }
void operator delete[] (void* p, size_t) noexcept { operator delete (p); }

using namespace test;
static int gFail = 0, gPass = 0; static std::string gReport; static bool gLong = false; static std::string gAudio;
static void check (bool ok, const char* fmt, ...) { char b[400]; va_list a; va_start (a, fmt); std::vsnprintf (b, sizeof b, fmt, a); va_end (a); std::printf ("  %s %s\n", ok ? "ok  " : "FAIL", b); std::fflush (stdout); ok ? ++gPass : ++gFail; }
static void row (const char* fmt, ...) { char b[400]; va_list a; va_start (a, fmt); std::vsnprintf (b, sizeof b, fmt, a); va_end (a); gReport += b; gReport += "\n"; }
static const char* nm (int e) { return engineInfo (e).name; }
static float macroFor01 (int e, float v) { return macroNorm (engineInfo (e).decay, v); }
static bool fdn (int e) { return (kFdn >> e) & 1; }

static Buf band (Buf b, double fs, double lo, double hi) { for (int i = 0; i < 2; ++i) { Biquad h, l; h.highpass (lo, 0.7071, fs); l.lowpass (hi, 0.7071, fs); for (auto& v : b) v = l.tick (h.tick (v)); } return b; }
static double t60 (const Buf& b, double fs, double from = -5, double to = -35)
{ std::vector<double> c (b.size()); double a = 0; for (size_t i = b.size(); i-- > 0;) { a += (double) b[i] * b[i]; c[i] = a; } size_t x = 0, y = 0; for (size_t i = 0; i < c.size(); ++i) { const double d = 10 * std::log10 (c[i] / a + 1e-30); if (d > from) x = i; if (d > to) y = i; } return (double) (y - x) / fs * 60 / (from - to); }
static void fft (std::vector<std::complex<double>>& a) { const size_t n = a.size(); for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[i], a[j]); } for (size_t l = 2; l <= n; l <<= 1) { const auto w = std::polar (1.0, -2 * kPi / (double) l); for (size_t i = 0; i < n; i += l) { std::complex<double> u = 1; for (size_t k = 0; k < l / 2; ++k) { auto x = a[i + k], y = a[i + k + l / 2] * u; a[i + k] = x + y; a[i + k + l / 2] = x - y; u *= w; } } } }
static std::vector<double> spectrum (const Buf& b, size_t at, size_t n) { std::vector<std::complex<double>> a (n); for (size_t i = 0; i < n; ++i) a[i] = b[at + i] * (0.5 - 0.5 * std::cos (2 * kPi * i / n)); fft (a); std::vector<double> m (n / 2); for (size_t i = 0; i < n / 2; ++i) m[i] = std::norm (a[i]); return m; }
// Loudest 5 ms of energy above 7 kHz relative to overall level: a sensitive click and zipper detector for low sine input.
static double clickDb (const Buf& b, double fs, size_t a, size_t z) { Buf h = b; for (int i = 0; i < 3; ++i) { Biquad f; f.highpass (7000, 0.7071, fs); f.run (h.data(), (int) h.size()); } const size_t w = (size_t) (0.005 * fs); double m = 0; for (size_t i = a; i + w < z; i += w / 2) m = std::max (m, rms (h, i, i + w)); return db (m) - db (std::max (rms (b, a, z), 1e-4)); }

static void tSilence() { for (int e = 0; e < kNumEngines; ++e) { Rig r (48000, e); auto o = r.run (silence (48000, 2)); check (peak (o.l) == 0 && peak (o.r) == 0, "%s: silence in gives digital silence out", nm (e)); } }
static void tNoiseFloor() { for (int e = 0; e < kNumEngines; ++e) { Rig r (48000, e); r.t[P::Decay] = 0.25f; r.run (guitarDI (48000, 1)); auto o = r.run (silence (48000, 30)); const double d = db (rms (o.l, 28 * 48000)); check (d < -120, "%s: noise floor after a tail has died %.0f dBFS", nm (e), d); } }
static void tDecay()
{
    row ("\n## Decay accuracy (T60 at 0.5-2 kHz, broadband loss)\n\n| Engine | Set (s) | Measured (s) |\n|---|---|---|");
    for (int e = 0; e < kNumEngines; ++e) if (fdn (e)) for (float s : { 1.0f, 3.0f, e == Room ? 5.0f : 10.0f })
    {
        Rig r (48000, e); r.t[P::Decay] = macroFor01 (e, s); r.t[P::HighDecay] = 1; r.t[P::LowDecay] = 1; r.t[P::Param1] = 0.3f; r.t[P::Param2] = 0; r.t[P::EarlyLevel] = 0; r.t[P::Mod] = 0;
        Buf in = impulse (48000, s * 2 + 1); if (e == Swell) { r.t[P::Param1] = 0; r.t[P::Param2] = 1; in = noise (48000, s * 2 + 1.5, 0.3f); std::fill (in.begin() + 24000, in.end(), 0.f); }
        auto o = r.run (in); auto b = band (o.l, 48000, 500, 2000); if (e == Swell) b.erase (b.begin(), b.begin() + 24000);
        const double m = t60 (b, 48000, -8, -35); row ("| %s | %.1f | %.2f |", nm (e), s, m); check (std::abs (m / s - 1) < (s < 2 ? 0.45 : 0.25), "%s: decay set %.1f s, measured %.2f s", nm (e), s, m);
    }
    for (int e : { (int) Hall, (int) Plate, (int) Room, (int) Cloud })
    {
        Rig r (48000, e); r.t[P::Decay] = macroFor01 (e, 4); r.t[P::LowDecay] = 1.8f; r.t[P::HighDecay] = 0.25f; r.t[P::Param2] = 0; r.t[P::Damping] = 4000; auto o = r.run (impulse (48000, 12)); const double lo = t60 (band (o.l, 48000, 60, 130), 48000), mi = t60 (band (o.l, 48000, 700, 1400), 48000), hi = t60 (band (o.l, 48000, 7000, 12000), 48000);
        check (lo > mi * 1.2 && hi < mi * 0.65, "%s: frequency-dependent decay low %.1f / mid %.1f / high %.1f s", nm (e), lo, mi, hi);
    }
}
static void tStability()
{
    for (int e = 0; e < kNumEngines; ++e)
    {
        double worst = 0; bool finite = true;
        for (int v = 0; v < 6; ++v)
        {
            Rig r (48000, e); Rng g ((uint32_t) (v * 31 + e)); for (int i = 0; i < kNumParams; ++i) if (relevant (e, i) && (paramDef (i).section == Section::Engine || paramDef (i).section == Section::Space || paramDef (i).section == Section::Tone || paramDef (i).section == Section::Mod) && i != P::PreDelay) { auto& d = paramDef (i); float x = v == 0 ? d.max : v == 1 ? d.min : lerp (d.min, d.max, g.uni()); r.t[(size_t) i] = d.type == PType::Float ? x : std::round (x); }
            r.t[P::Decay] = 1; r.t[P::Param1] = v == 1 ? 0 : v == 0 ? 1 : g.uni(); r.t[P::Param2] = v < 3 ? 1.0f : g.uni(); r.t[P::Mod] = v & 1 ? 100.f : 0.f; r.t[P::Protect] = 0; r.t[P::Infinite] = v == 5 ? 1.f : 0.f;
            auto o = r.run (noise (48000, 12, 0.5f)); const double p = std::max (peak (o.l), peak (o.r)); finite &= std::isfinite (rms (o.l)); auto s = r.run (silence (48000, 8)); const double a = rms (s.l, 0, 48000), z = rms (s.l, 7 * 48000); worst = std::max (worst, p); finite &= z <= a * 1.6 + 1e-6;
        }
        check (finite && worst < 40, "%s: bounded and non-growing at extreme settings (peak %.1f from a -6 dBFS noise input)", nm (e), worst);
    }
}
static void tFreeze()
{
    row ("\n## Freeze\n\n| Engine | Level change over %d s | New input leaking in |\n|---|---|---|", gLong ? 120 : 30);
    for (int e = 0; e < kNumEngines; ++e)
    {
        const double fs = 48000; Rig a (fs, e), b (fs, e); auto g = guitarDI (fs, 4); for (Rig* r : { &a, &b }) { r->t[P::Param1] = e == Swell ? 0.2f : 0.5f; r->run (g); r->t[P::Freeze] = 1; r->run (silence (fs, 0.2)); }
        const double L = gLong ? 120 : 30; auto x = a.run (silence (fs, L)), y = b.run (highGain (fs, L)); double leak = 0; for (size_t i = 0; i < x.l.size(); ++i) leak = std::max (leak, (double) std::abs (x.l[i] - y.l[i]));
        const double l0 = db (rms (x.l, (size_t) fs, (size_t) (4 * fs))), l1 = db (rms (x.l, x.l.size() - (size_t) (3 * fs)));
        check (std::abs (l1 - l0) < 1.5 && l0 > -50, "%s: frozen level %.1f dB, %+.2f dB after %.0f s", nm (e), l0, l1 - l0, L); check (db (leak) < -100, "%s: input during freeze changes nothing (%.0f dB)", nm (e), db (leak)); row ("| %s | %+.2f dB | %s |", nm (e), l1 - l0, leak == 0 ? "none (bit-identical)" : "below -100 dB");
        a.t[P::Freeze] = 0; a.t[P::Decay] = 0.1f; a.t[P::HoldRelease] = 0.5f; auto rel = a.run (silence (fs, 12)); check (rms (rel.l, 11 * 48000) < rms (rel.l, 0, 4800) * 0.05, "%s: releases after freeze", nm (e));
    }
}
static void tInfinite()
{
    for (int e = 0; e < kNumEngines; ++e)
    {
        const double fs = 48000; Rig a (fs, e); a.t[P::Protect] = 0; if (e == Swell) a.t[P::Param1] = 0.1f; a.t[P::Infinite] = 1; Buf n1 = silence (fs, 3); pluck (n1, fs, 0.1, 110, 0.4f); auto x = a.run (n1); Buf n2 = silence (fs, 3); pluck (n2, fs, 0.1, 415.3, 0.4f); a.run (n2); a.run (silence (fs, 3)); auto y = a.run (silence (fs, 12)); auto z = band (y.l, fs, 350, 480);
        const double hold = db (rms (y.l, 10 * 48000)) - db (rms (y.l, 0, 2 * 48000)); check (std::abs (hold) < 2 && rms (z) > 1e-4 && rms (band (y.l, fs, 90, 135)) > 1e-4, "%s: infinite holds both notes (drift %+.2f dB)", nm (e), hold); (void) x;
        auto w = a.run (highGain (fs, 20)); check (peak (w.l) < 12 && std::isfinite (peak (w.l)), "%s: 20 s of high gain into infinite stays bounded (peak %.1f)", nm (e), peak (w.l));
    }
}
static void tParameterSteps()
{
    double overall = -200;
    for (int e = 0; e < kNumEngines; ++e)
    {
        double worst = -200; int wi = 0;
        for (int i = 0; i < kNumParams; ++i)
        {
            auto& d = paramDef (i); if (! relevant (e, i) || i == P::Engine || i == P::Tap || i == P::Bypass || i == P::Drive || i == P::TapeSat || i == P::NlFeedback || (e == Shimmer && i == P::Param2) || i == P::InputLevel || i == P::Freeze || i == P::Infinite) continue;
            Rig r (48000, e); if (e == Swell) r.t[P::Param1] = 0; if (e == Spring || e == Magneto) r.t[e == Spring ? P::Param1 : P::TapeSat] = 0; if (e == Shimmer) r.t[P::Param2] = 0;   // regeneration legitimately creates high octaves
            auto s = sine (48000, 3.2, 196, 0.1f); r.t[(size_t) i] = d.min; Buf p (s.begin(), s.begin() + 2 * 48000), q (s.begin() + 2 * 48000, s.end()); auto o0 = r.run (p); r.t[(size_t) i] = d.max; auto o = r.run (q); o0.l.insert (o0.l.end(), o.l.begin(), o.l.end());
            const double c = clickDb (o0.l, 48000, 48000 * 3 / 2, o0.l.size()); if (c > worst) { worst = c; wi = i; }
        }
        overall = std::max (overall, worst); check (worst < -48, "%s: worst full-range jump is %s, high-frequency residue %.0f dB", nm (e), paramName (e, wi).c_str(), worst);
    }
    row ("\n## Parameter jumps\n\nEvery relevant parameter was thrown from minimum to maximum in one step while a 196 Hz sine sounded. Worst energy above 7 kHz in any 5 ms window: %.0f dB relative to the signal.", overall);
}
static void tSwitching()
{
    for (int e = 0; e < kNumEngines; ++e)
    {
        const double fs = 48000; const int to = (e + 5) % kNumEngines; Rig r (fs, e); if (e == Swell) r.t[P::Param1] = 0; if (e == Spring || e == Magneto) r.t[e == Spring ? P::Param1 : P::TapeSat] = 0; r.t[P::SpillTime] = 6; r.t[P::Param1] = e == Swell || e == Spring ? 0.f : 0.5f; if (e == Shimmer) r.t[P::Param2] = 0;
        auto s = sine (fs, 3, 196, 0.1f); auto a = r.run (s); auto keep = r.t; r.defaults (to); r.t[P::Spill] = 1; r.t[P::SpillTime] = 6; if (to == Spring) r.t[P::Param1] = 0; if (to == Magneto) r.t[P::TapeSat] = 0; if (to == Swell) r.t[P::Param1] = 0; ++r.gen; auto b = r.run (silence (fs, 1));
        a.l.insert (a.l.end(), b.l.begin(), b.l.end()); const double c = clickDb (a.l, fs, (size_t) (2.5 * fs), a.l.size()), sp = db (rms (b.l, 4800, 14400)) - db (rms (a.l, (size_t) (2.5 * fs), (size_t) (3 * fs)));
        const double floor = e == Room || e == Nonlinear || e == Reflections ? -45 : -22; check (c < -48 && sp > floor, "%s to %s: click %.0f dB, tail %.0f dB at 0.1-0.3 s after switching", nm (e), nm (to), c, sp);
        Rig q (fs, e); q.t = keep; q.t[P::Spill] = 0; q.run (s); q.defaults (to); q.t[P::Spill] = 0; ++q.gen; auto z = q.run (silence (fs, 1)); check (db (rms (z.l, 24000)) < -75, "%s: spillover off stops the old tail (%.0f dB)", nm (e), db (rms (z.l, 24000)));
    }
    Rig r (48000, 0); auto g = guitarDI (48000, 0.05); bool ok = true; for (int i = 0; i < 300; ++i) { r.defaults ((i * 7) % 12); ++r.gen; auto o = r.run (g, 64); ok &= std::isfinite (rms (o.l)); } check (ok, "300 rapid preset changes, 50 ms apart");
}
static void tBlockSize()
{
    for (int e = 0; e < kNumEngines; ++e) { auto g = guitarDI (48000, 2); Rig r (48000, e); auto ref = r.run (g, 512); double w = 0; for (int b : { 1, 17, 64, 333, 4096 }) { Rig q (48000, e); auto o = q.run (g, b); for (size_t i = 0; i < g.size(); ++i) w = std::max (w, (double) std::abs (o.l[i] - ref.l[i])); } check (w < 2e-3, "%s: host block size does not change the sound (max difference %.1e)", nm (e), w); }
}
static void tSampleRates()
{
    row ("\n## Sample rates (default settings, guitar input)\n\n| Engine | 44.1k | 48k | 88.2k | 96k | 176.4k | 192k |\n|---|---|---|---|---|---|---|");
    for (int e = 0; e < kNumEngines; ++e)
    {
        double lv[6], tt[6]; int i = 0; bool ok = true; for (double fs : { 44100., 48000., 88200., 96000., 176400., 192000. }) { Rig r (fs, e); Buf in = silence (fs, 4); for (int k = 0; k < 20; ++k) { auto s = sine (fs, 0.4, 110 * std::pow (2, k / 4.0), 0.02f); for (size_t j = 0; j < s.size(); ++j) in[j] += s[j]; } auto o = r.run (in); lv[i] = db (rms (o.l, 0, (size_t) (1.5 * fs))); ok &= std::isfinite (lv[i]); Rig q (fs, e); tt[i] = e == Swell ? 1 : t60 (band (q.run (impulse (fs, 5)).l, fs, 400, 1600), fs, -5, -25); ++i; }
        double d = 0, dt = 0; for (int k = 0; k < 6; ++k) { d = std::max (d, std::abs (lv[k] - lv[1])); dt = std::max (dt, std::abs (tt[k] / tt[1] - 1)); }
        check (ok && d < 2.5 && dt < 0.35, "%s: level within %.1f dB and decay within %.0f%% of 48 kHz at every rate", nm (e), d, dt * 100); row ("| %s | %.1f dB | %.1f dB | %.1f dB | %.1f dB | %.1f dB | %.1f dB |", nm (e), lv[0], lv[1], lv[2], lv[3], lv[4], lv[5]);
    }
    ReverbEngine en; std::vector<float> t (kNumParams); for (int i = 0; i < kNumParams; ++i) t[(size_t) i] = paramDef (i).def; bool ok = true; for (double fs : { 44100., 192000., 48000., 96000. }) { en.prepare (fs); Buf x = guitarDI (fs, 0.5), l (x.size()), r (x.size()); en.process (x.data(), x.data(), l.data(), r.data(), (int) x.size(), t.data(), 0, 120); ok &= std::isfinite (rms (l)) && rms (l) > 1e-4; } check (ok, "sample rate can change on a live instance");
}
static double timeIt (Rig& r, const Buf& in, int block = 128) { const auto t = std::chrono::steady_clock::now(); r.run (in, block); return std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / (in.size() / r.fs) * 100; }
static void tCpu()
{
    row ("\n## CPU load (%% of one core on the build machine, 128-sample blocks) and memory\n\n| Engine | 48 kHz | 192 kHz |\n|---|---|---|");
    for (int e = 0; e < kNumEngines; ++e)
    {
        Rig r (48000, e), h (192000, e); const double a = timeIt (r, guitarDI (48000, 4)), b = timeIt (h, guitarDI (192000, 1)); check (a < 25 && b < 90, "%s: CPU %.1f%% at 48 kHz, %.1f%% at 192 kHz", nm (e), a, b); row ("| %s | %.1f%% | %.1f%% |", nm (e), a, b);
        Rig q (48000, e); q.run (guitarDI (48000, 1)); q.run (silence (48000, 40)); const double s = timeIt (q, silence (48000, 4)); check (s < a * 1.6 + 1, "%s: no denormal spike, silent tail costs %.1f%%", nm (e), s);
    }
    Rig a (48000), b (192000); row ("\nMemory: %.0f MB at 48 kHz, %.0f MB at 192 kHz.", a.e.memoryBytes() / 1e6, b.e.memoryBytes() / 1e6); check (b.e.memoryBytes() < 400e6, "memory %.0f MB at 48 kHz, %.0f MB at 192 kHz", a.e.memoryBytes() / 1e6, b.e.memoryBytes() / 1e6);
}
static void tRealtimeSafety()
{
    Rig r (48000, 0); Buf x = highGain (48000, 1), l (x.size()), rr (x.size()); gAllocs = 0; Rng g (8); std::vector<float> t = r.t; gGuard = true;
    for (int i = 0; i < 400; ++i) { if (i % 9 == 0) { t[P::Engine] = (float) (g.next() % 12); ++r.gen; } for (int k = 0; k < 8; ++k) { const int p = (int) (g.next() % kNumParams); if (p == P::Engine) continue; auto& d = paramDef (p); const float v = lerp (d.min, d.max, g.uni()); t[(size_t) p] = d.type == PType::Float ? v : std::round (v); } r.e.process (&x[(size_t) (i % 90) * 512], &x[(size_t) (i % 90) * 512], l.data(), rr.data(), 512, t.data(), r.gen, 97); }
    gGuard = false; check (gAllocs == 0, "no heap activity on the audio thread during 400 random blocks (%d)", gAllocs.load());
}
static void tDryPath()
{
    auto g = chords (48000, 1); for (int e : { (int) Hall, (int) Spring, (int) Swell }) { Rig r (48000, e); r.t[P::Mix] = 0; auto o = r.run (g); check (o.l == g && o.r == g, "%s: mix 0%% passes the guitar bit-for-bit", nm (e)); Rig b (48000, e); b.t[P::Bypass] = 1; o = b.run (g); check (o.l == g, "%s: bypass passes the guitar bit-for-bit", nm (e)); }
    { Rig r (48000, Hall); r.t[P::Mix] = 50; r.t[P::OutputLevel] = -7; r.run (g); r.t[P::Mix] = 2e-6f; r.t[P::OutputLevel] = 1.5e-6f; r.run (silence (48000, 2)); auto o = r.run (g); check (o.l == g, "dry is bit-exact again after mix and level have been moved and returned"); }
    Rig k (48000, Hall); k.t[P::DryMode] = 2; k.t[P::PreDelay] = 200; k.t[P::Mix] = 60; auto o = k.run (g); check (peak (Buf (o.l.begin(), o.l.begin() + 9000)) == 0, "kill dry removes the direct signal completely");
    Rig w (48000, Hall); w.t[P::PreDelay] = 200; o = w.run (g); check (peak (Buf (o.l.begin(), o.l.begin() + 9000)) == 0, "mix 100%% is fully wet"); Rig q (48000, Hall); q.t[P::DryMode] = 1; q.t[P::Mix] = 80; q.t[P::PreDelay] = 500; o = q.run (g); check (std::equal (o.l.begin(), o.l.begin() + 20000, g.begin()), "parallel mode keeps dry at unity");
    Rig p (48000, Hall); p.t[P::Persist] = 1; p.run (g); p.t[P::Bypass] = 1; o = p.run (silence (48000, 1)); check (rms (o.l, 4800, 24000) > 1e-3, "tail persists after bypass"); Rig z (48000, Hall); z.t[P::Persist] = 0; z.run (g); z.t[P::Bypass] = 1; o = z.run (silence (48000, 1)); check (rms (o.l, 9600) < 1e-5, "persist off silences the tail on bypass");
    Rig c (48000, Room); c.t[P::OutputLevel] = 12; c.t[P::InputLevel] = 12; o = c.run (highGain (48000, 3)); check (peak (o.l) <= 0.9441, "peak protection holds the ceiling (%.3f)", peak (o.l));
}
static void tStereo()
{
    row ("\n## Stereo (impulse response, L/R correlation 50 ms - 1 s)\n\n| Engine | Width 100%% | Width 0%% |\n|---|---|---|");
    for (int e = 0; e < kNumEngines; ++e)
    {
        Rig r (48000, e); if (e == Swell) r.t[P::Param1] = 0; auto in = e == Swell ? guitarDI (48000, 2) : impulse (48000, 2); auto o = r.run (in); Rig m (48000, e); if (e == Swell) m.t[P::Param1] = 0; m.t[P::Width] = 0; auto q = m.run (in); const double a = corr (o, 2400, 48000), b = corr (q, 2400, 48000);
        check (std::abs (a) < 0.6 && b > 0.9999, "%s: mono in becomes wide stereo (correlation %.2f), width 0 is mono", nm (e), a); row ("| %s | %.2f | %.2f |", nm (e), a, b);
        Rig s (48000, e); if (e == Swell) s.t[P::Param1] = 0; auto L = s.run (in, silence (48000, 2)); Rig v (48000, e); if (e == Swell) v.t[P::Param1] = 0; auto R = v.run (silence (48000, 2), in); double d = 0; for (size_t i = 0; i < L.l.size(); ++i) d = std::max (d, (double) std::abs (L.l[i] - R.l[i])); check (d > 1e-4 && rms (L.r) > 1e-6, "%s: true stereo, left and right inputs excite it differently", nm (e));
    }
}
static void tCharacter()
{
    row ("\n## Tail texture\n\nEcho density is the share of samples beyond one standard deviation, scaled so Gaussian noise is 1.0. Periodicity is the largest autocorrelation peak in the late tail (metallic ringing pushes it up).\n\n| Engine | Density at 50 ms | at 150 ms | at 400 ms | Periodicity |\n|---|---|---|---|---|");
    auto dens = [] (const Buf& b, double at) { const size_t c = (size_t) (at * 48000), w = 480; const double s = rms (b, c - w, c + w); int n = 0; for (size_t i = c - w; i < c + w; ++i) n += std::abs (b[i]) > s; return n / (2.0 * w) / 0.3173; };
    for (int e : { (int) Room, (int) Hall, (int) Plate, (int) Bloom, (int) Cloud, (int) Chorale, (int) Shimmer })
    {
        Rig r (48000, e); r.t[P::PreDelay] = 0; r.t[P::HighDecay] = 0.8f; if (e == Room) r.t[P::Decay] = 0.7f; if (e == Chorale) r.t[P::Param2] = 0; if (e == Plate) r.t[P::Param2] = 0; if (e == Shimmer) r.t[P::Param1] = 0; auto o = r.run (impulse (48000, 3)); Buf l = band (o.l, 48000, 200, 8000); const double a = dens (l, 0.05), b = dens (l, 0.15), c = dens (l, 0.4);
        const size_t s0 = 24000, W = 9600; double pk = 0; for (size_t lag = 240; lag < 12000; ++lag) { double x = 0, p = 1e-30, q = 1e-30; for (size_t i = s0; i < s0 + W; i += 2) { x += (double) l[i] * l[i + lag]; p += (double) l[i] * l[i]; q += (double) l[i + lag] * l[i + lag]; } pk = std::max (pk, x / std::sqrt (p * q)); }
        row ("| %s | %.2f | %.2f | %.2f | %.2f |", nm (e), a, b, c, pk); check (c > 0.8 && pk < 0.35, "%s: echo density %.2f / %.2f / %.2f, tail periodicity %.2f", nm (e), a, b, c, pk);
    }
}
static void tDistinct()
{
    std::vector<std::vector<double>> f; for (int e = 0; e < kNumEngines; ++e) { Rig r (48000, e); if (e == Swell) r.t[P::Param1] = 0.3f; Buf g = silence (48000, 3); pluck (g, 48000, 0.05, 146.8, 0.5f, 1); auto o = r.run (g); std::vector<double> v; double fz = 90; for (int b = 0; b < 7; ++b, fz *= 2) { auto x = band (o.l, 48000, fz, fz * 2); for (int t = 0; t < 14; ++t) { const size_t a = (size_t) (2400 + 1200 * std::pow (1.4, t)), z = (size_t) (2400 + 1200 * std::pow (1.4, t + 1)); v.push_back (std::max (-90.0, db (rms (x, a, std::min (z, x.size()))))); } } f.push_back (v); }
    double m = 1e9; int a = 0, b = 0; for (int i = 0; i < 12; ++i) for (int j = 0; j < i; ++j) { double d = 0, o = 0; for (size_t k = 0; k < f[0].size(); ++k) o += f[(size_t) i][k] - f[(size_t) j][k]; o /= f[0].size(); for (size_t k = 0; k < f[0].size(); ++k) d += std::abs (f[(size_t) i][k] - f[(size_t) j][k] - o); d /= f[0].size(); if (d < m) { m = d; a = i; b = j; } }
    check (m > 2, "closest pair of engines (%s, %s) still differs by %.1f dB across time-frequency", nm (a), nm (b), m);
}
static void tPitch()
{
    row ("\n## Pitch voices (sine in, energy outside the shifted note)\n\n| Interval | Input | Residue |\n|---|---|---|");
    for (float s : { 12.f, 7.f, -12.f, 24.f, 5.f }) for (double hz : { 110., 440., 1318.5 })
    {
        Arena ar; PitchShifter p; p.prepare (ar, 48000, 0.3f); p.reset(); p.set (semis (s)); auto in = sine (48000, 3, hz); Buf o (in.size()); for (size_t i = 0; i + 32 <= in.size(); i += 32) p.run (&in[i], &o[i], 32);
        auto m = spectrum (o, 48000, 65536); const double f = hz * semis (s) * 65536 / 48000; double sig = 0, tot = 0; for (size_t i = 5; i < m.size(); ++i) { tot += m[i]; if (std::abs ((double) i - f) < 14 * 65536 / 48000.0) sig += m[i]; } const double r = 10 * std::log10 ((tot - sig) / tot + 1e-15);
        check (r < -20, "%+.0f semitones at %.0f Hz: residue %.0f dB", s, hz, r); row ("| %+.0f st | %.0f Hz | %.0f dB |", s, hz, r);
    }
    Rig r (48000, Shimmer); r.t[P::Param1] = 1; r.t[P::ShimDetune] = 0; r.t[P::ShimBlend] = 0; auto o = r.run (sine (48000, 4, 440)); auto m = spectrum (o.l, 96000, 65536); auto at = [&] (double f) { double s = 0; const int c = (int) (f * 65536 / 48000); for (int i = c - 12; i <= c + 12; ++i) s += m[(size_t) i]; return 10 * std::log10 (s + 1e-20); }; check (at (880) > at (440) - 12, "shimmer octave sits %.1f dB against the root", at (880) - at (440));
}
static void tEngineSpecifics()
{
    const double fs = 48000; { Rig r (fs, Nonlinear); r.t[P::NlShape] = 0; r.t[P::PreDelay] = 0; r.t[P::Decay] = macroFor01 (Nonlinear, 300); r.t[P::Param1] = 0.1f; auto o = r.run (impulse (fs, 1)); check (db (rms (o.l, 18000, 24000)) < db (rms (o.l, 4800, 12000)) - 45, "gate closes: %.0f dB after the end", db (rms (o.l, 18000, 24000)) - db (rms (o.l, 4800, 12000))); }
    { Rig r (fs, Nonlinear); r.t[P::NlShape] = 1; r.t[P::PreDelay] = 0; r.t[P::Decay] = macroFor01 (Nonlinear, 500); auto o = r.run (impulse (fs, 1)); check (rms (o.l, 19000, 23500) > 3 * rms (o.l, 2000, 7000), "reverse builds towards its end"); }
    { Rig r (fs, Swell); r.t[P::Param1] = macroNorm (engineInfo (Swell).p1, 1.5f); Buf g = noise (fs, 3, 0.2f); auto o = r.run (g); check (db (rms (o.l, 24000 * 5, 24000 * 6)) - db (rms (o.l, 2400, 9600)) > 12, "swell rises %.0f dB", db (rms (o.l, 120000, 144000)) - db (rms (o.l, 2400, 9600))); r.t[P::SwellMode] = 1; }
    { Rig r (fs, Bloom); r.t[P::PreDelay] = 0; r.t[P::Param1] = 0.8f; r.t[P::BloomInt] = 100; auto o = r.run (impulse (fs, 3)); size_t pk = 0; double m = 0; for (size_t i = 0; i + 2400 < o.l.size(); i += 1200) { const double v = rms (o.l, i, i + 2400); if (v > m) { m = v; pk = i; } } check (pk > 0.2 * fs, "bloom peaks %.0f ms after the note", pk / 48.0); }
    { Rig r (fs, Magneto); r.t[P::PreDelay] = 0; r.t[P::TapeHeads] = 0; r.t[P::Param2] = 0; r.t[P::Param1] = macroNorm (engineInfo (Magneto).p1, 500); r.t[P::Decay] = 0.6f; r.t[P::TapeWow] = 0; r.t[P::TapeFlutter] = 0; auto o = r.run (impulse (fs, 2)); double p1 = 0, p2 = 0; for (size_t i = 23500; i < 25500; ++i) p1 = std::max (p1, (double) std::abs (o.l[i])); for (size_t i = 47500; i < 49500; ++i) p2 = std::max (p2, (double) std::abs (o.l[i])); check (p1 > 0.02 && p2 > 0.25 * p1 && p2 < p1, "tape repeats land at 500 and 1000 ms (%.3f, %.3f)", p1, p2); }
    { // Spring dispersion: within an echo, low frequencies near the transition arrive later than mid ones
        Rig r (fs, Spring); r.t[P::PreDelay] = 0; r.t[P::SpringCount] = 0; r.t[P::SpringDrip] = 0; r.t[P::Mod] = 0; auto o = r.run (impulse (fs, 0.4, 0.05f)); auto c = [&] (double lo, double hi) { auto b = band (o.l, fs, lo, hi); double a = 0, m = 1e-30; for (size_t i = 1800; i < 3700; ++i) { a += (double) i * b[i] * b[i]; m += (double) b[i] * b[i]; } return a / m / 48.0; }; /* centre of energy of the first echo */ const double a = c (400, 900), b = c (3200, 3700); check (b - a > 4, "spring chirps: 3.3 kHz arrives %.0f ms after 600 Hz", b - a); }
    { double lo[2]; for (int m = 0; m < 2; ++m) { Rig r (fs, Hall); r.t[P::Guitar] = m ? 2.f : 0.f; auto o = r.run (highGain (fs, 5)); lo[m] = db (rms (band (o.l, fs, 40, 180))) - db (rms (band (o.l, fs, 500, 2500))); } check (lo[1] < lo[0] - 4, "high-gain voicing lowers reverb mud by %.1f dB", lo[0] - lo[1]); }
    { Rig a (fs, Hall), b (fs, Hall); b.t[P::CabType] = 3; auto n = noise (fs, 2); auto x = a.run (n), y = b.run (n); const double d = (db (rms (band (y.l, fs, 9000, 14000), 24000)) - db (rms (band (y.l, fs, 500, 1500), 24000))) - (db (rms (band (x.l, fs, 9000, 14000), 24000)) - db (rms (band (x.l, fs, 500, 1500), 24000))); check (d < -18, "cabinet filter removes fizz (%.0f dB at 9-14 kHz)", d); }
}
static Buf loadWav (const std::string& path, double& fs)
{
    std::ifstream f (path, std::ios::binary); std::vector<char> d ((std::istreambuf_iterator<char> (f)), {}); Buf out; int ch = 1, bits = 16, fmt = 1; auto u = [&] (size_t p, int n) { uint32_t v = 0; for (int i = 0; i < n; ++i) v |= (uint32_t) (uint8_t) d[p + (size_t) i] << (8 * i); return v; };
    for (size_t p = 12; p + 8 < d.size();) { std::string id (&d[p], 4); size_t n = u (p + 4, 4); p += 8; n = std::min (n, d.size() - p); if (id == "fmt ") { fmt = (int) u (p, 2); ch = (int) u (p + 2, 2); fs = u (p + 4, 4); bits = (int) u (p + 14, 2); } if (id == "data") { const size_t s = (size_t) bits / 8; for (size_t i = 0; i + s * (size_t) ch <= n; i += s * (size_t) ch) { uint32_t v = u (p + i, (int) s); float x; if (fmt == 3 && bits == 32) std::memcpy (&x, &v, 4); else x = (float) ((int32_t) (v << (32 - bits)) / 2147483648.0); out.push_back (x); } } p += n + (n & 1); } return out;
}
static void saveWav (const std::string& path, const Stereo& s, double fs)
{
    std::ofstream f (path, std::ios::binary); auto w = [&] (uint32_t v, int n) { f.write ((char*) &v, n); }; const uint32_t n = (uint32_t) s.l.size() * 8; f.write ("RIFF", 4); w (36 + n, 4); f.write ("WAVEfmt ", 8); w (16, 4); w (3, 2); w (2, 2); w ((uint32_t) fs, 4); w ((uint32_t) fs * 8, 4); w (8, 2); w (32, 2); f.write ("data", 4); w (n, 4); for (size_t i = 0; i < s.l.size(); ++i) { f.write ((char*) &s.l[i], 4); f.write ((char*) &s.r[i], 4); }
}
static void tGuitar()
{
    struct S { const char* n; Buf b; }; std::vector<S> in; const double fs = 48000; in.push_back ({ "single notes (DI model)", guitarDI (fs, 6) }); in.push_back ({ "chords", chords (fs, 6) }); in.push_back ({ "high gain", highGain (fs, 6) }); in.push_back ({ "transients", transients (fs, 6) });
    if (! gAudio.empty()) { std::ifstream l (gAudio + "/list.txt"); std::string s; static std::vector<std::string> names; names.reserve (64); while (std::getline (l, s)) { double r = fs; auto b = loadWav (gAudio + "/" + s, r); if (! b.empty()) { names.push_back (s); in.push_back ({ names.back().c_str(), b }); } } }
    for (auto& s : in) for (int e = 0; e < kNumEngines; ++e) { Rig r (fs, e); r.t[P::Protect] = 0; auto o = r.run (s.b); const double dc = std::abs ([&] { double m = 0; for (float v : o.l) m += v; return m / (double) o.l.size(); }()); check (std::isfinite (rms (o.l)) && db (rms (o.l)) - db (rms (s.b)) < 7 && peak (o.l) < 4 && rms (o.l) > 1e-3 && dc < 1e-3, "%s through %s: level %.1f dB relative to input, peak %.2f", s.n, nm (e), db (rms (o.l)) - db (rms (s.b)), peak (o.l)); }
}
static void tLong() { for (int e = 0; e < kNumEngines; ++e) { const double len = gLong ? 600 : 45; Rig r (48000, e); r.t[P::Decay] = 0.95f; auto g = highGain (48000, 5); double first = 0, last = 0; bool ok = true; for (double t = 0; t < len; t += 5) { auto o = r.run (g); const double v = rms (o.l); ok &= std::isfinite (v); if (t == 15) first = v; last = v; } check (ok && std::abs (db (last) - db (first)) < 2.5, "%s: steady over %.0f s of playing (%+.2f dB)", nm (e), len, db (last) - db (first)); } }

int main (int argc, char** argv)
{
    std::string only, report, render; bool cal = false; for (int i = 1; i < argc; ++i) { std::string a = argv[i]; if (a == "--long") gLong = true; else if (a == "--calibrate") cal = true; else if (i + 1 < argc) { if (a == "--only") only = argv[++i]; else if (a == "--report") report = argv[++i]; else if (a == "--render") render = argv[++i]; else if (a == "--audio") gAudio = argv[++i]; } }
    if (cal) { for (int e = 0; e < kNumEngines; ++e) { double v = 0; for (int k = 0; k < 3; ++k) { Rig r (48000, e); r.t[P::Protect] = 0; auto in = k == 0 ? guitarDI (48000, 8) : k == 1 ? chords (48000, 8) : highGain (48000, 8); auto o = r.run (in); v += (0.5 * (db (rms (o.l)) + db (rms (o.r))) - db (rms (in))) / 3; } std::printf ("%s%.1ff", e ? ", " : "", -1 - v); } std::printf ("  // add to kTrim\n"); return 0; }
    if (! render.empty()) { for (int e = 0; e < kNumEngines; ++e) { Rig r (48000, e); if (e == Swell) r.t[P::Param1] = 0.f; saveWav (render + "/" + nm (e) + "_impulse.wav", r.run (impulse (48000, 6)), 48000); int k = 0; for (auto& b : { chords (48000, 8), highGain (48000, 8), guitarDI (48000, 8) }) { Rig q (48000, e); q.t[P::Mix] = 40; Buf x = b; x.resize (48000 * 12); saveWav (render + "/" + nm (e) + (k == 0 ? "_chords" : k == 1 ? "_highgain" : "_notes") + ".wav", q.run (x), 48000); ++k; } } return 0; }
    struct T { const char* n; void (*f)(); }; const T tests[] = { {"silence",tSilence}, {"noisefloor",tNoiseFloor}, {"decay",tDecay}, {"stability",tStability}, {"freeze",tFreeze}, {"infinite",tInfinite}, {"steps",tParameterSteps}, {"switching",tSwitching}, {"blocksize",tBlockSize}, {"samplerates",tSampleRates}, {"cpu",tCpu}, {"realtime",tRealtimeSafety}, {"dry",tDryPath}, {"stereo",tStereo}, {"character",tCharacter}, {"distinct",tDistinct}, {"pitch",tPitch}, {"specifics",tEngineSpecifics}, {"guitar",tGuitar}, {"long",tLong} };
    for (auto& t : tests) if (only.empty() || only == t.n) { std::printf ("[%s]\n", t.n); t.f(); }
    std::printf ("\n%d passed, %d failed\n", gPass, gFail);
    if (! report.empty()) { std::ofstream f (report); f << "# Measured results\n\nGenerated by `dsp_tests --report`. Synthetic test signals only; these are engineering measurements, not a claim of equivalence to any hardware.\n\n" << gPass << " checks passed, " << gFail << " failed.\n" << gReport << "\n"; }
    return gFail ? 1 : 0;
}
